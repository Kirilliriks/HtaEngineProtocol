// ExecutableImage.cpp

#include "ExecutableImage.h"

#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>

namespace
{
    std::string Sha256(const std::vector<std::uint8_t>& data)
    {
        std::array<std::uint8_t, 32> hash{};
        if (!BCRYPT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(data.data()),
                                       static_cast<ULONG>(data.size()), hash.data(), static_cast<ULONG>(hash.size()))))
        {
            return {};
        }
        std::string text;
        for (const std::uint8_t value : hash)
        {
            text += std::format("{:02x}", value);
        }
        return text;
    }
}

std::optional<ExecutableImage> ExecutableImage::Load(const std::filesystem::path& path, std::string& error)
{
    std::ifstream stream(path, std::ios::binary);
    const std::vector<std::uint8_t> file{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (!stream && !stream.eof())
    {
        error = "cannot read " + path.string();
        return std::nullopt;
    }

    IMAGE_DOS_HEADER dosHeader{};
    IMAGE_NT_HEADERS32 ntHeaders{};
    if (file.size() < sizeof(dosHeader))
    {
        error = path.string() + " is no executable";
        return std::nullopt;
    }
    std::memcpy(&dosHeader, file.data(), sizeof(dosHeader));
    if (dosHeader.e_magic != IMAGE_DOS_SIGNATURE || dosHeader.e_lfanew < 0 ||
        static_cast<std::size_t>(dosHeader.e_lfanew) + sizeof(ntHeaders) > file.size())
    {
        error = path.string() + " is no executable";
        return std::nullopt;
    }
    std::memcpy(&ntHeaders, file.data() + dosHeader.e_lfanew, sizeof(ntHeaders));
    if (ntHeaders.Signature != IMAGE_NT_SIGNATURE || ntHeaders.FileHeader.Machine != IMAGE_FILE_MACHINE_I386 ||
        ntHeaders.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        error = path.string() + " is no 32-bit x86 executable";
        return std::nullopt;
    }

    ExecutableImage result;
    result.base = ntHeaders.OptionalHeader.ImageBase;
    result.image.resize(ntHeaders.OptionalHeader.SizeOfImage);
    result.headerSize = std::min<std::uint32_t>(ntHeaders.OptionalHeader.SizeOfHeaders,
                                                static_cast<std::uint32_t>(std::min(file.size(), result.image.size())));
    std::copy_n(file.begin(), result.headerSize, result.image.begin());

    const std::size_t sectionTable = dosHeader.e_lfanew + offsetof(IMAGE_NT_HEADERS32, OptionalHeader) +
                                     ntHeaders.FileHeader.SizeOfOptionalHeader;
    for (std::size_t index = 0; index < ntHeaders.FileHeader.NumberOfSections; ++index)
    {
        IMAGE_SECTION_HEADER section{};
        const std::size_t position = sectionTable + index * sizeof(section);
        if (position + sizeof(section) > file.size())
        {
            error = path.string() + ": its section table is cut off";
            return std::nullopt;
        }
        std::memcpy(&section, file.data() + position, sizeof(section));
        const std::size_t virtualSize = std::max<std::size_t>(section.Misc.VirtualSize, section.SizeOfRawData);
        const std::size_t rawSize = std::min<std::size_t>(section.SizeOfRawData, virtualSize);
        if (section.VirtualAddress + virtualSize > result.image.size() ||
            section.PointerToRawData + rawSize > file.size())
        {
            error = path.string() + ": a section lies outside the image or the file";
            return std::nullopt;
        }
        std::copy_n(file.begin() + section.PointerToRawData, rawSize, result.image.begin() + section.VirtualAddress);
        const Range range{result.base + section.VirtualAddress,
                          result.base + section.VirtualAddress + static_cast<std::uint32_t>(virtualSize)};
        ((section.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 ? result.codeRanges : result.dataRanges).push_back(range);
    }
    result.sha256 = Sha256(file);
    return result;
}

bool ExecutableImage::IsCode(std::uint32_t address) const
{
    return std::ranges::any_of(codeRanges, [address](const Range& range)
                               { return address >= range.start && address < range.end; });
}

std::span<const std::uint8_t> ExecutableImage::Read(std::uint32_t address) const
{
    if (!Contains(address))
    {
        return {};
    }
    return std::span(image).subspan(address - base);
}

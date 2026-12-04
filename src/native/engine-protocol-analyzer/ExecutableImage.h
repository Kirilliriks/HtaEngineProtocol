// ExecutableImage.h
//
// A 32-bit Windows executable (PE) laid out as the Windows loader maps it: its headers and
// sections at their addresses, so code and data are read by the addresses an engine data file
// names. Also the file's SHA-256, which an engine data file's header names.

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

class ExecutableImage
{
public:
    struct Range
    {
        std::uint32_t start = 0;
        std::uint32_t end = 0;
    };

    // Nothing (error: why) when the file cannot be read or is no 32-bit x86 executable.
    static std::optional<ExecutableImage> Load(const std::filesystem::path& path, std::string& error);

    std::uint32_t GetBase() const { return base; }
    bool Contains(std::uint32_t address) const { return address >= base && address - base < image.size(); }
    // Before the first section: the PE headers, laid out the same way in every build.
    bool IsHeader(std::uint32_t address) const { return Contains(address) && address - base < headerSize; }
    bool IsCode(std::uint32_t address) const;
    // The bytes from address to the end of the image (empty outside it).
    std::span<const std::uint8_t> Read(std::uint32_t address) const;
    const std::vector<Range>& GetCodeRanges() const { return codeRanges; }
    const std::vector<Range>& GetDataRanges() const { return dataRanges; }
    const std::string& GetSha256() const { return sha256; }

private:
    std::uint32_t base = 0;
    std::uint32_t headerSize = 0;
    std::vector<std::uint8_t> image;  // image[address - base]; what no section fills is zero
    std::vector<Range> codeRanges;    // the executable sections
    std::vector<Range> dataRanges;    // the other sections
    std::string sha256;               // lowercase hexadecimal
};

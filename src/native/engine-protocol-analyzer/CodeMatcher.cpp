// CodeMatcher.cpp

#include "CodeMatcher.h"

#include <Zydis/Zydis.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <functional>
#include <ranges>
#include <set>
#include <span>

namespace
{
    constexpr std::size_t MaxFunctionInstructions = 4096;
    constexpr std::uint32_t MaxFunctionSize = 0x10000;  // how far a function's own branches reach
    constexpr std::size_t SearchBytes = 64;             // the first bytes of a function searched for
    constexpr std::size_t MinimumSearchBytes = 8;       // with fewer bytes outside address fields it is everywhere
    constexpr std::size_t MaxSearchHits = 16;           // more: too common to tell its place
    constexpr std::size_t MinimumProbablePrefix = 8;    // instructions equal at the neighbours' place
    constexpr std::uint32_t NearbyDistance = 0x100;     // how far from a referenced address one is placed
    constexpr std::size_t ContentBytes = 32;            // the bytes of data (not a string) searched for
    constexpr std::size_t MaxStringLength = 256;
    constexpr std::size_t MinimumStringLength = 4;
    constexpr std::size_t MaxTableEntries = 512;
    constexpr std::uint32_t MaxFieldOffset = 11;        // how far into its instruction an address field starts
    constexpr int MaxReferences = 64;                   // instructions read for one address

    struct AddressField
    {
        std::uint8_t offset = 0;  // in the instruction
        std::uint8_t size = 0;
        std::uint32_t value = 0;  // the address it names (a relative one's target)
        bool relative = false;
    };

    struct Instruction
    {
        std::uint8_t length = 0;
        ZydisMnemonic mnemonic = ZYDIS_MNEMONIC_INVALID;
        ZydisInstructionCategory category = ZYDIS_CATEGORY_INVALID;
        std::array<std::uint8_t, ZYDIS_MAX_INSTRUCTION_LENGTH> bytes{};
        std::vector<AddressField> fields;
        // the immediates that are no address (sign-extended to 32 bits), and where they are
        std::vector<std::uint32_t> immediates;
        std::vector<std::pair<std::uint8_t, std::uint8_t>> immediateBytes;  // offset, size
        // a displacement that is no address (a structure field's offset); size 0: none
        std::uint8_t displacementOffset = 0;
        std::uint8_t displacementSize = 0;
        std::uint32_t displacement = 0;
        bool stackDisplacement = false;  // based on esp / ebp: a local or an argument, no structure's field

        bool IsAddressByte(std::size_t index) const
        {
            return std::ranges::any_of(fields, [index](const AddressField& field)
                                       { return index >= field.offset && index < static_cast<std::size_t>(field.offset) + field.size; });
        }
        bool IsDisplacementByte(std::size_t index) const
        {
            return index >= displacementOffset && index < static_cast<std::size_t>(displacementOffset) + displacementSize;
        }
        bool IsNumberByte(std::size_t index) const
        {
            return IsDisplacementByte(index) ||
                   std::ranges::any_of(immediateBytes, [index](const std::pair<std::uint8_t, std::uint8_t>& bytes)
                                       { return index >= bytes.first && index < static_cast<std::size_t>(bytes.first) + bytes.second; });
        }
    };

    const ZydisDecoder& GetDecoder()
    {
        static const ZydisDecoder decoder = []
        {
            ZydisDecoder created{};
            ZydisDecoderInit(&created, ZYDIS_MACHINE_MODE_LEGACY_32, ZYDIS_STACK_WIDTH_32);
            return created;
        }();
        return decoder;
    }

    // Immediates and displacements that name an address inside the image (32-bit ones) and the
    // relative jumps and calls are address fields; another build has other values there.
    std::optional<Instruction> Decode(const ExecutableImage& image, std::uint32_t address)
    {
        const std::span<const std::uint8_t> code = image.Read(address);
        ZydisDecodedInstruction decoded{};
        if (code.empty() ||
            !ZYAN_SUCCESS(ZydisDecoderDecodeInstruction(&GetDecoder(), nullptr, code.data(), code.size(), &decoded)))
        {
            return std::nullopt;
        }
        Instruction instruction;
        instruction.length = decoded.length;
        instruction.mnemonic = decoded.mnemonic;
        instruction.category = decoded.meta.category;
        std::copy_n(code.begin(), decoded.length, instruction.bytes.begin());
        for (const auto& immediate : decoded.raw.imm)
        {
            if (immediate.size == 0)
            {
                continue;
            }
            const auto size = static_cast<std::uint8_t>(immediate.size / 8);
            const auto value = static_cast<std::uint32_t>(immediate.is_signed ? immediate.value.s : immediate.value.u);
            if (immediate.is_relative)
            {
                instruction.fields.push_back({immediate.offset, size, address + decoded.length + value, true});
            }
            else if (immediate.size == 32 && image.Contains(value))
            {
                instruction.fields.push_back({immediate.offset, size, value, false});
            }
            else
            {
                instruction.immediates.push_back(value);
                instruction.immediateBytes.emplace_back(immediate.offset, size);
            }
        }
        const auto& displacement = decoded.raw.disp;
        const auto displacementValue = static_cast<std::uint32_t>(displacement.value);
        if (displacement.size == 32 && image.Contains(displacementValue))
        {
            instruction.fields.push_back({displacement.offset, 4, displacementValue, false});
        }
        else if (displacement.size != 0)
        {
            instruction.displacementOffset = displacement.offset;
            instruction.displacementSize = static_cast<std::uint8_t>(displacement.size / 8);
            instruction.displacement = displacementValue;
            // the base register: the SIB byte's when rm is 4; ebp (5) needs mod 1 or 2 (mod 0: no base)
            if ((decoded.attributes & ZYDIS_ATTRIB_HAS_MODRM) != 0 && decoded.raw.modrm.mod != 3)
            {
                const ZyanU8 base = decoded.raw.modrm.rm == 4 && (decoded.attributes & ZYDIS_ATTRIB_HAS_SIB) != 0
                                        ? decoded.raw.sib.base
                                        : decoded.raw.modrm.rm;
                instruction.stackDisplacement = base == 4 || (base == 5 && decoded.raw.modrm.mod != 0);
            }
        }
        return instruction;
    }

    // The function at start: its instructions up to the return or jump that ends it, once no
    // forward branch of its own reaches further.
    std::vector<Instruction> Sweep(const ExecutableImage& image, std::uint32_t start)
    {
        std::vector<Instruction> function;
        std::uint32_t address = start;
        std::uint32_t furthest = start;
        while (function.size() < MaxFunctionInstructions && image.IsCode(address))
        {
            std::optional<Instruction> instruction = Decode(image, address);
            if (!instruction)
            {
                break;
            }
            address += instruction->length;
            const bool ends = instruction->category == ZYDIS_CATEGORY_RET ||
                              instruction->category == ZYDIS_CATEGORY_UNCOND_BR ||
                              instruction->mnemonic == ZYDIS_MNEMONIC_INT3;
            // checked before its own target counts: a jump that ends a function goes to another one
            const bool last = ends && address > furthest;
            if (instruction->category != ZYDIS_CATEGORY_CALL)
            {
                for (const AddressField& field : instruction->fields)
                {
                    if (field.relative && field.value > furthest && field.value - start < MaxFunctionSize)
                    {
                        furthest = field.value;
                    }
                }
            }
            function.push_back(std::move(*instruction));
            if (last)
            {
                break;
            }
        }
        return function;
    }

    bool SameShape(const Instruction& first, const Instruction& second)
    {
        return first.mnemonic == second.mnemonic && first.length == second.length &&
               first.displacementSize == second.displacementSize &&
               first.immediates.size() == second.immediates.size() &&
               std::ranges::equal(first.fields, second.fields,
                                  [](const AddressField& a, const AddressField& b)
                                  { return a.offset == b.offset && a.size == b.size && a.relative == b.relative; });
    }

    // Where bytes are in the ranges of image: fixed[i] false is any byte. The longest run of fixed
    // bytes is searched for, the others compared where it is. Empty when fewer than
    // MinimumSearchBytes are fixed or there are more than MaxSearchHits places.
    std::vector<std::uint32_t> FindPattern(const ExecutableImage& image, const std::vector<ExecutableImage::Range>& ranges,
                                           const std::vector<std::uint8_t>& bytes, const std::vector<bool>& fixed)
    {
        if (static_cast<std::size_t>(std::ranges::count(fixed, true)) < MinimumSearchBytes)
        {
            return {};
        }
        std::size_t anchorStart = 0;
        std::size_t anchorLength = 0;
        for (std::size_t start = 0; start < fixed.size();)
        {
            std::size_t end = start;
            while (end < fixed.size() && fixed[end])
            {
                ++end;
            }
            if (end - start > anchorLength)
            {
                anchorStart = start;
                anchorLength = end - start;
            }
            start = end + 1;
        }
        const std::boyer_moore_horspool_searcher searcher(bytes.begin() + anchorStart,
                                                          bytes.begin() + anchorStart + anchorLength);
        std::vector<std::uint32_t> hits;
        for (const ExecutableImage::Range& range : ranges)
        {
            const std::span<const std::uint8_t> mapped = image.Read(range.start);
            const std::span<const std::uint8_t> area = mapped.first(std::min<std::size_t>(range.end - range.start, mapped.size()));
            auto from = area.begin();
            while (true)
            {
                const auto found = searcher(from, area.end()).first;
                if (found == area.end())
                {
                    break;
                }
                from = found + 1;
                const auto anchorPosition = static_cast<std::size_t>(found - area.begin());
                if (anchorPosition < anchorStart || anchorPosition - anchorStart + bytes.size() > area.size())
                {
                    continue;
                }
                const std::size_t position = anchorPosition - anchorStart;
                bool same = true;
                for (std::size_t byte = 0; byte < bytes.size() && same; ++byte)
                {
                    same = !fixed[byte] || area[position + byte] == bytes[byte];
                }
                if (same)
                {
                    hits.push_back(range.start + static_cast<std::uint32_t>(position));
                    if (hits.size() > MaxSearchHits)
                    {
                        return {};
                    }
                }
            }
        }
        return hits;
    }

    std::optional<std::uint32_t> ReadWord(const ExecutableImage& image, std::uint32_t address)
    {
        const std::span<const std::uint8_t> bytes = image.Read(address);
        if (bytes.size() < sizeof(std::uint32_t))
        {
            return std::nullopt;
        }
        std::uint32_t word = 0;
        std::memcpy(&word, bytes.data(), sizeof(word));
        return word;
    }
}

CodeMatcher::Comparison CodeMatcher::Compare(std::uint32_t sourceAddress, std::uint32_t targetAddress) const
{
    const std::vector<Instruction> from = Sweep(source, sourceAddress);
    const std::vector<Instruction> to = Sweep(target, targetAddress);
    Comparison result;
    result.sourceLength = from.size();
    bool equalSoFar = true;
    std::size_t index = 0;
    for (; index < std::min(from.size(), to.size()); ++index)
    {
        const Instruction& first = from[index];
        const Instruction& second = to[index];
        if (!SameShape(first, second))
        {
            break;
        }
        bool sameBytes = true;
        for (std::size_t byte = 0; byte < first.length; ++byte)
        {
            sameBytes = sameBytes && (first.IsAddressByte(byte) || first.bytes[byte] == second.bytes[byte]);
        }
        if (first.displacementSize != 0 && !first.stackDisplacement && first.displacement != second.displacement)
        {
            result.numberChanges.emplace_back(first.displacement, second.displacement);
        }
        for (std::size_t immediate = 0; immediate < first.immediates.size(); ++immediate)
        {
            if (first.immediates[immediate] != second.immediates[immediate])
            {
                result.numberChanges.emplace_back(first.immediates[immediate], second.immediates[immediate]);
            }
        }
        equalSoFar = equalSoFar && sameBytes;
        if (equalSoFar)
        {
            ++result.equalPrefix;
            for (std::size_t field = 0; field < first.fields.size(); ++field)
            {
                result.references.push_back({first.fields[field].value, second.fields[field].value,
                                             first.category == ZYDIS_CATEGORY_CALL});
            }
        }
    }
    result.sameShape = !from.empty() && index == from.size() && from.size() == to.size();
    result.exact = equalSoFar && result.sameShape;
    return result;
}

std::vector<std::uint32_t> CodeMatcher::Search(std::uint32_t sourceAddress, bool shapeOnly) const
{
    std::vector<std::uint8_t> bytes;
    std::vector<bool> fixed;  // not part of an address field
    for (const Instruction& instruction : Sweep(source, sourceAddress))
    {
        for (std::size_t byte = 0; byte < instruction.length; ++byte)
        {
            bytes.push_back(instruction.bytes[byte]);
            fixed.push_back(!instruction.IsAddressByte(byte) && !(shapeOnly && instruction.IsNumberByte(byte)));
        }
        if (bytes.size() >= SearchBytes)
        {
            break;
        }
    }
    return FindPattern(target, target.GetCodeRanges(), bytes, fixed);
}

void CodeMatcher::Count(const Comparison& comparison)
{
    ++compared;
    equal += comparison.exact ? 1 : 0;
    sameShape += comparison.sameShape && !comparison.exact ? 1 : 0;
    for (const auto& [before, after] : comparison.numberChanges)
    {
        ++numberChanges[before][after];
    }
}

void CodeMatcher::Accept(std::uint32_t sourceAddress, std::uint32_t targetAddress, Confidence confidence,
                         std::string note, const Comparison& comparison)
{
    Count(comparison);
    functions[sourceAddress] = Match{targetAddress, confidence, std::move(note)};
    for (const Reference& reference : comparison.references)
    {
        ++votes[reference.source][reference.target];
        if (reference.call && !functions.contains(reference.source))
        {
            pending.push_back({reference.source, reference.target, false});
        }
        else if (!source.IsCode(reference.source))
        {
            WalkTable(reference.source, reference.target);
        }
    }
}

// Data the matched code names that starts with function addresses (a function table, a
// function pointer): its entries, side by side in both builds, are functions found.
void CodeMatcher::WalkTable(std::uint32_t sourceAddress, std::uint32_t targetAddress)
{
    if (!walkedTables.insert(sourceAddress).second)
    {
        return;
    }
    for (std::uint32_t offset = 0; offset < MaxTableEntries * sizeof(std::uint32_t); offset += sizeof(std::uint32_t))
    {
        const std::optional<std::uint32_t> from = ReadWord(source, sourceAddress + offset);
        const std::optional<std::uint32_t> to = ReadWord(target, targetAddress + offset);
        if (!from || !to || !source.IsCode(*from) || !target.IsCode(*to))
        {
            break;
        }
        if (!functions.contains(*from))
        {
            pending.push_back({*from, *to, true});
        }
    }
}

void CodeMatcher::FollowPending(const std::set<std::uint32_t>& wanted)
{
    while (!pending.empty())
    {
        const auto [from, to, fromTable] = pending.front();
        pending.pop_front();
        if (functions.contains(from) || !source.IsCode(from) || !target.IsCode(to))
        {
            continue;
        }
        const Comparison comparison = Compare(from, to);
        if (comparison.exact)
        {
            Accept(from, to, Confidence::Exact, {}, comparison);
        }
        else if (wanted.contains(from))
        {
            // its place is the call's target; a function that is not wanted and differs is not
            // followed: what it calls may have changed with it
            Accept(from, to, Confidence::Changed,
                   std::format("called from matched code, but its code differs from instruction {} of {}",
                               comparison.equalPrefix + 1, comparison.sourceLength),
                   comparison);
        }
        else if (!fromTable && countedOnly.insert(from).second)
        {
            // not followed, but counted with its number changes (a table's entry that differs may
            // be no function at all: not counted)
            Count(comparison);
        }
    }
}

std::optional<std::uint32_t> CodeMatcher::GetTopVote(std::uint32_t sourceAddress, std::string& note) const
{
    const auto found = votes.find(sourceAddress);
    if (found == votes.end())
    {
        return std::nullopt;
    }
    int total = 0;
    std::pair<std::uint32_t, int> top{0, 0};
    for (const auto& [address, count] : found->second)
    {
        total += count;
        if (count > top.second)
        {
            top = {address, count};
        }
    }
    if (top.second != total)
    {
        note = std::format("only {} of {} references in the matched code agree", top.second, total);
    }
    return top.first;
}

std::optional<std::uint32_t> CodeMatcher::GetKnownAddress(std::uint32_t sourceAddress) const
{
    if (const auto found = functions.find(sourceAddress); found != functions.end())
    {
        return found->second.address;
    }
    std::string ignored;
    return GetTopVote(sourceAddress, ignored);
}

bool CodeMatcher::Place(std::uint32_t sourceAddress)
{
    // a jump or an address in the matched code names it
    std::string voteNote;
    if (const std::optional<std::uint32_t> voted = GetTopVote(sourceAddress, voteNote); voted && target.IsCode(*voted))
    {
        const Comparison comparison = Compare(sourceAddress, *voted);
        if (comparison.exact)
        {
            Accept(sourceAddress, *voted, Confidence::Exact, voteNote, comparison);
        }
        else
        {
            std::string note = std::format("named by matched code, but its code differs from instruction {} of {}",
                                           comparison.equalPrefix + 1, comparison.sourceLength);
            Accept(sourceAddress, *voted, Confidence::Changed, voteNote.empty() ? note : note + "; " + voteNote,
                   comparison);
        }
        return true;
    }

    std::optional<std::pair<std::uint32_t, Comparison>> best = CompareAtNeighbourShift(sourceAddress);
    if (!best || !IsProbable(best->second))
    {
        // the one place with the same instructions but for their numbers
        std::optional<std::pair<std::uint32_t, Comparison>> onlyPlace;
        int places = 0;
        for (const std::uint32_t hit : Search(sourceAddress, true))
        {
            Comparison comparison = Compare(sourceAddress, hit);
            if (comparison.sameShape)
            {
                ++places;
                onlyPlace.emplace(hit, std::move(comparison));
            }
        }
        if (places == 1)
        {
            Accept(sourceAddress, onlyPlace->first, Confidence::Probable,
                   std::format("the only place with the same instructions; their numbers differ from instruction {} of {}",
                               onlyPlace->second.equalPrefix + 1, onlyPlace->second.sourceLength),
                   onlyPlace->second);
            return true;
        }
    }
    if (!best)
    {
        return false;
    }
    const Comparison& comparison = best->second;
    if (comparison.exact)
    {
        Accept(sourceAddress, best->first, Confidence::Exact, {}, comparison);
    }
    else if (IsProbable(comparison))
    {
        Accept(sourceAddress, best->first, Confidence::Probable,
               std::format("placed by the shift of its neighbours; its code differs from instruction {} of {}",
                           comparison.equalPrefix + 1, comparison.sourceLength),
               comparison);
    }
    else
    {
        return false;
    }
    return true;
}

bool CodeMatcher::IsProbable(const Comparison& comparison)
{
    return comparison.equalPrefix > 0 &&
           (comparison.sameShape || comparison.equalPrefix >= std::min(comparison.sourceLength, MinimumProbablePrefix));
}

// The code at sourceAddress compared at the shift of its nearest exact neighbours on both sides:
// the better place (an equal one first, else the longer equal start).
std::optional<std::pair<std::uint32_t, CodeMatcher::Comparison>>
CodeMatcher::CompareAtNeighbourShift(std::uint32_t sourceAddress) const
{
    std::set<std::int64_t> shifts;
    const auto above = functions.upper_bound(sourceAddress);
    for (auto next = above; next != functions.end(); ++next)
    {
        if (next->second.confidence == Confidence::Exact)
        {
            shifts.insert(static_cast<std::int64_t>(next->second.address) - next->first);
            break;
        }
    }
    for (auto previous = std::make_reverse_iterator(above); previous != functions.rend(); ++previous)
    {
        if (previous->second.confidence == Confidence::Exact)
        {
            shifts.insert(static_cast<std::int64_t>(previous->second.address) - previous->first);
            break;
        }
    }
    std::optional<std::pair<std::uint32_t, Comparison>> best;
    for (const std::int64_t shift : shifts)
    {
        const auto candidate = static_cast<std::uint32_t>(sourceAddress + shift);
        if (!target.IsCode(candidate))
        {
            continue;
        }
        Comparison comparison = Compare(sourceAddress, candidate);
        if (!best || (comparison.exact && !best->second.exact) ||
            (!best->second.exact && comparison.equalPrefix > best->second.equalPrefix))
        {
            best.emplace(candidate, std::move(comparison));
        }
    }
    return best;
}

void CodeMatcher::Run(const std::vector<std::uint32_t>& wantedFunctions)
{
    const std::set<std::uint32_t> wanted(wantedFunctions.begin(), wantedFunctions.end());
    for (const std::uint32_t function : wanted)
    {
        if (functions.contains(function))
        {
            continue;
        }
        std::optional<std::pair<std::uint32_t, Comparison>> only;
        int equalPlaces = 0;
        for (const std::uint32_t hit : Search(function))
        {
            Comparison comparison = Compare(function, hit);
            if (comparison.exact)
            {
                ++equalPlaces;
                only.emplace(hit, std::move(comparison));
            }
        }
        if (equalPlaces == 1)
        {
            Accept(function, only->first, Confidence::Exact, {}, only->second);
        }
    }
    FollowPending(wanted);

    // each function placed brings votes and neighbours for the others
    bool placed = true;
    while (placed)
    {
        placed = false;
        for (const std::uint32_t function : wanted)
        {
            if (!functions.contains(function) && Place(function))
            {
                placed = true;
                FollowPending(wanted);
            }
        }
    }
}

std::optional<CodeMatcher::Match> CodeMatcher::FindFunction(std::uint32_t address) const
{
    const auto found = functions.find(address);
    if (found == functions.end())
    {
        return std::nullopt;
    }
    Match match = found->second;
    std::string ignored;
    if (const std::optional<std::uint32_t> voted = GetTopVote(address, ignored); voted && *voted != match.address)
    {
        match.note += std::format("{}most references in the matched code name {:#010x} for it",
                                  match.note.empty() ? "" : "; ", *voted);
    }
    return match;
}

// The bytes data at address is known by in the target: a string's characters and its zero, or up to
// ContentBytes bytes as words, an address among them as where it went (any word when that is not
// known). Empty when they cannot tell one place from another: too few known bytes, or only zeros (a
// variable the program fills while it runs reads as zeros in every build).
CodeMatcher::ContentPattern CodeMatcher::GetContentPattern(std::uint32_t address) const
{
    ContentPattern content;
    if (source.IsCode(address))
    {
        return content;
    }
    const std::span<const std::uint8_t> bytes = source.Read(address);
    std::size_t length = 0;
    while (length < bytes.size() && length < MaxStringLength && bytes[length] >= 0x20 && bytes[length] < 0x7F)
    {
        ++length;
    }
    if (length >= MinimumStringLength && length < bytes.size() && bytes[length] == 0)
    {
        content.bytes.assign(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(length + 1));
        content.fixed.assign(content.bytes.size(), true);
        content.wholeString = address > 0 && source.Read(address - 1).front() == 0;
    }
    else
    {
        for (std::uint32_t offset = 0; offset + sizeof(std::uint32_t) <= std::min(ContentBytes, bytes.size());
             offset += sizeof(std::uint32_t))
        {
            std::uint32_t word = *ReadWord(source, address + offset);
            bool known = true;
            if (source.Contains(word))
            {
                // a function pointer no matched code calls: where its own code is in the target
                std::optional<std::uint32_t> moved = GetKnownAddress(word);
                if (!moved && source.IsCode(word))
                {
                    const std::optional<Match> code = FindCode(word);
                    moved = code && code->confidence == Confidence::Exact ? std::optional(code->address) : std::nullopt;
                }
                known = moved.has_value();
                word = moved.value_or(0);
            }
            for (std::size_t byte = 0; byte < sizeof(word); ++byte)
            {
                content.bytes.push_back(static_cast<std::uint8_t>(word >> (byte * 8)));
                content.fixed.push_back(known);
            }
        }
    }
    bool telling = false;
    for (std::size_t index = 0; index < content.bytes.size(); ++index)
    {
        telling = telling || (content.fixed[index] && content.bytes[index] != 0);
    }
    if (!telling || static_cast<std::size_t>(std::ranges::count(content.fixed, true)) < MinimumSearchBytes)
    {
        return {};
    }
    return content;
}

bool CodeMatcher::ContentMatches(const ContentPattern& content, std::uint32_t targetAddress) const
{
    const std::span<const std::uint8_t> there = target.Read(targetAddress);
    if (content.bytes.empty() || there.size() < content.bytes.size())
    {
        return false;
    }
    for (std::size_t index = 0; index < content.bytes.size(); ++index)
    {
        if (content.fixed[index] && there[index] != content.bytes[index])
        {
            return false;
        }
    }
    // a whole string, not the end of a longer one
    return !content.wholeString ||
           (!target.Read(targetAddress - 1).empty() && target.Read(targetAddress - 1).front() == 0);
}

std::optional<CodeMatcher::Match> CodeMatcher::FindByContent(std::uint32_t address) const
{
    const ContentPattern content = GetContentPattern(address);
    if (content.bytes.empty())
    {
        return std::nullopt;
    }
    std::vector<std::uint32_t> hits = FindPattern(target, target.GetDataRanges(), content.bytes, content.fixed);
    std::erase_if(hits, [&](std::uint32_t hit) { return !ContentMatches(content, hit); });
    if (hits.size() != 1)
    {
        return std::nullopt;
    }
    return Match{hits.front(), Confidence::Exact, {}};
}

// Code no compared function holds: where the same instructions are in the target. Inside an exact
// function, the same distance from its start; else the place its neighbours' shift gives when the
// code from there compares equal, else the one place of the target where it is equal, else the one
// place where it keeps its shape (Probable), else the neighbours' place when it starts the same
// (Probable).
std::optional<CodeMatcher::Match> CodeMatcher::FindCode(std::uint32_t address) const
{
    if (const auto next = functions.upper_bound(address); next != functions.begin())
    {
        const auto& [start, match] = *std::prev(next);
        std::uint32_t end = start;
        for (const Instruction& instruction : Sweep(source, start))
        {
            end += instruction.length;
        }
        if (match.confidence == Confidence::Exact && address < end)
        {
            return Match{match.address + (address - start), Confidence::Exact, {}};
        }
    }
    const std::optional<std::pair<std::uint32_t, Comparison>> placed = CompareAtNeighbourShift(address);
    if (placed && placed->second.exact)
    {
        return Match{placed->first, Confidence::Exact, {}};
    }
    for (const bool shapeOnly : {false, true})
    {
        std::optional<std::pair<std::uint32_t, Comparison>> only;
        int places = 0;
        for (const std::uint32_t hit : Search(address, shapeOnly))
        {
            Comparison comparison = Compare(address, hit);
            if (shapeOnly ? comparison.sameShape : comparison.exact)
            {
                ++places;
                only.emplace(hit, std::move(comparison));
            }
        }
        if (places == 1)
        {
            return shapeOnly ? Match{only->first, Confidence::Probable,
                                     std::format("the only place with the same instructions; their numbers differ "
                                                 "from instruction {} of {}", only->second.equalPrefix + 1,
                                                 only->second.sourceLength)}
                             : Match{only->first, Confidence::Exact, {}};
        }
    }
    if (placed && IsProbable(placed->second))
    {
        return Match{placed->first, Confidence::Probable,
                     std::format("placed by the shift of its neighbours; the code from there differs from "
                                 "instruction {} of {}", placed->second.equalPrefix + 1, placed->second.sourceLength)};
    }
    return std::nullopt;
}

// Data only code nothing compared names: the source's instructions that hold its address, found in
// the target by their code (FindCode), and the address the target's instructions hold there.
std::optional<CodeMatcher::Match> CodeMatcher::FindByReference(std::uint32_t address) const
{
    std::array<std::uint8_t, sizeof(address)> value{};
    std::memcpy(value.data(), &address, sizeof(address));
    std::map<std::uint32_t, int> found;  // the target's address -> instructions that hold it
    bool allExact = true;
    int references = 0;
    for (const ExecutableImage::Range& range : source.GetCodeRanges())
    {
        const std::span<const std::uint8_t> mapped = source.Read(range.start);
        const std::span<const std::uint8_t> code = mapped.first(std::min<std::size_t>(range.end - range.start, mapped.size()));
        for (auto at = std::search(code.begin(), code.end(), value.begin(), value.end());
             at != code.end() && references < MaxReferences; at = std::search(at + 1, code.end(), value.begin(), value.end()))
        {
            const std::uint32_t field = range.start + static_cast<std::uint32_t>(at - code.begin());
            // the instruction whose address field these bytes are
            for (std::uint32_t back = 1; back <= MaxFieldOffset && back <= field - range.start; ++back)
            {
                const std::optional<Instruction> instruction = Decode(source, field - back);
                const auto holds = [&](const AddressField& each)
                { return each.offset == back && each.size == sizeof(address) && !each.relative && each.value == address; };
                if (!instruction || std::ranges::none_of(instruction->fields, holds))
                {
                    continue;
                }
                ++references;
                const std::optional<Match> there = FindCode(field - back);
                const std::optional<Instruction> copy = there ? Decode(target, there->address) : std::nullopt;
                if (copy && SameShape(*instruction, *copy))
                {
                    const auto index = static_cast<std::size_t>(std::ranges::find_if(instruction->fields, holds) -
                                                                instruction->fields.begin());
                    ++found[copy->fields[index].value];
                    allExact = allExact && there->confidence == Confidence::Exact;
                }
                break;
            }
        }
    }
    if (found.empty())
    {
        return std::nullopt;
    }
    std::pair<std::uint32_t, int> top{0, 0};
    int total = 0;
    for (const auto& [each, count] : found)
    {
        total += count;
        if (count > top.second)
        {
            top = {each, count};
        }
    }
    std::string note;
    if (top.second != total)
    {
        note = std::format("only {} of {} instructions that hold it agree", top.second, total);
    }
    else if (!allExact)
    {
        note = "read from instructions found by their shape only";
    }
    return Match{top.first, note.empty() ? Confidence::Exact : Confidence::Probable, note};
}

std::optional<CodeMatcher::Match> CodeMatcher::FindAddress(std::uint32_t address) const
{
    if (source.IsHeader(address))
    {
        return Match{address, Confidence::Exact, {}};
    }
    if (std::optional<Match> function = FindFunction(address))
    {
        return function;
    }
    std::string note;
    if (const std::optional<std::uint32_t> voted = GetTopVote(address, note))
    {
        return Match{*voted, Confidence::Exact, note};
    }
    if (source.IsCode(address))
    {
        return FindCode(address);
    }
    if (std::optional<Match> content = FindByContent(address))
    {
        return content;
    }
    if (std::optional<Match> referenced = FindByReference(address))
    {
        return referenced;
    }

    // the nearest address the matched code references, with the same distance; certain when the
    // target's content there is the same
    std::optional<Match> nearest;
    std::uint32_t nearestDistance = NearbyDistance + 1;
    const auto consider = [&](std::uint32_t referenced)
    {
        const std::uint32_t distance = referenced > address ? referenced - address : address - referenced;
        std::string ignored;
        const std::optional<std::uint32_t> voted = GetTopVote(referenced, ignored);
        if (distance < nearestDistance && voted)
        {
            nearestDistance = distance;
            nearest = Match{static_cast<std::uint32_t>(*voted + (static_cast<std::int64_t>(address) - referenced)),
                            Confidence::Probable,
                            std::format("not referenced by the matched code: placed {:#x} bytes {} {:#010x}",
                                        distance, referenced > address ? "before" : "after", *voted)};
        }
    };
    const auto above = votes.upper_bound(address);
    if (above != votes.end())
    {
        consider(above->first);
    }
    if (above != votes.begin())
    {
        consider(std::prev(above)->first);
    }
    if (nearest && ContentMatches(GetContentPattern(address), nearest->address))
    {
        nearest->confidence = Confidence::Exact;
        nearest->note.clear();
    }
    return nearest;
}

std::map<std::uint32_t, int> CodeMatcher::GetNumberChanges(std::uint32_t value) const
{
    const auto found = numberChanges.find(value);
    return found == numberChanges.end() ? std::map<std::uint32_t, int>{} : found->second;
}

std::optional<std::vector<std::uint32_t>> CodeMatcher::ReadOperands(std::uint32_t function, std::uint32_t value,
                                                                    std::string& problem) const
{
    const auto found = functions.find(function);
    if (found == functions.end())
    {
        problem = "its function is not found in the other build";
        return std::nullopt;
    }
    const std::vector<Instruction> from = Sweep(source, function);
    const std::vector<Instruction> to = Sweep(target, found->second.address);
    const std::uint32_t negated = 0u - value;
    std::vector<std::uint32_t> values;
    bool aligned = true;
    for (std::size_t index = 0; index < from.size(); ++index)
    {
        const Instruction& first = from[index];
        aligned = aligned && index < to.size() && SameShape(first, to[index]);
        // which operand holds the value: an immediate (index), or the displacement (-1)
        std::optional<std::ptrdiff_t> operand;
        bool isNegated = false;
        for (std::size_t immediate = 0; immediate < first.immediates.size() && !operand; ++immediate)
        {
            if (first.immediates[immediate] == value || first.immediates[immediate] == negated)
            {
                operand = static_cast<std::ptrdiff_t>(immediate);
                isNegated = first.immediates[immediate] != value;
            }
        }
        if (!operand && first.displacementSize != 0 && !first.stackDisplacement && first.displacement == value)
        {
            operand = -1;
        }
        if (!operand)
        {
            continue;
        }
        if (!aligned)
        {
            problem = std::format("the function changed before instruction {} of {}, which holds it", index + 1,
                                  from.size());
            return std::nullopt;
        }
        const Instruction& second = to[index];
        const std::uint32_t read = *operand < 0 ? second.displacement : second.immediates[static_cast<std::size_t>(*operand)];
        values.push_back(isNegated ? 0u - read : read);
    }
    if (values.empty())
    {
        problem = "no instruction of its function holds it";
        return std::nullopt;
    }
    return values;
}

std::size_t CodeMatcher::CoverInstructions(const ExecutableImage& image, std::uint32_t address,
                                           std::size_t minimumLength, bool& hasRelative)
{
    hasRelative = false;
    std::size_t length = 0;
    while (length < minimumLength)
    {
        const std::optional<Instruction> instruction = Decode(image, address + static_cast<std::uint32_t>(length));
        if (!instruction)
        {
            return 0;
        }
        hasRelative = hasRelative || std::ranges::any_of(instruction->fields, &AddressField::relative);
        length += instruction->length;
    }
    return length;
}

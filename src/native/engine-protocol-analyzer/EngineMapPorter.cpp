// EngineMapPorter.cpp

#include "EngineMapPorter.h"

#include "CodeMatcher.h"
#include "ExecutableImage.h"

#include <toml++/toml.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <string_view>

namespace
{
    constexpr std::array<std::string_view, 6> HeaderKeys{"name",         "game-version",      "language",
                                                         "distribution", "executable-sha256", "done"};

    std::optional<std::vector<std::uint8_t>> ParseBytes(std::string_view text)
    {
        constexpr std::string_view Separators = " \t";
        std::vector<std::uint8_t> bytes;
        std::size_t position = text.find_first_not_of(Separators);
        while (position != std::string_view::npos)
        {
            const std::size_t end = std::min(text.find_first_of(Separators, position), text.size());
            unsigned value = 0;
            const auto [last, status] = std::from_chars(text.data() + position, text.data() + end, value, 16);
            if (status != std::errc() || last != text.data() + end || value > 0xFF)
            {
                return std::nullopt;
            }
            bytes.push_back(static_cast<std::uint8_t>(value));
            position = text.find_first_not_of(Separators, end);
        }
        return bytes;
    }

    std::string FormatBytes(std::span<const std::uint8_t> bytes)
    {
        std::string text;
        for (const std::uint8_t value : bytes)
        {
            text += std::format("{}{:02X}", text.empty() ? "" : " ", value);
        }
        return text;
    }

    std::string Quote(std::string_view text)
    {
        std::string quoted = "\"";
        for (const char character : text)
        {
            if (character == '"' || character == '\\')
            {
                quoted += '\\';
            }
            quoted += character;
        }
        return quoted + '"';
    }

    // As wide as the number it replaces: 0x005D5490 stays eight digits.
    std::string FormatNumber(std::string_view replaced, std::uint32_t value)
    {
        if (replaced.size() > 2 && (replaced.starts_with("0x") || replaced.starts_with("0X")))
        {
            return std::format("0x{:0{}X}", value, replaced.size() - 2);
        }
        return std::to_string(value);
    }

    bool IsHexDigit(char character) { return std::isxdigit(static_cast<unsigned char>(character)) != 0; }

    // The characters of the value that starts at column: a quoted string, or a number / boolean.
    std::size_t GetTokenLength(std::string_view line, std::size_t column)
    {
        if (column >= line.size())
        {
            return 0;
        }
        std::size_t end = column + 1;
        if (line[column] == '"')
        {
            while (end < line.size() && line[end] != '"')
            {
                end += line[end] == '\\' ? 2 : 1;
            }
            return std::min(end + 1, line.size()) - column;
        }
        while (end < line.size() && (std::isalnum(static_cast<unsigned char>(line[end])) != 0 ||
                                     line[end] == '_' || line[end] == '+' || line[end] == '-' || line[end] == '.'))
        {
            ++end;
        }
        return end - column;
    }

    // Where the comment of a line starts (a '#' outside a string), npos when it has none.
    std::size_t FindComment(std::string_view line)
    {
        bool quoted = false;
        for (std::size_t index = 0; index < line.size(); ++index)
        {
            if (line[index] == '"')
            {
                quoted = !quoted;
            }
            else if (line[index] == '#' && !quoted)
            {
                return index;
            }
        }
        return std::string_view::npos;
    }

    // The source map's text, changed value by value at the positions toml++ read them from.
    class MapText
    {
    public:
        explicit MapText(std::string_view text)
        {
            for (std::size_t start = 0; start < text.size();)
            {
                std::size_t end = text.find('\n', start);
                end = end == std::string_view::npos ? text.size() : end + 1;
                const std::string_view line = text.substr(start, end - start);
                std::size_t contentEnd = line.size();
                while (contentEnd > 0 && (line[contentEnd - 1] == '\n' || line[contentEnd - 1] == '\r'))
                {
                    --contentEnd;
                }
                lines.push_back({std::string(line.substr(0, contentEnd)), std::string(line.substr(contentEnd)), {}, {}});
                start = end;
            }
        }

        std::size_t GetLineCount() const { return lines.size(); }
        const std::string& GetLine(std::size_t index) const { return lines[index].text; }

        std::string_view GetToken(const toml::node& node) const
        {
            const std::optional<std::size_t> index = Find(node);
            const std::size_t column = node.source().begin.column - 1;
            return index ? std::string_view(lines[*index].text).substr(column, GetTokenLength(lines[*index].text, column))
                         : std::string_view{};
        }

        void Replace(const toml::node& node, std::string text)
        {
            if (const std::optional<std::size_t> index = Find(node))
            {
                const std::size_t column = node.source().begin.column - 1;
                ReplaceAt(*index, column, GetTokenLength(lines[*index].text, column), std::move(text));
            }
        }

        void ReplaceAt(std::size_t index, std::size_t column, std::size_t length, std::string text)
        {
            lines[index].edits.push_back({column, length, std::move(text)});
        }

        void Check(const toml::node& node, std::string note)
        {
            if (const std::optional<std::size_t> index = Find(node))
            {
                CheckLine(*index, std::move(note));
            }
        }

        // once per line and note: a list's elements share their line
        void CheckLine(std::size_t index, std::string note)
        {
            std::vector<std::string>& checks = lines[index].checks;
            if (std::ranges::find(checks, note) == checks.end())
            {
                checks.push_back(std::move(note));
                ++checkCount;
            }
        }

        std::size_t GetCheckCount() const { return checkCount; }

        std::string Write(const std::vector<std::string>& header) const
        {
            const std::string newline = lines.empty() || lines.front().ending.empty() ? "\n" : lines.front().ending;
            std::string text;
            for (const std::string& headerLine : header)
            {
                text += headerLine + newline;
            }
            for (Line line : lines)
            {
                std::ranges::sort(line.edits, std::greater{}, &Edit::column);
                for (const Edit& edit : line.edits)
                {
                    line.text.replace(edit.column, edit.length, edit.text);
                }
                for (std::size_t index = 0; index < line.checks.size(); ++index)
                {
                    line.text += (index == 0 ? "   # CHECK: " : "; ") + line.checks[index];
                }
                text += line.text + line.ending;
            }
            return text;
        }

    private:
        struct Edit
        {
            std::size_t column = 0;
            std::size_t length = 0;
            std::string text;
        };
        struct Line
        {
            std::string text;
            std::string ending;
            std::vector<Edit> edits;
            std::vector<std::string> checks;
        };

        std::optional<std::size_t> Find(const toml::node& node) const
        {
            const toml::source_position position = node.source().begin;
            if (position.line == 0 || position.line > lines.size() || position.column == 0)
            {
                return std::nullopt;
            }
            return position.line - 1;
        }

        std::vector<Line> lines;
        std::size_t checkCount = 0;
    };

    // hta.exe, or a DLL of the game a section names (module = "..."): its values are offsets from
    // the DLL's image base, its comments name addresses at that base.
    struct Module
    {
        std::string name;
        ExecutableImage source;
        ExecutableImage target;
        bool relative = false;
        std::vector<std::uint32_t> functions;
        std::unique_ptr<CodeMatcher> matcher;

        std::uint32_t ToSource(std::uint32_t value) const { return relative ? source.GetBase() + value : value; }
        std::uint32_t FromTarget(std::uint32_t address) const { return relative ? address - target.GetBase() : address; }
        // An address of the module, not a small offset that falls into a DLL's headers.
        bool IsAddress(std::uint32_t value) const
        {
            const std::uint32_t address = ToSource(value);
            return source.Contains(address) && !(relative && source.IsHeader(address));
        }
    };

    struct Counts
    {
        int exact = 0;
        int changed = 0;
        int probable = 0;
        int missing = 0;

        void Add(const CodeMatcher::Match& match)
        {
            switch (match.confidence)
            {
            case CodeMatcher::Confidence::Exact: ++exact; break;
            case CodeMatcher::Confidence::Changed: ++changed; break;
            case CodeMatcher::Confidence::Probable: ++probable; break;
            }
        }
    };

    bool NeedsCheck(const CodeMatcher::Match& match)
    {
        return match.confidence != CodeMatcher::Confidence::Exact || !match.note.empty();
    }

    std::string Describe(const CodeMatcher::Match& match)
    {
        switch (match.confidence)
        {
        case CodeMatcher::Confidence::Changed: return "changed: " + match.note;
        case CodeMatcher::Confidence::Probable: return "probable: " + match.note;
        default: return match.note;
        }
    }

    // A part of the new file's name.
    bool IsNamePart(std::string_view text)
    {
        return !text.empty() && std::ranges::all_of(text, [](char character)
                                                    { return std::isalnum(static_cast<unsigned char>(character)) != 0 ||
                                                             character == '.' || character == '-' || character == '_'; });
    }

    // The section each line belongs to: a comment block belongs to what follows it (a section
    // header included), the lines before the first section to none.
    std::vector<std::string> GetLineSections(const MapText& map)
    {
        std::vector<std::string> own(map.GetLineCount());
        std::string current;
        for (std::size_t index = 0; index < map.GetLineCount(); ++index)
        {
            const std::string_view line = map.GetLine(index);
            const std::size_t start = line.find_first_not_of(" \t");
            if (start != std::string_view::npos && line[start] == '[')
            {
                const std::size_t end = line.find(']', start);
                current = std::string(line.substr(start + 1, end == std::string_view::npos ? 0 : end - start - 1));
            }
            own[index] = current;
        }
        std::vector<std::string> sections(map.GetLineCount());
        std::string following;
        for (std::size_t index = map.GetLineCount(); index-- > 0;)
        {
            const std::string_view line = map.GetLine(index);
            const std::size_t start = line.find_first_not_of(" \t");
            const bool commentOrBlank = start == std::string_view::npos || line[start] == '#';
            if (!commentOrBlank)
            {
                following = own[index];
            }
            sections[index] = commentOrBlank ? following : own[index];
        }
        return sections;
    }
}

std::optional<EngineMapPortResult> PortEngineMap(const EngineMapPortRequest& request, std::string& error)
{
    std::ifstream stream(request.sourceMap, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    if (text.empty())
    {
        error = "cannot read " + request.sourceMap.string();
        return std::nullopt;
    }
    const std::string mapName = request.sourceMap.filename().string();
    toml::parse_result parsed = toml::parse(text, request.sourceMap.string());
    if (!parsed)
    {
        error = std::format("{}: line {}: {}", mapName, parsed.error().source().begin.line, parsed.error().description());
        return std::nullopt;
    }
    const toml::table& root = parsed.table();
    for (const std::string_view key : HeaderKeys)
    {
        if (!root.contains(key))
        {
            error = std::format("{} has no {} in its header (name, game-version, language, distribution, "
                                "executable-sha256, done)", mapName, key);
            return std::nullopt;
        }
    }
    if (!root["done"].value_or(false))
    {
        error = mapName + " is not done (done = false in its header): only a done file, every value checked, can be "
                          "the source";
        return std::nullopt;
    }

    const std::string sourceVersion = root["game-version"].value_or(std::string{});
    const std::string sourceLanguage = root["language"].value_or(std::string{});
    const std::string sourceDistribution = root["distribution"].value_or(std::string{});
    const std::string language = request.language.empty() ? sourceLanguage : request.language;
    const std::string distribution = request.distribution.empty() ? sourceDistribution : request.distribution;
    if (!IsNamePart(request.version) || !IsNamePart(language) || !IsNamePart(distribution))
    {
        error = "the version, language and distribution may hold only letters, digits, '.', '-' and '_'";
        return std::nullopt;
    }
    EngineMapPortResult result;
    result.file = request.sourceMap.parent_path() / std::format("hta-{}-{}-{}.toml", language, distribution, request.version);
    std::error_code existsError;
    if (std::filesystem::exists(result.file, existsError))
    {
        error = result.file.string() + " exists already: rename or delete it first (it may hold a person's checks)";
        return std::nullopt;
    }

    // the modules: hta.exe, and each DLL a section names, from the folder of each hta.exe
    std::map<std::string, std::unique_ptr<Module>> modules;
    const auto loadModule = [&](const std::string& name, const std::filesystem::path& sourcePath,
                                const std::filesystem::path& targetPath, bool relative) -> Module*
    {
        std::optional<ExecutableImage> source = ExecutableImage::Load(sourcePath, error);
        std::optional<ExecutableImage> target = source ? ExecutableImage::Load(targetPath, error) : std::nullopt;
        if (!source || !target)
        {
            error += std::format(" ({} is needed next to each hta.exe; EngineProtocol's loader keeps the game's "
                                 "input_di8.dll as input_di8_orig.dll)", name);
            return nullptr;
        }
        auto module = std::make_unique<Module>(Module{name, std::move(*source), std::move(*target), relative, {}, {}});
        module->matcher = std::make_unique<CodeMatcher>(module->source, module->target);
        return (modules[name] = std::move(module)).get();
    };
    Module* const executable = loadModule("hta.exe", request.sourceExecutable, request.targetExecutable, false);
    if (executable == nullptr)
    {
        return std::nullopt;
    }
    std::map<std::string, Module*, std::less<>> sectionModules;
    for (const auto& [sectionKey, sectionNode] : root)
    {
        const toml::table* section = sectionNode.as_table();
        const std::optional<std::string> name = section ? (*section)["module"].value<std::string>() : std::nullopt;
        if (!name)
        {
            continue;
        }
        Module* module = modules.contains(*name) ? modules[*name].get() : nullptr;
        if (module == nullptr)
        {
            module = loadModule(*name, request.sourceExecutable.parent_path() / *name,
                                request.targetExecutable.parent_path() / *name, true);
            if (module == nullptr)
            {
                return std::nullopt;
            }
        }
        sectionModules[std::string(sectionKey.str())] = module;
    }
    const auto moduleOf = [&](std::string_view section) -> Module&
    {
        const auto found = sectionModules.find(section);
        return found == sectionModules.end() ? *executable : *found->second;
    };

    // every function the map names, checked against its module's source build
    std::size_t differing = 0;
    std::size_t functionCount = 0;
    std::string firstDiffering;
    for (const auto& [sectionKey, sectionNode] : root)
    {
        const toml::table* section = sectionNode.as_table();
        if (section == nullptr)
        {
            continue;
        }
        Module& module = moduleOf(sectionKey.str());
        for (const auto& [key, value] : *section)
        {
            const toml::table* function = value.as_table();
            if (function == nullptr || !function->contains("address"))
            {
                continue;
            }
            const std::optional<std::int64_t> address = (*function)["address"].value<std::int64_t>();
            const std::optional<std::vector<std::uint8_t>> code = ParseBytes((*function)["code"].value_or(std::string{}));
            if (!address || !code || code->empty())
            {
                error = std::format("{}: [{}] {} must be {{ address = 0x..., code = \"..\" }}", mapName, sectionKey.str(),
                                    key.str());
                return std::nullopt;
            }
            const std::uint32_t sourceAddress = module.ToSource(static_cast<std::uint32_t>(*address));
            const std::span<const std::uint8_t> bytes = module.source.Read(sourceAddress);
            if (bytes.size() < code->size() || !std::equal(code->begin(), code->end(), bytes.begin()))
            {
                if (differing++ == 0)
                {
                    firstDiffering = std::format("[{}] {} in {}", sectionKey.str(), key.str(), module.name);
                }
            }
            module.functions.push_back(sourceAddress);
            ++functionCount;
        }
    }
    if (differing != 0)
    {
        error = std::format("{} of the {} functions of {} differ in the given source build (the first: {}): the map "
                            "is not made for it", differing, functionCount, mapName, firstDiffering);
        return std::nullopt;
    }
    if (executable->source.GetSha256() != root["executable-sha256"].value_or(std::string{}))
    {
        result.report.push_back("Note: the source executable's SHA-256 is not the map's executable-sha256 (its code "
                                "matches the map).");
    }
    for (const auto& [name, module] : modules)
    {
        module->matcher->Run(module->functions);
    }

    MapText map(text);
    Counts functionCounts;
    Counts addressCounts;
    int valuesVerified = 0;
    int valuesChanged = 0;
    std::set<std::uint32_t> unverifiedLines;  // a list's elements count once

    const auto portNumber = [&](Module& module, const toml::node& node)
    {
        const std::optional<std::int64_t> value = node.value<std::int64_t>();
        if (!value || *value < 0 || *value > std::numeric_limits<std::uint32_t>::max())
        {
            return;
        }
        const auto number = static_cast<std::uint32_t>(*value);
        if (!module.IsAddress(number))
        {
            // a constant, an offset, an id: nothing names an instruction that holds it
            unverifiedLines.insert(node.source().begin.line);
            const std::map<std::uint32_t, int> changes = module.matcher->GetNumberChanges(number);
            std::string list;
            for (const auto& [to, times] : changes)
            {
                list += std::format("{}{:#x} ({}x)", list.empty() ? "" : ", ", to, times);
            }
            map.Check(node, list.empty() ? "not verified (give it an in = \"section.key\")"
                                         : std::format("not verified; the functions that changed hold {:#x} as {} "
                                                       "in some instructions", number, list));
            return;
        }
        const std::optional<CodeMatcher::Match> match = module.matcher->FindAddress(module.ToSource(number));
        if (!match)
        {
            ++addressCounts.missing;
            map.Check(node, "address not found in the other build: copied unchanged");
            return;
        }
        map.Replace(node, FormatNumber(map.GetToken(node), module.FromTarget(match->address)));
        addressCounts.Add(*match);
        if (NeedsCheck(*match))
        {
            map.Check(node, Describe(*match));
        }
    };

    const auto portValue = [&](const toml::table& entry)
    {
        const toml::node& valueNode = *entry.get("value");
        const std::optional<std::int64_t> value = valueNode.value<std::int64_t>();
        const std::string in = entry["in"].value_or(std::string{});
        const std::size_t dot = in.find('.');
        const std::string inSection = in.substr(0, dot);
        const std::optional<std::int64_t> function =
            dot == std::string::npos ? std::nullopt : root[inSection][in.substr(dot + 1)]["address"].value<std::int64_t>();
        if (!value || *value < 0 || *value > std::numeric_limits<std::uint32_t>::max() || !function)
        {
            unverifiedLines.insert(valueNode.source().begin.line);
            map.Check(valueNode, std::format("not verified: in = \"{}\" names no function of the map", in));
            return;
        }
        Module& module = moduleOf(inSection);
        std::string problem;
        const std::optional<std::vector<std::uint32_t>> read = module.matcher->ReadOperands(
            module.ToSource(static_cast<std::uint32_t>(*function)), static_cast<std::uint32_t>(*value), problem);
        if (!read)
        {
            unverifiedLines.insert(valueNode.source().begin.line);
            map.Check(valueNode, "not verified: " + problem);
            return;
        }
        if (std::ranges::adjacent_find(*read, std::not_equal_to{}) != read->end())
        {
            std::string list;
            for (const std::uint32_t each : *read)
            {
                list += std::format("{}{:#x}", list.empty() ? "" : ", ", each);
            }
            unverifiedLines.insert(valueNode.source().begin.line);
            map.Check(valueNode, std::format("not verified: the instructions of {} that hold it read {}", in, list));
            return;
        }
        if (read->front() == *value)
        {
            ++valuesVerified;
            return;
        }
        ++valuesChanged;
        const std::string changed = FormatNumber(map.GetToken(valueNode), read->front());
        map.Check(valueNode, std::format("changed in the other build: {} -> {}", map.GetToken(valueNode), changed));
        map.Replace(valueNode, changed);
    };

    const auto portFunction = [&](std::string_view section, Module& module, const toml::table& function)
    {
        const toml::node& addressNode = *function.get("address");
        const toml::node& codeNode = *function.get("code");
        const std::uint32_t address = module.ToSource(static_cast<std::uint32_t>(addressNode.value_or(std::int64_t{0})));
        const std::vector<std::uint8_t> code = ParseBytes(codeNode.value_or(std::string{})).value_or(std::vector<std::uint8_t>{});
        const std::optional<CodeMatcher::Match> match =
            module.source.IsHeader(address) ? std::optional(CodeMatcher::Match{address, CodeMatcher::Confidence::Exact, {}})
                                            : module.matcher->FindFunction(address);
        if (!match)
        {
            ++functionCounts.missing;
            map.Check(addressNode, "not found in the other build: copied unchanged");
            return;
        }
        std::size_t length = code.size();
        if ((section == "hooks" || section == "test-patches" || module.relative) && !module.target.IsHeader(match->address))
        {
            // moved into a trampoline or overwritten: whole instructions. A hook of a call site
            // (its code is the call) has a relative call in the source build's code too.
            bool hasRelative = false;
            bool sourceHasRelative = false;
            length = CodeMatcher::CoverInstructions(module.target, match->address, code.size(), hasRelative);
            CodeMatcher::CoverInstructions(module.source, address, code.size(), sourceHasRelative);
            if (length == 0)
            {
                map.Check(codeNode, "its code there cannot be decoded");
                length = code.size();
            }
            else if (hasRelative && !sourceHasRelative && section != "test-patches")
            {
                map.Check(codeNode, "a relative jump or call in the code a patch moves: choose other instructions");
            }
        }
        const std::span<const std::uint8_t> there = module.target.Read(match->address);
        const std::span<const std::uint8_t> bytes = there.first(std::min(length, there.size()));
        map.Replace(addressNode, FormatNumber(map.GetToken(addressNode), module.FromTarget(match->address)));
        map.Replace(codeNode, Quote(FormatBytes(bytes)));
        if (function.contains("patch") && !std::ranges::equal(bytes, code))
        {
            map.Check(codeNode, "its code differs from the source build's: check the patch");
        }
        functionCounts.Add(*match);
        if (NeedsCheck(*match))
        {
            map.Check(addressNode, Describe(*match));
        }
    };

    for (const auto& [sectionKey, sectionNode] : root)
    {
        const toml::table* section = sectionNode.as_table();
        if (section == nullptr)
        {
            continue;
        }
        const std::string_view sectionName = sectionKey.str();
        Module& module = moduleOf(sectionName);
        for (const auto& [key, value] : *section)
        {
            if (const toml::table* entry = value.as_table(); entry != nullptr && entry->contains("address"))
            {
                portFunction(sectionName, module, *entry);
            }
            else if (entry != nullptr && entry->contains("value"))
            {
                portValue(*entry);
            }
            else if (value.is_integer())
            {
                portNumber(module, value);
            }
            else if (const toml::array* list = value.as_array())
            {
                for (const toml::node& element : *list)
                {
                    portNumber(module, element);
                }
            }
        }
    }

    // the addresses in the comments, each in the module of the comment's section
    int commentsTranslated = 0;
    int commentsUnresolved = 0;
    const std::vector<std::string> lineSections = GetLineSections(map);
    for (std::size_t index = 0; index < map.GetLineCount(); ++index)
    {
        const std::string& line = map.GetLine(index);
        const std::size_t comment = FindComment(line);
        if (comment == std::string::npos)
        {
            continue;
        }
        const Module& module = moduleOf(lineSections[index]);
        for (std::size_t position = line.find("0x", comment); position != std::string::npos;
             position = line.find("0x", position + 2))
        {
            std::size_t end = position + 2;
            while (end < line.size() && IsHexDigit(line[end]))
            {
                ++end;
            }
            const std::size_t digits = end - position - 2;
            if (digits < 6 || digits > 8 || (end < line.size() && std::isalnum(static_cast<unsigned char>(line[end])) != 0) ||
                (position > 0 && std::isalnum(static_cast<unsigned char>(line[position - 1])) != 0))
            {
                continue;
            }
            std::uint32_t address = 0;
            std::from_chars(line.data() + position + 2, line.data() + end, address, 16);
            if (!module.source.Contains(address) || module.source.IsHeader(address))
            {
                continue;
            }
            const std::optional<CodeMatcher::Match> match = module.matcher->FindAddress(address);
            if (!match)
            {
                ++commentsUnresolved;
                map.CheckLine(index, std::format("the comment's {:#010x} is not found in the other build", address));
                continue;
            }
            map.ReplaceAt(index, position, end - position, std::format("0x{:0{}X}", match->address, digits));
            ++commentsTranslated;
            if (NeedsCheck(*match))
            {
                ++commentsUnresolved;
                map.CheckLine(index, std::format("the comment's {:#010x}: {}", address, Describe(*match)));
            }
        }
    }

    // the header: the other build, not done
    std::string name = root["name"].value_or(std::string{});
    if (const std::size_t at = name.find(sourceVersion); !sourceVersion.empty() && at != std::string::npos)
    {
        name.replace(at, sourceVersion.size(), request.version);
    }
    map.Replace(*root.get("name"), Quote(name));
    if (language != sourceLanguage || distribution != sourceDistribution)
    {
        map.Check(*root.get("name"), "it may still name the source's language or distribution");
    }
    map.Replace(*root.get("game-version"), Quote(request.version));
    map.Replace(*root.get("language"), Quote(language));
    map.Replace(*root.get("distribution"), Quote(distribution));
    map.Replace(*root.get("executable-sha256"), Quote(executable->target.GetSha256()));
    map.Replace(*root.get("done"), "false");

    const std::vector<std::string> summary{
        std::format("Functions: {} exact, {} changed, {} probable, {} not found.", functionCounts.exact,
                    functionCounts.changed, functionCounts.probable, functionCounts.missing),
        std::format("Addresses: {} found, {} placed near a referenced one, {} not found.",
                    addressCounts.exact + addressCounts.changed, addressCounts.probable, addressCounts.missing),
        std::format("Values: {} verified by their in, {} changed, {} not verified.", valuesVerified, valuesChanged,
                    unverifiedLines.size()),
        std::format("Comment addresses: {} translated, {} to check.", commentsTranslated, commentsUnresolved),
        std::format("Code compared: {} functions of hta.exe (the map's and those they reach): {} equal, {} the "
                    "same but for numbers.", executable->matcher->GetComparedCount(),
                    executable->matcher->GetEqualCount(), executable->matcher->GetSameShapeCount()),
        std::format("Lines to check: {}.", map.GetCheckCount()),
    };
    std::vector<std::string> header{
        std::format("# Made by engine-protocol-analyzer from {} (game-version {}) for the hta.exe with", mapName,
                    sourceVersion),
        std::format("# SHA-256 {}.", executable->target.GetSha256()),
        "# Not done: every line with \"CHECK:\" needs a person, then a test in the game, then done = true.",
    };
    for (const std::string& line : summary)
    {
        header.push_back("# " + line);
    }
    // what a person does with each kind of note
    for (const char* line : {
             "#",
             "# How to check: search for \"# CHECK:\". The value on the line is already the analyzer's best one;",
             "# look at it in the other build (a disassembler at that address), correct it when it is wrong,",
             "# then delete the \"# CHECK: ...\" note (a note about this build may stay: \"# this build: ...\").",
             "#  - \"changed\": the address is certain, the function's code differs from the source build's (from",
             "#    the instruction named): check it still does what its comment says; a hook's code must stay",
             "#    whole instructions without a relative jump or call.",
             "#  - \"probable\": placed by its neighbours or as the only place with the same instructions (other",
             "#    numbers): check the code or data there is what the comment describes.",
             "#  - \"not found ... copied unchanged\": still the source build's address: find it by hand.",
             "#  - \"not verified (give it an in ...)\": a constant or offset copied from the source build; no",
             "#    function compared (\"Code compared\" above) holds it as another number, those that do say so:",
             "#    check it in the code that uses it (its comment says where), or give it in = \"section.key\" in",
             "#    the done file so the next run reads it.",
             "#  - \"not verified: ...\" / \"changed in the other build: a -> b\": a value with an in that the",
             "#    analyzer could not read, or read as another number: check it in that function.",
             "#  - \"the comment's 0x...\": an address inside a comment only: correct the comment.",
             "#  - \"its code differs ... check the patch\": a test patch's bytes may no longer fit there.",
             "#  - \"it may still name the source's language or distribution\": correct the name.",
             "# Then set done = true (EngineProtocol skips the file until then) and test in the game.",
         })
    {
        header.emplace_back(line);
    }
    header.emplace_back();
    std::ofstream output(result.file, std::ios::binary);
    output << map.Write(header);
    if (!output)
    {
        error = "cannot write " + result.file.string();
        return std::nullopt;
    }
    result.report.insert(result.report.end(), summary.begin(), summary.end());
    result.report.back() += " Each has \"# CHECK:\" at the end of its line.";
    result.report.push_back("Written: " + result.file.string());
    return result;
}

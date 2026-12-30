#include <main/AssemblyReferences.h>
#include <landstalker/main/RomOffsets.h>

#include <algorithm>
#include <charconv>
#include <cctype>
#include <fstream>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;

namespace
{
using namespace AssemblyAssets;

std::string Upper(std::string_view text)
{
    std::string result(text);
    for (auto& c : result)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return result;
}

std::string_view Trim(std::string_view text)
{
    constexpr auto spaces = " \t\r";
    const auto start = text.find_first_not_of(spaces);
    if (start == std::string_view::npos)
        return {};
    return text.substr(start, text.find_last_not_of(spaces) - start + 1);
}

std::string Word(std::string_view& line)
{
    line = Trim(line);
    auto word = line.substr(0, line.find_first_of(" \t:"));
    line.remove_prefix(word.size());
    return Upper(word);
}

// Evaluate the subset used by the disassembly's build switches. An unknown
// expression cannot prove either branch is active, including the ELSE branch.
std::optional<int> Value(std::string_view expr, const Defines& symbols, int depth = 0)
{
    expr = Trim(expr);
    if (expr.empty() || depth > 32)
        return {};
    int nesting = 0;
    std::size_t split = std::string_view::npos;
    for (std::size_t i = 0; i < expr.size(); ++i)
    {
        const auto c = expr[i];
        if (c == '(') ++nesting;
        if (c == ')') --nesting;
        if (nesting != 0 || i == 0)
            continue;
        if (c == '!' || c == '|' || c == '&')
        {
            split = i;
            break;
        }
        if (c == '=' && split == std::string_view::npos)
            split = i;
    }
    if (split != std::string_view::npos)
    {
        const char op = expr[split];
        const bool doubled = split + 1 < expr.size() && expr[split + 1] == op;
        auto left = Value(expr.substr(0, split), symbols, depth + 1);
        auto right = Value(expr.substr(split + (doubled ? 2 : 1)), symbols, depth + 1);
        if (!left || !right)
            return {};
        if (op == '=') return *left == *right;
        if (op == '&') return *left && *right;
        return *left || *right;
    }
    if (expr.front() == '(' && expr.back() == ')' && nesting == 0)
        return Value(expr.substr(1, expr.size() - 2), symbols, depth + 1);
    if (expr.front() == '~')
    {
        auto inner = Value(expr.substr(1), symbols, depth + 1);
        return inner ? std::optional<int>(!*inner) : std::nullopt;
    }
    if (expr.starts_with("DEF(") && expr.ends_with(')'))
        return symbols.contains(std::string(Trim(expr.substr(4, expr.size() - 5))));
    if (auto it = symbols.find(std::string(expr)); it != symbols.end())
        return Value(it->second, symbols, depth + 1);
    const bool hex = expr.front() == '$';
    int number;
    const auto end = expr.data() + expr.size();
    const auto parsed = std::from_chars(expr.data() + hex, end, number, hex ? 16 : 10);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        return {};
    return number;
}

struct Scanner
{
    fs::path root;
    Defines symbols;
    std::set<fs::path> binaries;
    std::set<fs::path> visiting;

    void Scan(const fs::path& file)
    {
        if (visiting.size() >= 128 || !visiting.insert(file).second)
            throw std::runtime_error("Recursive assembly include: " + file.string());
        std::ifstream input(file);
        if (!input)
            throw std::runtime_error("Cannot read assembly source: " + file.string());

        struct Branch { bool parent; bool remaining; };
        std::vector<Branch> branches;
        bool active = true;
        bool macro = false;
        for (std::string buffer; std::getline(input, buffer);)
        {
            auto line = Trim(buffer);
            if (line.empty() || line.front() == ';' || line.front() == '*')
                continue;
            auto op = Word(line);
            std::string label;
            if (line.starts_with(':'))
            {
                line.remove_prefix(1);
                label = op;
                op = Word(line);
            }
            else if (!line.empty())
            {
                auto rest = line;
                auto second = Word(rest);
                if (second == "MACRO" || second == "EQU" || second == "SET")
                {
                    label = op;
                    op = second;
                    line = rest;
                }
            }
            if (op == "MACRO") macro = true;
            if (op == "ENDM") macro = false;
            if (macro) continue;

            line = Trim(line);
            const auto argument = Trim(line.substr(0, line.find(';')));
            if (op == "IF" || op == "IFDEF" || op == "IFNDEF" || op == "ELSEIF" || op == "IFEQ" || op == "IFNE")
            {
                if (op != "ELSEIF")
                    branches.push_back({active, active});
                if (branches.empty())
                    throw std::runtime_error("Unmatched ELSEIF in " + file.string());
                auto& branch = branches.back();
                const auto key = Upper(argument);
                std::optional<int> take;
                if (op == "IFDEF" || op == "IFNDEF")
                    take = symbols.contains(key) == (op == "IFDEF");
                else
                    take = Value(key, symbols);
                if (op == "IFEQ" && take)
                    take = !*take;
                active = branch.remaining && take && *take;
                branch.remaining = branch.remaining && take && !*take;
            }
            else if (op == "ELSE" || op == "ENDIF")
            {
                if (branches.empty())
                    throw std::runtime_error("Unmatched " + op + " in " + file.string());
                if (op == "ELSE")
                {
                    active = branches.back().remaining;
                    branches.back().remaining = false;
                }
                else
                {
                    active = branches.back().parent;
                    branches.pop_back();
                }
            }
            else if (active && (op == "EQU" || op == "SET") && !label.empty())
                symbols[label] = Upper(argument);
            else if (active && op == "END")
                break;
            else if (active && (op == "INCLUDE" || op == "INCBIN"))
            {
                if (line.empty() || (line.front() != '"' && line.front() != '\''))
                    continue;
                auto end = line.find(line.front(), 1);
                if (end == std::string_view::npos)
                    continue;
                std::string name(line.substr(1, end - 1));
                std::replace(name.begin(), name.end(), '\\', '/');
                const auto path = fs::path(name).lexically_normal();
                if (path.empty() || path.has_root_path() || *path.begin() == "..")
                    continue;
                if (op == "INCLUDE")
                    Scan(root / path);
                else
                    binaries.insert(path);
            }
        }
        if (input.bad() || !branches.empty())
            throw std::runtime_error("Incomplete assembly source: " + file.string());
        visiting.erase(file);
    }
};

// The manifest uses plain comma-separated paths and numbers with empty regional fields.
std::vector<std::string> Fields(std::string line)
{
    if (line.ends_with('\r'))
        line.pop_back();
    std::istringstream input(line + ',');
    std::vector<std::string> fields;
    for (std::string field; std::getline(input, field, ',');)
        fields.push_back(field);
    return fields;
}

std::size_t Number(const std::string& field, int base)
{
    std::size_t value;
    auto end = field.data() + field.size();
    auto [pos, error] = std::from_chars(field.data(), end, value, base);
    if (error != std::errc{} || pos != end)
        throw std::runtime_error("Invalid asset offset or size in rom_assets.csv.");
    return value;
}
}

std::vector<AssemblyAssets::Asset> AssemblyAssets::FindMissing(const Project& build)
{
    const auto project = build.source.parent_path();
    auto manifest = project / "metadata/rom_assets.csv";
    if (!fs::exists(manifest))
        return {};

    Scanner scanner{project, {}, {}, {}};
    for (const auto& [key, value] : build.defines)
        scanner.symbols[Upper(key)] = Upper(value);
    scanner.Scan(build.source);
    std::ifstream input(manifest);
    std::string line;
    std::getline(input, line);
    auto header = Fields(line);
    auto column = std::find(header.begin(), header.end(), build.region);
    if (column == header.end() || header.size() < 3 || header[0] != "path" || header[1] != "size")
        throw std::runtime_error("Cannot find the project region in metadata/rom_assets.csv.");
    const auto index = column - header.begin();
    std::vector<Asset> assets;
    while (std::getline(input, line))
    {
        auto fields = Fields(line);
        if (fields.size() != header.size())
            throw std::runtime_error("Invalid row in metadata/rom_assets.csv.");
        // The manifest describes available ROM slices, not the project's dependencies.
        if (fields[index].empty() || !scanner.binaries.contains(fs::path("assets_packed") / fields[0]))
            continue;

        auto offset = Number(fields[index], 16);
        auto size = Number(fields[1], 10);
        constexpr auto limit = Landstalker::RomOffsets::EXPECTED_SIZE;
        if (offset > limit || size > limit - offset)
            throw std::runtime_error("Asset range exceeds ROM size in rom_assets.csv.");

        fs::path relative(fields[0]);
        if (relative.empty() || relative.has_root_path() || fields[0].find_first_of(":\\") != std::string::npos)
            throw std::runtime_error("Invalid asset path in rom_assets.csv.");
        auto path = project;
        for (const auto& part : fs::path("assets_packed") / relative)
        {
            if (part == ".." || part == ".")
                throw std::runtime_error("Invalid asset path in rom_assets.csv.");
            path /= part;
            if (fs::is_symlink(path))
                throw std::runtime_error("Cannot extract through symbolic link " + path.string());
        }
        if (!fs::is_regular_file(path))
            assets.push_back({path, offset, size});
    }
    if (input.bad())
        throw std::runtime_error("Error reading metadata/rom_assets.csv.");
    return assets;
}

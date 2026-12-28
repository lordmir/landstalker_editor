#include <text/StringTableIO.h>
#include <climits>
#include <codecvt>
#include <locale>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <vector>

namespace StringTableIO
{
using namespace Landstalker;
using Type = StringData::Type;
#if WCHAR_MAX <= 0xffff
using Converter = std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>>;
#else
using Converter = std::wstring_convert<std::codecvt_utf8<wchar_t>>;
#endif

static std::wstring Header(Type mode)
{
    if (mode == Type::INTRO) return IntroString().GetHeaderRow();
    if (mode == Type::END_CREDITS) return EndCreditString().GetHeaderRow();
    return {};
}

static void CheckFields(const std::wstring& line, Type mode)
{
    // The library's tab-separated format stores the negated credit column.
    const bool intro = mode == Type::INTRO;
    size_t start = 0;
    for (int field = 0; field < (intro ? 5 : 2); ++field)
    {
        const auto end = line.find(L'\t', start);
        if (end == std::wstring::npos) throw std::runtime_error("Missing numeric field");
        size_t used = 0;
        const int n = std::stoi(line.substr(start, end - start), &used);
        const int min = intro ? 0 : (field == 0 ? -128 : -127);
        const int max = intro ? 65535 : (field == 0 ? 127 : 128);
        if (used != end - start || n < min || n > max)
            throw std::runtime_error("Invalid numeric field");
        start = end + 1;
    }
    const auto tab = line.find(L'\t', start);
    if (intro ? (tab == std::wstring::npos || line.find(L'\t', tab + 1) != std::wstring::npos)
              : tab != std::wstring::npos)
        throw std::runtime_error("Incorrect number of text fields");
}

void Read(std::istream& input, StringData& data, Type mode)
{
    Converter utf8;
    const auto header = Header(mode);
    const size_t count = data.GetStringCount(mode);
    std::vector<std::wstring> strings;
    std::vector<IntroString> intros;
    std::vector<EndCreditString> credits;
    std::string bytes;
    size_t line = 0;
    while (std::getline(input, bytes))
    {
        ++line;
        try
        {
            if (line == 1 && bytes.compare(0, 3, "\xef\xbb\xbf") == 0) bytes.erase(0, 3);
            if (!bytes.empty() && bytes.back() == '\r') bytes.pop_back();
            const auto text = utf8.from_bytes(bytes);
            if (utf8.converted() != bytes.size() || text.find(L'\0') != std::wstring::npos)
                throw std::runtime_error("Invalid UTF-8 text");
            if (line == 1 && !header.empty())
            {
                if (text != header) throw std::runtime_error("Incorrect table header");
                continue;
            }
            if (line > count + (header.empty() ? 0 : 1)) throw std::runtime_error("Too many rows for this table");
            if (!header.empty()) CheckFields(text, mode);
            if (mode == Type::INTRO) intros.emplace_back(text);
            else if (mode == Type::END_CREDITS)
            {
                credits.emplace_back(text);
                const auto& credit = credits.back();
                if (credit.GetHeight() == -1 && credit.GetColumn() == -1)
                    throw std::runtime_error("Reserved end-of-credits marker");
                if (credit.GetHeight() != -1 && credit.GetColumn() >= 0 && credit.Str().empty())
                    throw std::runtime_error("Single-glyph credit requires text");
            }
            else strings.push_back(text);
        }
        catch (const std::exception& e)
        {
            throw std::runtime_error("Line " + std::to_string(line) + ": " + e.what());
        }
    }
    if (input.bad() || !input.eof()) throw std::runtime_error("Unable to read the file");
    if (!line && !header.empty()) throw std::runtime_error("Missing table header");

    // Preserve IDs, including empty strings. A partial table updates only its prefix.
    for (size_t i = 0; i < strings.size(); ++i) data.SetString(mode, i, strings[i]);
    for (size_t i = 0; i < intros.size(); ++i) data.SetIntroString(i, intros[i]);
    for (size_t i = 0; i < credits.size(); ++i) data.SetEndCreditString(i, credits[i]);
}

void Write(std::ostream& output, const StringData& data, Type mode)
{
    Converter utf8;
    const auto header = Header(mode);
    if (!header.empty()) output << utf8.to_bytes(header) << '\n';
    for (size_t i = 0; i < data.GetStringCount(mode); ++i)
    {
        std::wstring text;
        if (mode == Type::INTRO) text = data.GetIntroString(i).Serialise();
        else if (mode == Type::END_CREDITS) text = data.GetEndCreditString(i).Serialise();
        else text = data.GetString(mode, i);
        output << utf8.to_bytes(text) << '\n';
    }
    if (!output) throw std::runtime_error("Unable to write the file");
}
}

#pragma once

#include <windows.h>
#include "../third_party/md4c/md4c.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cwctype>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace xm {

enum InlineStyle : uint32_t {
    StyleNone          = 0,
    StyleBold          = 1u << 0,
    StyleItalic        = 1u << 1,
    StyleStrike        = 1u << 2,
    StyleCode          = 1u << 3,
    StyleLink          = 1u << 4,
    StyleMath          = 1u << 5,
    StyleSyntaxComment = 1u << 6,
    StyleSyntaxString  = 1u << 7,
    StyleSyntaxKeyword = 1u << 8,
    StyleSyntaxNumber   = 1u << 9,
    StyleSyntaxType     = 1u << 10,
    StyleSyntaxFunction = 1u << 11,
    StyleSyntaxVariable = 1u << 12,
};

struct InlineSpan {
    uint32_t start = 0;
    uint32_t length = 0;
    uint32_t style = StyleNone;
    std::wstring href;
};

enum class BlockKind {
    Heading,
    Paragraph,
    Blockquote,
    Alert,
    ListItem,
    CodeBlock,
    MermaidBlock,
    MathBlock,
    Table,
    Image,
    Hr,
};

enum class AlertKind {
    None,
    Note,
    Tip,
    Important,
    Warning,
    Caution,
};

enum class CellAlign {
    Left,
    Center,
    Right,
};

struct TableCell {
    std::wstring text;
    std::vector<InlineSpan> spans;
    CellAlign align = CellAlign::Left;
    bool isHeader = false;
};

struct TableRow {
    std::vector<TableCell> cells;
    bool isHeader = false;
};

struct Block {
    BlockKind kind = BlockKind::Paragraph;
    int level = 0;               // heading 1..6, or list nesting depth 0..N
    bool ordered = false;
    int orderIndex = 1;
    bool isTask = false;
    bool taskChecked = false;
    AlertKind alertKind = AlertKind::None;

    std::wstring codeLang;
    std::wstring imageSrc;
    std::wstring imageAlt;
    std::wstring linkHref;       // set on linked images [![alt](src)](href)
    std::wstring slug;           // heading or footnote anchor

    std::wstring text;
    std::vector<InlineSpan> spans;
    std::vector<TableRow> rows;

    int sourceLineStart = -1;
    int sourceLineEnd = -1;
    size_t srcByteStart = SIZE_MAX;
    size_t srcByteEnd = 0;
};

struct MarkdownDoc {
    std::vector<Block> blocks;
    size_t wordCount = 0;
    size_t lineCount = 0;
};

inline std::wstring Utf8ToWide(const char* data, size_t len) {
    if (!data || len == 0) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(len), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, data, static_cast<int>(len), out.data(), needed);
    return out;
}

inline std::wstring ToLowerAscii(std::wstring s) {
    for (wchar_t& c : s) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    }
    return s;
}

inline std::wstring TrimWide(const std::wstring& s) {
    size_t start = 0;
    while (start < s.size() && std::iswspace(s[start])) ++start;
    size_t end = s.size();
    while (end > start && std::iswspace(s[end - 1])) --end;
    return s.substr(start, end - start);
}

inline std::wstring DecodeHtmlEntity(const std::wstring& entity) {
    if (entity.size() >= 4 && entity[0] == L'&' && entity[1] == L'#' && entity.back() == L';') {
        unsigned long code = 0;
        if (entity[2] == L'x' || entity[2] == L'X') {
            code = wcstoul(entity.c_str() + 3, nullptr, 16);
        } else {
            code = wcstoul(entity.c_str() + 2, nullptr, 10);
        }
        if (code > 0 && code <= 0xFFFF) {
            return std::wstring(1, static_cast<wchar_t>(code));
        }
        if (code > 0xFFFF && code <= 0x10FFFF) {
            code -= 0x10000;
            std::wstring pair;
            pair.push_back(static_cast<wchar_t>(0xD800 + (code >> 10)));
            pair.push_back(static_cast<wchar_t>(0xDC00 + (code & 0x3FF)));
            return pair;
        }
    }
    if (entity == L"&amp;") return L"&";
    if (entity == L"&lt;") return L"<";
    if (entity == L"&gt;") return L">";
    if (entity == L"&quot;") return L"\"";
    if (entity == L"&apos;") return L"'";
    if (entity == L"&nbsp;") return L" ";
    if (entity == L"&mdash;") return L"\u2014";
    if (entity == L"&ndash;") return L"\u2013";
    if (entity == L"&hellip;") return L"\u2026";
    if (entity == L"&rarr;") return L"\u2192";
    if (entity == L"&larr;") return L"\u2190";
    if (entity == L"&times;") return L"\u00D7";
    if (entity == L"&plusmn;") return L"\u00B1";
    if (entity == L"&copy;") return L"\u00A9";
    if (entity == L"&reg;") return L"\u00AE";
    if (entity == L"&trade;") return L"\u2122";
    if (entity == L"&euro;") return L"\u20AC";
    if (entity == L"&pound;") return L"\u00A3";
    if (entity == L"&yen;") return L"\u00A5";
    if (entity == L"&deg;") return L"\u00B0";
    if (entity == L"&sect;") return L"\u00A7";
    if (entity == L"&para;") return L"\u00B6";
    if (entity == L"&laquo;") return L"\u00AB";
    if (entity == L"&raquo;") return L"\u00BB";
    if (entity == L"&uarr;") return L"\u2191";
    if (entity == L"&darr;") return L"\u2193";
    if (entity == L"&harr;") return L"\u2194";
    if (entity == L"&le;") return L"\u2264";
    if (entity == L"&ge;") return L"\u2265";
    if (entity == L"&ne;") return L"\u2260";
    if (entity == L"&asymp;") return L"\u2248";
    if (entity == L"&infin;") return L"\u221E";
    if (entity == L"&middot;") return L"\u00B7";
    if (entity == L"&bull;") return L"\u2022";
    return entity;
}

inline std::wstring MdAttrToWide(const MD_ATTRIBUTE& attr) {
    if (!attr.text || attr.size == 0) return {};
    if (!attr.substr_offsets || !attr.substr_types) {
        return Utf8ToWide(attr.text, attr.size);
    }
    std::wstring out;
    for (MD_SIZE i = 0; attr.substr_offsets[i] < attr.size; ++i) {
        MD_OFFSET s = attr.substr_offsets[i];
        MD_OFFSET e = attr.substr_offsets[i + 1];
        if (e <= s) continue;
        std::wstring part = Utf8ToWide(attr.text + s, e - s);
        if (attr.substr_types[i] == MD_TEXT_ENTITY) {
            out += DecodeHtmlEntity(part);
        } else if (attr.substr_types[i] == MD_TEXT_NULLCHAR) {
            out.push_back(L'\uFFFD');
        } else {
            out += part;
        }
    }
    return out;
}

// Convert inline LaTeX expression into clean Unicode math text
inline std::wstring PrettifyInlineLatex(const std::wstring& tex) {
    static const std::pair<const wchar_t*, const wchar_t*> kReplacements[] = {
        {L"\\pm", L"\u00B1"},
        {L"\\mp", L"\u2213"},
        {L"\\times", L"\u00D7"},
        {L"\\div", L"\u00F7"},
        {L"\\cdot", L"\u00B7"},
        {L"\\leq", L"\u2264"},
        {L"\\le", L"\u2264"},
        {L"\\geq", L"\u2265"},
        {L"\\ge", L"\u2265"},
        {L"\\neq", L"\u2260"},
        {L"\\ne", L"\u2260"},
        {L"\\approx", L"\u2248"},
        {L"\\equiv", L"\u2261"},
        {L"\\infty", L"\u221E"},
        {L"\\partial", L"\u2202"},
        {L"\\nabla", L"\u2207"},
        {L"\\sqrt", L"\u221A"},
        {L"\\sum", L"\u2211"},
        {L"\\prod", L"\u220F"},
        {L"\\int", L"\u222B"},
        {L"\\alpha", L"\u03B1"},
        {L"\\beta", L"\u03B2"},
        {L"\\gamma", L"\u03B3"},
        {L"\\delta", L"\u03B4"},
        {L"\\epsilon", L"\u03B5"},
        {L"\\theta", L"\u03B8"},
        {L"\\lambda", L"\u03BB"},
        {L"\\mu", L"\u03BC"},
        {L"\\pi", L"\u03C0"},
        {L"\\rho", L"\u03C1"},
        {L"\\sigma", L"\u03C3"},
        {L"\\tau", L"\u03C4"},
        {L"\\phi", L"\u03C6"},
        {L"\\omega", L"\u03C9"},
        {L"\\Delta", L"\u0394"},
        {L"\\Sigma", L"\u03A3"},
        {L"\\Omega", L"\u03A9"},
        {L"\\rightarrow", L"\u2192"},
        {L"\\to", L"\u2192"},
        {L"\\leftarrow", L"\u2190"},
        {L"\\Rightarrow", L"\u21D2"},
        {L"\\forall", L"\u2200"},
        {L"\\exists", L"\u2203"},
        {L"\\in", L"\u2208"},
        {L"\\notin", L"\u2209"},
        {L"\\cup", L"\u222A"},
        {L"\\cap", L"\u2229"},
        {L"\\ldots", L"\u2026"},
        {L"\\cdots", L"\u22EF"},
        {L"\\quad", L"  "},
        {L"\\qquad", L"    "},
    };

    std::wstring s = TrimWide(tex);
    // Replace \frac{a}{b} iteratively
    for (int iter = 0; iter < 8; ++iter) {
        size_t pos = s.find(L"\\frac");
        if (pos == std::wstring::npos) break;
        size_t i = pos + 5;
        while (i < s.size() && s[i] == L' ') ++i;
        auto readBrace = [&](size_t& p, std::wstring& out) -> bool {
            if (p >= s.size() || s[p] != L'{') return false;
            int depth = 1;
            size_t start = ++p;
            while (p < s.size() && depth > 0) {
                if (s[p] == L'{') ++depth;
                else if (s[p] == L'}') --depth;
                ++p;
            }
            if (depth != 0) return false;
            out = s.substr(start, p - start - 1);
            return true;
        };
        std::wstring num, den;
        if (!readBrace(i, num)) break;
        while (i < s.size() && s[i] == L' ') ++i;
        if (!readBrace(i, den)) break;
        std::wstring rep = L"(" + num + L")/(" + den + L")";
        s.replace(pos, i - pos, rep);
    }

    for (const auto& [cmd, uni] : kReplacements) {
        size_t cmdLen = wcslen(cmd);
        size_t pos = 0;
        while ((pos = s.find(cmd, pos)) != std::wstring::npos) {
            size_t after = pos + cmdLen;
            if (after < s.size() && std::iswalpha(s[after])) {
                pos = after;
                continue;
            }
            s.replace(pos, cmdLen, uni);
            pos += wcslen(uni);
        }
    }

    // Replace ^2, ^3, ^n, etc. with Unicode superscripts where available
    std::wstring out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'\\' && i + 1 < s.size() && (s[i + 1] == L',' || s[i + 1] == L';' || s[i + 1] == L' ')) {
            out.push_back(L' ');
            ++i;
            continue;
        }
        if (s[i] == L'^' && i + 1 < s.size()) {
            wchar_t nxt = s[i + 1];
            if (nxt == L'2') { out.push_back(L'\u00B2'); ++i; continue; }
            if (nxt == L'3') { out.push_back(L'\u00B3'); ++i; continue; }
            if (nxt == L'1') { out.push_back(L'\u00B9'); ++i; continue; }
            if (nxt == L'0') { out.push_back(L'\u2070'); ++i; continue; }
            if (nxt == L'i') { out.push_back(L'\u2071'); ++i; continue; }
            if (nxt == L'n') { out.push_back(L'\u207F'); ++i; continue; }
        }
        if (s[i] == L'{' || s[i] == L'}') continue;
        out.push_back(s[i]);
    }
    return out;
}

inline std::vector<InlineSpan> HighlightCodeSpans(const std::wstring& code, const std::wstring& langRaw) {
    static const std::unordered_set<std::wstring> kKeywords = {
        L"auto", L"break", L"case", L"catch", L"class", L"const", L"constexpr", L"continue",
        L"default", L"delete", L"do", L"else", L"enum", L"export", L"extends", L"false",
        L"finally", L"for", L"fn", L"from", L"func", L"function", L"if", L"impl", L"import",
        L"in", L"include", L"inline", L"interface", L"let", L"match", L"mut", L"namespace",
        L"new", L"nil", L"none", L"null", L"nullptr", L"noexcept", L"override", L"package", L"private",
        L"protected", L"pub", L"public", L"return", L"self", L"sizeof", L"decltype", L"static",
        L"struct", L"switch", L"template", L"this", L"throw", L"true", L"try", L"type",
        L"typedef", L"typename", L"using", L"var", L"virtual", L"void", L"while",
        L"async", L"await", L"def", L"elif", L"except", L"lambda", L"pass", L"raise",
        L"with", L"yield", L"not", L"and", L"or", L"is", L"as", L"global", L"nonlocal",
        L"assert", L"del", L"select", L"where", L"join", L"on", L"left", L"right", L"inner",
        L"outer", L"group", L"order", L"by", L"having", L"limit", L"offset", L"insert",
        L"into", L"values", L"update", L"set", L"create", L"table", L"alter", L"drop",
        L"distinct", L"asc", L"desc", L"union", L"between", L"like", L"exists",
        L"param", L"foreach", L"local", L"then", L"fi", L"done", L"True", L"False", L"None"
    };
    static const std::unordered_set<std::wstring> kTypes = {
        L"int", L"long", L"short", L"char", L"wchar_t", L"bool", L"boolean", L"float",
        L"double", L"string", L"wstring", L"string_view", L"std", L"uint8_t", L"uint16_t",
        L"uint32_t", L"uint64_t", L"int32_t", L"int64_t", L"size_t", L"DWORD", L"HWND",
        L"HRESULT", L"HANDLE", L"BOOL", L"HINSTANCE", L"PWSTR", L"WINAPI", L"number",
        L"str", L"bytes", L"list", L"dict", L"set", L"tuple", L"object", L"any", L"unknown",
        L"never", L"vector", L"map", L"unordered_map", L"unique_ptr", L"shared_ptr",
        L"optional", L"Promise", L"Array", L"Map", L"Set"
    };
    static const std::unordered_set<std::wstring> kBuiltins = {
        L"print", L"len", L"range", L"enumerate", L"zip", L"open", L"sum", L"min", L"max",
        L"abs", L"round", L"sorted", L"map", L"filter", L"isinstance", L"super", L"cout",
        L"cin", L"cerr", L"endl", L"console", L"Math", L"JSON", L"Object", L"Array",
        L"String", L"Number", L"Date", L"powershell", L"pwsh", L"git", L"npm", L"node",
        L"python", L"gcc", L"g++", L"windres"
    };

    std::wstring lang = ToLowerAscii(langRaw);
    bool isPy = (lang == L"python" || lang == L"py");
    bool isShell = (lang == L"bash" || lang == L"sh" || lang == L"zsh" ||
                    lang == L"powershell" || lang == L"ps1");
    bool isSql = (lang == L"sql");
    bool isCpp = (lang == L"c" || lang == L"cpp" || lang == L"c++" || lang == L"cxx" ||
                  lang == L"h" || lang == L"hpp");
    bool isJson = (lang == L"json" || lang == L"jsonc");
    bool hashComment = (isPy || isShell || lang == L"yaml" || lang == L"yml" || lang == L"toml");

    std::vector<InlineSpan> spans;
    const size_t n = code.size();
    size_t i = 0;

    while (i < n) {
        // Line comments
        if ((code[i] == L'/' && i + 1 < n && code[i + 1] == L'/') ||
            (hashComment && code[i] == L'#') ||
            (isSql && code[i] == L'-' && i + 1 < n && code[i + 1] == L'-')) {
            size_t start = i;
            while (i < n && code[i] != L'\n') ++i;
            spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxComment, {}});
            continue;
        }
        // Block comment /* ... */
        if (code[i] == L'/' && i + 1 < n && code[i + 1] == L'*') {
            size_t start = i;
            i += 2;
            while (i + 1 < n && !(code[i] == L'*' && code[i + 1] == L'/')) ++i;
            if (i + 1 < n) i += 2;
            else i = n;
            spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxComment, {}});
            continue;
        }
        // Preprocessor #include <...> / #define in C/C++
        if (!hashComment && code[i] == L'#' && (i == 0 || code[i - 1] == L'\n')) {
            size_t start = i;
            while (i < n && (std::iswalpha(code[i]) || code[i] == L'#')) ++i;
            std::wstring dir = code.substr(start, i - start);
            spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxKeyword, {}});
            if (isCpp && dir == L"#include") {
                while (i < n && (code[i] == L' ' || code[i] == L'\t')) ++i;
                if (i < n && code[i] == L'<') {
                    size_t hStart = i++;
                    while (i < n && code[i] != L'>' && code[i] != L'\n') ++i;
                    if (i < n && code[i] == L'>') ++i;
                    spans.push_back({static_cast<uint32_t>(hStart), static_cast<uint32_t>(i - hStart), StyleSyntaxString, {}});
                }
            }
            continue;
        }
        // Shell/PowerShell $variable and -Flag
        if (isShell && code[i] == L'$' && i + 1 < n && (std::iswalpha(code[i + 1]) || code[i + 1] == L'_' || code[i + 1] == L'{')) {
            size_t start = i++;
            while (i < n && (std::iswalnum(code[i]) || code[i] == L'_' || code[i] == L':' || code[i] == L'}')) ++i;
            spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxVariable, {}});
            continue;
        }
        if (isShell && code[i] == L'-' && i + 1 < n && std::iswalpha(code[i + 1]) &&
            (i == 0 || std::iswspace(code[i - 1]))) {
            size_t start = i++;
            while (i < n && (std::iswalnum(code[i]) || code[i] == L'-' || code[i] == L'_')) ++i;
            spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxVariable, {}});
            continue;
        }
        // Python prefixed string literals f"..." / r"..." / b"..."
        if (isPy && i + 1 < n &&
            (code[i] == L'f' || code[i] == L'F' || code[i] == L'r' || code[i] == L'R' ||
             code[i] == L'b' || code[i] == L'B' || code[i] == L'u' || code[i] == L'U') &&
            (code[i + 1] == L'"' || code[i + 1] == L'\'') &&
            (i == 0 || (!std::iswalnum(code[i - 1]) && code[i - 1] != L'_'))) {
            size_t start = i++;
            wchar_t quote = code[i++];
            while (i < n && code[i] != quote) {
                if (code[i] == L'\\' && i + 1 < n) i += 2;
                else if (code[i] == L'\n') break;
                else ++i;
            }
            if (i < n && code[i] == quote) ++i;
            spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxString, {}});
            continue;
        }
        // String literals (with JSON property key distinction)
        if (code[i] == L'"' || code[i] == L'\'' || code[i] == L'`') {
            wchar_t quote = code[i];
            size_t start = i++;
            while (i < n && code[i] != quote) {
                if (code[i] == L'\\' && i + 1 < n) i += 2;
                else if (code[i] == L'\n' && quote != L'`') break;
                else ++i;
            }
            if (i < n && code[i] == quote) ++i;
            uint32_t st = StyleSyntaxString;
            if (isJson && quote == L'"') {
                size_t k = i;
                while (k < n && (code[k] == L' ' || code[k] == L'\t')) ++k;
                if (k < n && code[k] == L':') st = StyleSyntaxVariable;
            }
            spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), st, {}});
            continue;
        }
        // Numbers
        if (std::iswdigit(code[i]) && (i == 0 || (!std::iswalnum(code[i - 1]) && code[i - 1] != L'_'))) {
            size_t start = i;
            while (i < n && (std::iswalnum(code[i]) || code[i] == L'.' || code[i] == L'_')) ++i;
            spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxNumber, {}});
            continue;
        }
        // Identifiers / keywords / types / functions / members
        if (std::iswalpha(code[i]) || code[i] == L'_') {
            size_t start = i;
            while (i < n && (std::iswalnum(code[i]) || code[i] == L'_')) ++i;
            std::wstring word = code.substr(start, i - start);
            std::wstring keyCheck = isSql ? ToLowerAscii(word) : word;

            size_t after = i;
            while (after < n && (code[after] == L' ' || code[after] == L'\t')) ++after;
            bool followedByParen = (after < n && code[after] == L'(');
            bool precededByMemberOp = (start >= 1 && code[start - 1] == L'.') ||
                                      (start >= 2 && ((code[start - 2] == L':' && code[start - 1] == L':') ||
                                                      (code[start - 2] == L'-' && code[start - 1] == L'>')));
            bool isPascalType = (!word.empty() && word[0] >= L'A' && word[0] <= L'Z' &&
                                 std::any_of(word.begin(), word.end(), [](wchar_t c) { return c >= L'a' && c <= L'z'; }));

            if (kKeywords.count(keyCheck)) {
                spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxKeyword, {}});
            } else if (kTypes.count(word) || (isPascalType && !followedByParen && !isSql)) {
                spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxType, {}});
            } else if (followedByParen || kBuiltins.count(word)) {
                spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxFunction, {}});
            } else if (precededByMemberOp) {
                spans.push_back({static_cast<uint32_t>(start), static_cast<uint32_t>(i - start), StyleSyntaxVariable, {}});
            }
            continue;
        }
        ++i;
    }
    return spans;
}

inline std::wstring MakeHeadingSlug(const std::wstring& rawText, std::unordered_map<std::wstring, int>& used) {
    std::wstring base;
    bool prevDash = false;
    for (wchar_t c : rawText) {
        wchar_t lc = static_cast<wchar_t>(std::towlower(c));
        if (std::iswalnum(lc) || lc == L'_') {
            base.push_back(lc);
            prevDash = false;
        } else if (std::iswspace(lc) || lc == L'-') {
            if (!base.empty() && !prevDash) {
                base.push_back(L'-');
                prevDash = true;
            }
        }
    }
    while (!base.empty() && base.back() == L'-') base.pop_back();
    if (base.empty()) base = L"section";

    int cnt = used[base]++;
    return cnt == 0 ? base : (base + L"-" + std::to_wstring(cnt));
}

namespace detail {

struct ListCtx {
    bool ordered = false;
    int nextIndex = 1;
    bool inItem = false;
    bool isTask = false;
    bool taskChecked = false;
    bool emittedFirstPara = false;
};

struct ActiveSpan {
    uint32_t styleFlag = 0;
    uint32_t startOffset = 0;
    std::wstring href;
};

struct ParseCtx {
    MarkdownDoc doc;
    std::unordered_map<std::wstring, int> usedSlugs;

    int quoteDepth = 0;
    AlertKind activeAlert = AlertKind::None;
    std::vector<ListCtx> listStack;

    bool inFootnoteSection = false;
    unsigned int activeFootnoteId = 0;
    bool footnoteFirstPara = false;

    bool hasBlock = false;
    Block curBlock;

    bool inTable = false;
    Block curTable;
    TableRow curRow;
    TableCell curCell;
    bool inCell = false;

    std::vector<ActiveSpan> spanStack;
    uint32_t currentStyleMask = StyleNone;
    std::wstring currentHref;

    bool inImage = false;
    std::wstring pendingImgSrc;
    std::wstring pendingImgAlt;
    std::vector<Block> deferredImages;

    bool inMathInline = false;
    bool inMathDisplay = false;
    std::wstring mathBuffer;

    const char* srcBase = nullptr;
    const char* srcEnd = nullptr;
    std::vector<size_t> lineOffsets;
    size_t lastBytePos = 0;

    int ByteToLine(size_t byteOff) const {
        if (lineOffsets.empty()) return 0;
        auto it = std::upper_bound(lineOffsets.begin(), lineOffsets.end(), byteOff);
        size_t idx = static_cast<size_t>(std::distance(lineOffsets.begin(), it));
        return idx > 0 ? static_cast<int>(idx - 1) : 0;
    }

    void RecordPtr(const char* ptr, size_t len) {
        if (!ptr || !srcBase || ptr < srcBase || ptr >= srcEnd) return;
        size_t offStart = static_cast<size_t>(ptr - srcBase);
        size_t maxAvail = static_cast<size_t>(srcEnd - ptr);
        size_t offEnd = offStart + std::min(len, maxAvail);
        lastBytePos = std::max(lastBytePos, offStart);

        Block* target = nullptr;
        if (inTable) target = &curTable;
        else if (hasBlock) target = &curBlock;
        if (!target) return;

        if (offStart < target->srcByteStart) target->srcByteStart = offStart;
        if (offEnd > target->srcByteEnd) target->srcByteEnd = offEnd;
    }

    std::wstring* ActiveText() {
        if (inCell) return &curCell.text;
        if (hasBlock) return &curBlock.text;
        return nullptr;
    }

    std::vector<InlineSpan>* ActiveSpans() {
        if (inCell) return &curCell.spans;
        if (hasBlock) return &curBlock.spans;
        return nullptr;
    }

    void EnsureListItemBlock() {
        if (hasBlock || inTable || inCell || listStack.empty() || !listStack.back().inItem) return;
        auto& lctx = listStack.back();
        curBlock = Block{};
        hasBlock = true;
        if (!lctx.emittedFirstPara) {
            curBlock.kind = BlockKind::ListItem;
            curBlock.level = static_cast<int>(listStack.size()) - 1;
            curBlock.ordered = lctx.ordered;
            curBlock.orderIndex = lctx.nextIndex++;
            curBlock.isTask = lctx.isTask;
            curBlock.taskChecked = lctx.taskChecked;
            lctx.emittedFirstPara = true;
        } else {
            curBlock.kind = BlockKind::Paragraph;
            curBlock.level = static_cast<int>(listStack.size());
        }
    }

    void AppendStyledText(const std::wstring& txt, uint32_t extraStyle = StyleNone, const std::wstring& extraHref = {}) {
        EnsureListItemBlock();
        std::wstring* target = ActiveText();
        std::vector<InlineSpan>* spans = ActiveSpans();
        if (!target || !spans || txt.empty()) return;

        uint32_t start = static_cast<uint32_t>(target->size());
        *target += txt;
        uint32_t len = static_cast<uint32_t>(txt.size());
        uint32_t style = currentStyleMask | extraStyle;
        std::wstring href = !extraHref.empty() ? extraHref : currentHref;
        if (style != StyleNone) {
            spans->push_back({start, len, style, std::move(href)});
        }
    }

    void FlushCurrentBlock() {
        if (!hasBlock) return;
        if (curBlock.kind == BlockKind::CodeBlock) {
            while (!curBlock.text.empty() && curBlock.text.back() == L'\n') {
                curBlock.text.pop_back();
            }
            if (ToLowerAscii(curBlock.codeLang) == L"mermaid") {
                curBlock.kind = BlockKind::MermaidBlock;
                curBlock.spans.clear();
            } else {
                curBlock.spans = HighlightCodeSpans(curBlock.text, curBlock.codeLang);
            }
        } else if (curBlock.kind == BlockKind::Heading) {
            curBlock.slug = MakeHeadingSlug(curBlock.text, usedSlugs);
        } else if (curBlock.kind == BlockKind::Blockquote && quoteDepth > 0) {
            std::wstring trimmed = TrimWide(curBlock.text);
            auto checkTag = [&](const wchar_t* tag, AlertKind ak) -> bool {
                size_t tlen = wcslen(tag);
                if (trimmed.size() >= tlen && _wcsnicmp(trimmed.c_str(), tag, tlen) == 0) {
                    activeAlert = ak;
                    curBlock.kind = BlockKind::Alert;
                    curBlock.alertKind = ak;
                    size_t cut = curBlock.text.find(tag);
                    if (cut != std::wstring::npos) {
                        size_t after = cut + tlen;
                        while (after < curBlock.text.size() && (curBlock.text[after] == L' ' || curBlock.text[after] == L'\n')) {
                            ++after;
                        }
                        curBlock.text.erase(0, after);
                        curBlock.spans.clear();
                    }
                    return true;
                }
                return false;
            };
            if (!checkTag(L"[!NOTE]", AlertKind::Note) &&
                !checkTag(L"[!TIP]", AlertKind::Tip) &&
                !checkTag(L"[!IMPORTANT]", AlertKind::Important) &&
                !checkTag(L"[!WARNING]", AlertKind::Warning)) {
                checkTag(L"[!CAUTION]", AlertKind::Caution);
            }
        }

        if (curBlock.srcByteStart != SIZE_MAX) {
            curBlock.sourceLineStart = ByteToLine(curBlock.srcByteStart);
            size_t endByte = (curBlock.srcByteEnd > curBlock.srcByteStart) ? (curBlock.srcByteEnd - 1) : curBlock.srcByteStart;
            curBlock.sourceLineEnd = std::max(curBlock.sourceLineStart, ByteToLine(endByte));
        }

        int fallbackStart = curBlock.sourceLineStart;
        int fallbackEnd = curBlock.sourceLineEnd;

        if (!(curBlock.kind == BlockKind::Paragraph && TrimWide(curBlock.text).empty())) {
            doc.blocks.push_back(std::move(curBlock));
        }
        curBlock = Block{};
        hasBlock = false;

        for (auto& imgBlk : deferredImages) {
            if (imgBlk.srcByteStart != SIZE_MAX) {
                imgBlk.sourceLineStart = ByteToLine(imgBlk.srcByteStart);
                size_t endByte = (imgBlk.srcByteEnd > imgBlk.srcByteStart) ? (imgBlk.srcByteEnd - 1) : imgBlk.srcByteStart;
                imgBlk.sourceLineEnd = std::max(imgBlk.sourceLineStart, ByteToLine(endByte));
            } else if (fallbackStart >= 0) {
                imgBlk.sourceLineStart = fallbackStart;
                imgBlk.sourceLineEnd = std::max(fallbackStart, fallbackEnd);
            }
            doc.blocks.push_back(std::move(imgBlk));
        }
        deferredImages.clear();
    }
};

inline int OnEnterBlock(MD_BLOCKTYPE type, void* detailPtr, void* userdata) {
    auto* ctx = static_cast<ParseCtx*>(userdata);
    switch (type) {
        case MD_BLOCK_DOC:
            break;

        case MD_BLOCK_QUOTE:
            ++ctx->quoteDepth;
            break;

        case MD_BLOCK_ADMONITION: {
            auto* d = static_cast<MD_BLOCK_ADMONITION_DETAIL*>(detailPtr);
            std::wstring t = d ? ToLowerAscii(MdAttrToWide(d->type)) : L"note";
            if (t == L"tip") ctx->activeAlert = AlertKind::Tip;
            else if (t == L"important") ctx->activeAlert = AlertKind::Important;
            else if (t == L"warning") ctx->activeAlert = AlertKind::Warning;
            else if (t == L"caution") ctx->activeAlert = AlertKind::Caution;
            else ctx->activeAlert = AlertKind::Note;
            break;
        }

        case MD_BLOCK_UL:
            ctx->FlushCurrentBlock();
            ctx->listStack.push_back({false, 1, false, false, false, false});
            break;

        case MD_BLOCK_OL: {
            auto* d = static_cast<MD_BLOCK_OL_DETAIL*>(detailPtr);
            ctx->FlushCurrentBlock();
            ctx->listStack.push_back({true, d ? static_cast<int>(d->start) : 1, false, false, false, false});
            break;
        }

        case MD_BLOCK_LI: {
            auto* d = static_cast<MD_BLOCK_LI_DETAIL*>(detailPtr);
            ctx->FlushCurrentBlock();
            if (!ctx->listStack.empty()) {
                auto& lctx = ctx->listStack.back();
                lctx.inItem = true;
                lctx.isTask = d && d->is_task != 0;
                lctx.taskChecked = d && (d->task_mark == 'x' || d->task_mark == 'X');
                lctx.emittedFirstPara = false;
            }
            break;
        }

        case MD_BLOCK_H: {
            auto* d = static_cast<MD_BLOCK_H_DETAIL*>(detailPtr);
            ctx->FlushCurrentBlock();
            ctx->curBlock = Block{};
            ctx->curBlock.kind = BlockKind::Heading;
            ctx->curBlock.level = d ? static_cast<int>(d->level) : 1;
            ctx->hasBlock = true;
            break;
        }

        case MD_BLOCK_CODE: {
            auto* d = static_cast<MD_BLOCK_CODE_DETAIL*>(detailPtr);
            ctx->FlushCurrentBlock();
            ctx->curBlock = Block{};
            ctx->curBlock.kind = BlockKind::CodeBlock;
            ctx->curBlock.level = static_cast<int>(ctx->listStack.size());
            if (d) {
                ctx->RecordPtr(d->lang.text, d->lang.size);
                std::wstring lang = TrimWide(MdAttrToWide(d->lang));
                size_t sp = lang.find_first_of(L" \t");
                if (sp != std::wstring::npos) lang = lang.substr(0, sp);
                ctx->curBlock.codeLang = lang;
            }
            ctx->hasBlock = true;
            break;
        }

        case MD_BLOCK_P:
            ctx->FlushCurrentBlock();
            ctx->curBlock = Block{};
            ctx->hasBlock = true;
            if (ctx->activeAlert != AlertKind::None) {
                ctx->curBlock.kind = BlockKind::Alert;
                ctx->curBlock.alertKind = ctx->activeAlert;
            } else if (ctx->quoteDepth > 0) {
                ctx->curBlock.kind = BlockKind::Blockquote;
                ctx->curBlock.level = ctx->quoteDepth;
            } else if (!ctx->listStack.empty() && ctx->listStack.back().inItem) {
                auto& lctx = ctx->listStack.back();
                ctx->curBlock.kind = BlockKind::ListItem;
                ctx->curBlock.level = static_cast<int>(ctx->listStack.size()) - 1;
                if (!lctx.emittedFirstPara) {
                    ctx->curBlock.ordered = lctx.ordered;
                    ctx->curBlock.orderIndex = lctx.nextIndex++;
                    ctx->curBlock.isTask = lctx.isTask;
                    ctx->curBlock.taskChecked = lctx.taskChecked;
                    lctx.emittedFirstPara = true;
                } else {
                    ctx->curBlock.kind = BlockKind::Paragraph;
                    ctx->curBlock.level = static_cast<int>(ctx->listStack.size());
                }
            } else {
                ctx->curBlock.kind = BlockKind::Paragraph;
            }
            if (ctx->inFootnoteSection && ctx->activeFootnoteId > 0 && ctx->footnoteFirstPara) {
                ctx->curBlock.slug = L"fn-" + std::to_wstring(ctx->activeFootnoteId);
                ctx->AppendStyledText(L"[" + std::to_wstring(ctx->activeFootnoteId) + L"] ", StyleBold);
                ctx->footnoteFirstPara = false;
            }
            break;

        case MD_BLOCK_HR:
            ctx->FlushCurrentBlock();
            {
                Block hr;
                hr.kind = BlockKind::Hr;
                int ln = ctx->ByteToLine(ctx->lastBytePos);
                hr.sourceLineStart = ln;
                hr.sourceLineEnd = ln;
                ctx->doc.blocks.push_back(std::move(hr));
            }
            break;

        case MD_BLOCK_HTML:
            ctx->FlushCurrentBlock();
            ctx->curBlock = Block{};
            ctx->curBlock.kind = BlockKind::Paragraph;
            ctx->hasBlock = true;
            break;

        case MD_BLOCK_TABLE:
            ctx->FlushCurrentBlock();
            ctx->inTable = true;
            ctx->curTable = Block{};
            ctx->curTable.kind = BlockKind::Table;
            break;

        case MD_BLOCK_THEAD:
        case MD_BLOCK_TBODY:
            break;

        case MD_BLOCK_TR:
            ctx->curRow = TableRow{};
            break;

        case MD_BLOCK_TH:
        case MD_BLOCK_TD: {
            auto* d = static_cast<MD_BLOCK_TD_DETAIL*>(detailPtr);
            ctx->inCell = true;
            ctx->curCell = TableCell{};
            ctx->curCell.isHeader = (type == MD_BLOCK_TH);
            if (d) {
                if (d->align == MD_ALIGN_CENTER) ctx->curCell.align = CellAlign::Center;
                else if (d->align == MD_ALIGN_RIGHT) ctx->curCell.align = CellAlign::Right;
                else ctx->curCell.align = CellAlign::Left;
            }
            if (type == MD_BLOCK_TH) ctx->curRow.isHeader = true;
            break;
        }

        case MD_BLOCK_FOOTNOTE_DEF_SECTION: {
            ctx->FlushCurrentBlock();
            Block hr;
            hr.kind = BlockKind::Hr;
            ctx->doc.blocks.push_back(std::move(hr));
            ctx->inFootnoteSection = true;
            break;
        }

        case MD_BLOCK_FOOTNOTE_DEF: {
            auto* d = static_cast<MD_BLOCK_FOOTNOTE_DEF_DETAIL*>(detailPtr);
            ctx->FlushCurrentBlock();
            ctx->curBlock = Block{};
            ctx->curBlock.kind = BlockKind::Paragraph;
            ctx->hasBlock = true;
            ctx->activeFootnoteId = d ? d->id : 0;
            ctx->footnoteFirstPara = true;
            if (ctx->activeFootnoteId > 0) {
                ctx->curBlock.slug = L"fn-" + std::to_wstring(ctx->activeFootnoteId);
                ctx->AppendStyledText(L"[" + std::to_wstring(ctx->activeFootnoteId) + L"] ", StyleBold);
                ctx->footnoteFirstPara = false;
            }
            break;
        }

        case MD_BLOCK_BLANK:
            break;
    }
    return 0;
}

inline int OnLeaveBlock(MD_BLOCKTYPE type, void*, void* userdata) {
    auto* ctx = static_cast<ParseCtx*>(userdata);
    switch (type) {
        case MD_BLOCK_QUOTE:
            ctx->FlushCurrentBlock();
            if (ctx->quoteDepth > 0) --ctx->quoteDepth;
            if (ctx->quoteDepth == 0) ctx->activeAlert = AlertKind::None;
            break;

        case MD_BLOCK_ADMONITION:
            ctx->FlushCurrentBlock();
            ctx->activeAlert = AlertKind::None;
            break;

        case MD_BLOCK_UL:
        case MD_BLOCK_OL:
            ctx->FlushCurrentBlock();
            if (!ctx->listStack.empty()) ctx->listStack.pop_back();
            break;

        case MD_BLOCK_LI:
            ctx->FlushCurrentBlock();
            if (!ctx->listStack.empty()) {
                ctx->listStack.back().inItem = false;
                ctx->listStack.back().isTask = false;
                ctx->listStack.back().taskChecked = false;
            }
            break;

        case MD_BLOCK_H:
        case MD_BLOCK_CODE:
        case MD_BLOCK_P:
        case MD_BLOCK_HTML:
            ctx->FlushCurrentBlock();
            break;

        case MD_BLOCK_TH:
        case MD_BLOCK_TD:
            ctx->inCell = false;
            ctx->curRow.cells.push_back(std::move(ctx->curCell));
            ctx->curCell = TableCell{};
            break;

        case MD_BLOCK_TR:
            ctx->curTable.rows.push_back(std::move(ctx->curRow));
            ctx->curRow = TableRow{};
            break;

        case MD_BLOCK_TABLE:
            ctx->inTable = false;
            if (ctx->curTable.srcByteStart != SIZE_MAX) {
                ctx->curTable.sourceLineStart = ctx->ByteToLine(ctx->curTable.srcByteStart);
                size_t endByte = (ctx->curTable.srcByteEnd > ctx->curTable.srcByteStart)
                    ? (ctx->curTable.srcByteEnd - 1) : ctx->curTable.srcByteStart;
                ctx->curTable.sourceLineEnd = std::max(ctx->curTable.sourceLineStart, ctx->ByteToLine(endByte));
            }
            if (!ctx->curTable.rows.empty()) {
                ctx->doc.blocks.push_back(std::move(ctx->curTable));
            }
            ctx->curTable = Block{};
            break;

        case MD_BLOCK_FOOTNOTE_DEF:
            ctx->FlushCurrentBlock();
            ctx->activeFootnoteId = 0;
            break;

        case MD_BLOCK_FOOTNOTE_DEF_SECTION:
            ctx->FlushCurrentBlock();
            ctx->inFootnoteSection = false;
            break;

        default:
            break;
    }
    return 0;
}

inline void RecomputeSpanState(ParseCtx* ctx) {
    ctx->currentStyleMask = StyleNone;
    ctx->currentHref.clear();
    for (const auto& s : ctx->spanStack) {
        ctx->currentStyleMask |= s.styleFlag;
        if (!s.href.empty()) ctx->currentHref = s.href;
    }
}

inline int OnEnterSpan(MD_SPANTYPE type, void* detailPtr, void* userdata) {
    auto* ctx = static_cast<ParseCtx*>(userdata);
    switch (type) {
        case MD_SPAN_STRONG:
            ctx->spanStack.push_back({StyleBold, 0, {}});
            RecomputeSpanState(ctx);
            break;
        case MD_SPAN_EM:
            ctx->spanStack.push_back({StyleItalic, 0, {}});
            RecomputeSpanState(ctx);
            break;
        case MD_SPAN_DEL:
            ctx->spanStack.push_back({StyleStrike, 0, {}});
            RecomputeSpanState(ctx);
            break;
        case MD_SPAN_CODE:
            ctx->spanStack.push_back({StyleCode, 0, {}});
            RecomputeSpanState(ctx);
            break;
        case MD_SPAN_A: {
            auto* d = static_cast<MD_SPAN_A_DETAIL*>(detailPtr);
            if (d) ctx->RecordPtr(d->href.text, d->href.size);
            std::wstring href = d ? MdAttrToWide(d->href) : L"";
            ctx->spanStack.push_back({StyleLink, 0, href});
            RecomputeSpanState(ctx);
            break;
        }
        case MD_SPAN_IMG: {
            auto* d = static_cast<MD_SPAN_IMG_DETAIL*>(detailPtr);
            ctx->EnsureListItemBlock();
            if (d) ctx->RecordPtr(d->src.text, d->src.size);
            ctx->inImage = true;
            ctx->pendingImgSrc = d ? MdAttrToWide(d->src) : L"";
            ctx->pendingImgAlt.clear();
            break;
        }
        case MD_SPAN_LATEXMATH:
            ctx->inMathInline = true;
            ctx->mathBuffer.clear();
            break;
        case MD_SPAN_LATEXMATH_DISPLAY:
            ctx->inMathDisplay = true;
            ctx->mathBuffer.clear();
            break;
        case MD_SPAN_FOOTNOTE_REF: {
            auto* d = static_cast<MD_SPAN_FOOTNOTE_REF_DETAIL*>(detailPtr);
            ctx->EnsureListItemBlock();
            if (d) {
                std::wstring label = L"[" + std::to_wstring(d->id) + L"]";
                ctx->AppendStyledText(label, StyleLink, L"#fn-" + std::to_wstring(d->id));
            }
            break;
        }
        default:
            break;
    }
    return 0;
}

inline int OnLeaveSpan(MD_SPANTYPE type, void*, void* userdata) {
    auto* ctx = static_cast<ParseCtx*>(userdata);
    switch (type) {
        case MD_SPAN_STRONG:
        case MD_SPAN_EM:
        case MD_SPAN_DEL:
        case MD_SPAN_CODE:
        case MD_SPAN_A:
            if (!ctx->spanStack.empty()) ctx->spanStack.pop_back();
            RecomputeSpanState(ctx);
            break;

        case MD_SPAN_IMG: {
            ctx->inImage = false;
            Block imgBlk;
            imgBlk.kind = BlockKind::Image;
            imgBlk.imageSrc = std::move(ctx->pendingImgSrc);
            imgBlk.imageAlt = std::move(ctx->pendingImgAlt);
            imgBlk.linkHref = ctx->currentHref;
            if (ctx->hasBlock && !ctx->inCell) {
                ctx->deferredImages.push_back(std::move(imgBlk));
            } else if (ctx->inCell) {
                std::wstring label = L"[Ảnh: " + (imgBlk.imageAlt.empty() ? imgBlk.imageSrc : imgBlk.imageAlt) + L"]";
                ctx->AppendStyledText(label, StyleLink, !imgBlk.linkHref.empty() ? imgBlk.linkHref : imgBlk.imageSrc);
            }
            break;
        }

        case MD_SPAN_LATEXMATH:
            ctx->inMathInline = false;
            ctx->AppendStyledText(PrettifyInlineLatex(ctx->mathBuffer), StyleMath);
            ctx->mathBuffer.clear();
            break;

        case MD_SPAN_LATEXMATH_DISPLAY: {
            ctx->inMathDisplay = false;
            std::wstring expr = TrimWide(ctx->mathBuffer);
            ctx->mathBuffer.clear();
            if (!ctx->inCell && ctx->hasBlock && TrimWide(ctx->curBlock.text).empty()) {
                ctx->curBlock.kind = BlockKind::MathBlock;
                ctx->curBlock.text = std::move(expr);
                ctx->curBlock.spans.clear();
            } else {
                ctx->AppendStyledText(PrettifyInlineLatex(expr), StyleMath);
            }
            break;
        }

        default:
            break;
    }
    return 0;
}

inline int OnText(MD_TEXTTYPE type, const MD_CHAR* text, MD_SIZE size, void* userdata) {
    auto* ctx = static_cast<ParseCtx*>(userdata);
    ctx->EnsureListItemBlock();
    ctx->RecordPtr(text, size);
    if (type == MD_TEXT_NULLCHAR) {
        if (ctx->inImage) ctx->pendingImgAlt.push_back(L'\uFFFD');
        else ctx->AppendStyledText(L"\uFFFD");
        return 0;
    }

    if (type == MD_TEXT_BR) {
        if (!ctx->inImage) ctx->AppendStyledText(L"\n");
        return 0;
    }
    if (type == MD_TEXT_SOFTBR) {
        if (ctx->inImage) ctx->pendingImgAlt.push_back(L' ');
        else if (ctx->hasBlock && ctx->curBlock.kind == BlockKind::CodeBlock) ctx->AppendStyledText(L"\n");
        else ctx->AppendStyledText(L" ");
        return 0;
    }

    std::wstring w = Utf8ToWide(text, size);
    if (type == MD_TEXT_ENTITY) {
        w = DecodeHtmlEntity(w);
    } else if (type == MD_TEXT_HTML) {
        // Handle common inline HTML tags cleanly
        std::wstring lower = ToLowerAscii(TrimWide(w));
        if (lower == L"<br>" || lower == L"<br/>" || lower == L"<br />") {
            ctx->AppendStyledText(L"\n");
            return 0;
        }
        if (lower == L"<hr>" || lower == L"<hr/>" || lower == L"<hr />") {
            ctx->FlushCurrentBlock();
            Block hr;
            hr.kind = BlockKind::Hr;
            ctx->doc.blocks.push_back(std::move(hr));
            return 0;
        }
        if (lower.rfind(L"<", 0) == 0 && lower.back() == L'>') {
            return 0; // Strip raw HTML tags cleanly
        }
    }

    if (ctx->inImage) {
        ctx->pendingImgAlt += w;
        return 0;
    }
    if (ctx->inMathInline || ctx->inMathDisplay) {
        ctx->mathBuffer += w;
        return 0;
    }

    ctx->AppendStyledText(w);
    return 0;
}

} // namespace detail

inline MarkdownDoc ParseMarkdownUtf8(const std::string& utf8) {
    detail::ParseCtx ctx;

    // Count words, lines, and byte offsets per line
    bool inWord = false;
    ctx.doc.lineCount = utf8.empty() ? 0 : 1;
    ctx.lineOffsets.clear();
    ctx.lineOffsets.push_back(0);
    for (size_t idx = 0; idx < utf8.size(); ++idx) {
        unsigned char c = static_cast<unsigned char>(utf8[idx]);
        if (c == '\n') {
            ++ctx.doc.lineCount;
            ctx.lineOffsets.push_back(idx + 1);
        }
        if (c <= ' ') {
            inWord = false;
        } else if (!inWord) {
            inWord = true;
            ++ctx.doc.wordCount;
        }
    }
    ctx.srcBase = utf8.data();
    ctx.srcEnd = utf8.data() + utf8.size();

    MD_PARSER parser{};
    parser.abi_version = 0;
    parser.flags = MD_DIALECT_GITHUB | MD_FLAG_LATEXMATHSPANS | MD_FLAG_COLLAPSEWHITESPACE;
    parser.enter_block = detail::OnEnterBlock;
    parser.leave_block = detail::OnLeaveBlock;
    parser.enter_span = detail::OnEnterSpan;
    parser.leave_span = detail::OnLeaveSpan;
    parser.text = detail::OnText;

    md_parse(utf8.data(), static_cast<MD_SIZE>(utf8.size()), &parser, &ctx);
    ctx.FlushCurrentBlock();

    int prevStart = 0;
    int prevEnd = 0;
    for (auto& blk : ctx.doc.blocks) {
        if (blk.sourceLineStart < 0) {
            blk.sourceLineStart = prevEnd;
        } else {
            blk.sourceLineStart = std::max(prevStart, blk.sourceLineStart);
        }
        if (blk.sourceLineEnd < blk.sourceLineStart) {
            blk.sourceLineEnd = blk.sourceLineStart;
        }
        prevStart = blk.sourceLineStart;
        prevEnd = blk.sourceLineEnd;
    }

    return std::move(ctx.doc);
}

} // namespace xm

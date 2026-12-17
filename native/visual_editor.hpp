#pragma once

#include <windows.h>
#include <richedit.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#ifndef EM_EXLIMITTEXT
#define EM_EXLIMITTEXT (WM_USER + 53)
#endif

#ifndef EM_CHARFROMPOS
#define EM_CHARFROMPOS 0x00D7
#endif

#ifndef SFF_PLAINRTF
#define SFF_PLAINRTF 0x4000
#endif

namespace xm {

struct VisualPalette {
    COLORREF bg = RGB(255, 255, 255);
    COLORREF bgElevated = RGB(246, 248, 250);
    COLORREF bgCode = RGB(240, 243, 246);
    COLORREF text = RGB(31, 35, 40);
    COLORREF textMuted = RGB(101, 109, 118);
    COLORREF border = RGB(208, 215, 222);
    COLORREF accent = RGB(9, 105, 218);
    COLORREF link = RGB(9, 105, 218);
    COLORREF alertNote = RGB(9, 105, 218);
    COLORREF alertTip = RGB(26, 127, 55);
    COLORREF alertImportant = RGB(130, 80, 223);
    COLORREF alertWarning = RGB(154, 103, 0);
    COLORREF alertCaution = RGB(207, 34, 46);
};

using VisualLinkMap = std::unordered_map<std::wstring, std::wstring>;

namespace vdetail {

inline std::wstring Utf8ToWideLocal(const std::string& utf8) {
    if (utf8.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

inline std::string WideToUtf8Local(const std::wstring& w) {
    if (w.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

inline std::wstring TrimW(const std::wstring& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == L' ' || s[a] == L'\t' || s[a] == L'\r')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == L' ' || s[b - 1] == L'\t' || s[b - 1] == L'\r')) --b;
    return s.substr(a, b - a);
}

inline void AppendRtfColor(std::string& out, COLORREF c) {
    char buf[48];
    std::snprintf(buf, sizeof(buf), "\\red%u\\green%u\\blue%u;",
                  static_cast<unsigned>(GetRValue(c)),
                  static_cast<unsigned>(GetGValue(c)),
                  static_cast<unsigned>(GetBValue(c)));
    out += buf;
}

inline void AppendRtfEscapedWide(std::string& out, const std::wstring& w) {
    for (wchar_t wc : w) {
        if (wc == L'\\') {
            out += "\\\\";
        } else if (wc == L'{') {
            out += "\\{";
        } else if (wc == L'}') {
            out += "\\}";
        } else if (wc == L'\t') {
            out += "\\tab ";
        } else if (wc >= 0x20 && wc <= 0x7E) {
            out.push_back(static_cast<char>(wc));
        } else {
            int16_t signedCode = static_cast<int16_t>(static_cast<uint16_t>(wc));
            char buf[24];
            std::snprintf(buf, sizeof(buf), "\\u%d?", static_cast<int>(signedCode));
            out += buf;
        }
    }
}

inline int BaseHalfPt(float zoom) {
    return std::max(14, static_cast<int>(std::lround(23.0f * zoom)));
}

inline int HeadingHalfPt(int level, float zoom) {
    int base = BaseHalfPt(zoom);
    switch (level) {
        case 1: return static_cast<int>(std::lround(base * 1.90f));
        case 2: return static_cast<int>(std::lround(base * 1.50f));
        case 3: return static_cast<int>(std::lround(base * 1.25f));
        case 4: return static_cast<int>(std::lround(base * 1.10f));
        case 5: return base;
        default: return std::max(14, static_cast<int>(std::lround(base * 0.92f)));
    }
}

inline int CodeHalfPt(float zoom) {
    return std::max(14, static_cast<int>(std::lround(20.0f * zoom)));
}

inline void EmitInlineRtf(
    std::string& out,
    const std::wstring& s,
    int baseFontIdx,
    int baseHp,
    int baseColorIdx,
    bool baseBold,
    bool baseItalic,
    VisualLinkMap& outLinks) {

    const size_t n = s.size();
    size_t i = 0;

    auto appendPlain = [&](const std::wstring& chunk) {
        if (!chunk.empty()) AppendRtfEscapedWide(out, chunk);
    };

    while (i < n) {
        // Escaped punctuation
        if (s[i] == L'\\' && i + 1 < n && std::iswpunct(s[i + 1])) {
            appendPlain(s.substr(i + 1, 1));
            i += 2;
            continue;
        }

        // Inline image ![alt](url) -> preserve raw syntax in link color so lossless
        if (s[i] == L'!' && i + 1 < n && s[i + 1] == L'[') {
            size_t closeBr = s.find(L']', i + 2);
            if (closeBr != std::wstring::npos && closeBr + 1 < n && s[closeBr + 1] == L'(') {
                size_t closePar = s.find(L')', closeBr + 2);
                if (closePar != std::wstring::npos) {
                    out += "{\\f1\\cf3 ";
                    AppendRtfEscapedWide(out, s.substr(i, closePar - i + 1));
                    out += "}";
                    i = closePar + 1;
                    continue;
                }
            }
        }

        // Inline link [label](url)
        if (s[i] == L'[') {
            size_t closeBr = s.find(L']', i + 1);
            if (closeBr != std::wstring::npos && closeBr + 1 < n && s[closeBr + 1] == L'(') {
                size_t closePar = s.find(L')', closeBr + 2);
                if (closePar != std::wstring::npos) {
                    std::wstring label = s.substr(i + 1, closeBr - (i + 1));
                    std::wstring url = s.substr(closeBr + 2, closePar - (closeBr + 2));
                    if (!label.empty()) {
                        outLinks[label] = url;
                        out += "{\\ul\\cf3 ";
                        AppendRtfEscapedWide(out, label);
                        out += "}";
                        i = closePar + 1;
                        continue;
                    }
                }
            }
        }

        // Inline code `...`
        if (s[i] == L'`') {
            size_t tickLen = 1;
            while (i + tickLen < n && s[i + tickLen] == L'`') ++tickLen;
            std::wstring delim(tickLen, L'`');
            size_t end = s.find(delim, i + tickLen);
            if (end != std::wstring::npos) {
                std::wstring code = s.substr(i + tickLen, end - (i + tickLen));
                out += "{\\f1\\fs";
                out += std::to_string(std::max(14, baseHp - 2));
                out += "\\highlight6\\cf1 ";
                AppendRtfEscapedWide(out, code);
                out += "}";
                i = end + tickLen;
                continue;
            }
        }

        // Strikethrough ~~...~~
        if (i + 1 < n && s[i] == L'~' && s[i + 1] == L'~') {
            size_t end = s.find(L"~~", i + 2);
            if (end != std::wstring::npos && end > i + 2) {
                out += "{\\strike ";
                EmitInlineRtf(out, s.substr(i + 2, end - (i + 2)), baseFontIdx, baseHp, baseColorIdx, baseBold, baseItalic, outLinks);
                out += "}";
                i = end + 2;
                continue;
            }
        }

        // Bold + Italic ***...*** or ___...___
        if (i + 2 < n && ((s[i] == L'*' && s[i + 1] == L'*' && s[i + 2] == L'*') ||
                          (s[i] == L'_' && s[i + 1] == L'_' && s[i + 2] == L'_'))) {
            std::wstring delim = s.substr(i, 3);
            size_t end = s.find(delim, i + 3);
            if (end != std::wstring::npos && end > i + 3) {
                out += "{\\b\\i ";
                EmitInlineRtf(out, s.substr(i + 3, end - (i + 3)), baseFontIdx, baseHp, baseColorIdx, true, true, outLinks);
                out += "}";
                i = end + 3;
                continue;
            }
        }

        // Bold **...** or __...__
        if (i + 1 < n && ((s[i] == L'*' && s[i + 1] == L'*') || (s[i] == L'_' && s[i + 1] == L'_'))) {
            std::wstring delim = s.substr(i, 2);
            size_t end = s.find(delim, i + 2);
            if (end != std::wstring::npos && end > i + 2) {
                out += "{\\b ";
                EmitInlineRtf(out, s.substr(i + 2, end - (i + 2)), baseFontIdx, baseHp, baseColorIdx, true, baseItalic, outLinks);
                out += "}";
                i = end + 2;
                continue;
            }
        }

        // Italic *...* or _..._
        if ((s[i] == L'*' || s[i] == L'_') && i + 1 < n && !std::iswspace(s[i + 1])) {
            wchar_t marker = s[i];
            bool okBoundary = (marker == L'*') || (i == 0 || !std::iswalnum(s[i - 1]));
            if (okBoundary) {
                size_t end = i + 1;
                while (end < n) {
                    if (s[end] == marker && (marker == L'*' || end + 1 == n || !std::iswalnum(s[end + 1]))) {
                        break;
                    }
                    ++end;
                }
                if (end < n && end > i + 1 && !std::iswspace(s[end - 1])) {
                    out += "{\\i ";
                    EmitInlineRtf(out, s.substr(i + 1, end - (i + 1)), baseFontIdx, baseHp, baseColorIdx, baseBold, true, outLinks);
                    out += "}";
                    i = end + 1;
                    continue;
                }
            }
        }

        // Normal char run up to next potential marker
        size_t next = i + 1;
        while (next < n) {
            wchar_t c = s[next];
            if (c == L'\\' || c == L'`' || c == L'*' || c == L'_' || c == L'~' || c == L'[' || c == L'!') break;
            ++next;
        }
        appendPlain(s.substr(i, next - i));
        i = next;
    }
}

inline bool IsHorizontalRuleLine(const std::wstring& trimmed) {
    if (trimmed.size() < 3) return false;
    wchar_t ch = trimmed[0];
    if (ch != L'-' && ch != L'*' && ch != L'_') return false;
    int count = 0;
    for (wchar_t c : trimmed) {
        if (c == ch) ++count;
        else if (c != L' ' && c != L'\t') return false;
    }
    return count >= 3;
}

inline bool IsFenceLine(const std::wstring& trimmed, wchar_t& outFenceChar, size_t& outFenceLen) {
    if (trimmed.size() < 3) return false;
    wchar_t fc = trimmed[0];
    if (fc != L'`' && fc != L'~') return false;
    size_t len = 0;
    while (len < trimmed.size() && trimmed[len] == fc) ++len;
    if (len < 3) return false;
    outFenceChar = fc;
    outFenceLen = len;
    return true;
}

inline bool IsTableSeparatorLine(const std::wstring& trimmed) {
    if (trimmed.find(L'|') == std::wstring::npos) return false;
    bool hasDash = false;
    for (wchar_t c : trimmed) {
        if (c == L'-') hasDash = true;
        else if (c != L'|' && c != L':' && c != L' ' && c != L'\t') return false;
    }
    return hasDash;
}

struct RtfGroupState {
    int fontIdx = 0;
    int fsHalfPt = 23;
    bool bold = false;
    bool italic = false;
    bool strike = false;
    bool underline = false;
    int cfIdx = 1;
    int highlightIdx = 0;
    int ucSkip = 1;
    bool skipGroup = false;
};

struct RtfParaState {
    int liTwips = 0;
    int fiTwips = 0;
    int sbTwips = 0;
    int saTwips = 0;
};

struct StyledRun {
    std::wstring text;
    int fontIdx = 0;
    int fsHalfPt = 23;
    bool bold = false;
    bool italic = false;
    bool strike = false;
    bool underline = false;
    int cfIdx = 1;
    int highlightIdx = 0;
};

struct ParsedPara {
    RtfParaState para;
    std::vector<StyledRun> runs;
};

inline void AppendRunChar(ParsedPara& p, const RtfGroupState& st, wchar_t ch) {
    if (!p.runs.empty()) {
        auto& last = p.runs.back();
        if (last.fontIdx == st.fontIdx &&
            last.fsHalfPt == st.fsHalfPt &&
            last.bold == st.bold &&
            last.italic == st.italic &&
            last.strike == st.strike &&
            last.underline == st.underline &&
            last.cfIdx == st.cfIdx &&
            last.highlightIdx == st.highlightIdx) {
            last.text.push_back(ch);
            return;
        }
    }
    p.runs.push_back({std::wstring(1, ch), st.fontIdx, st.fsHalfPt, st.bold, st.italic, st.strike, st.underline, st.cfIdx, st.highlightIdx});
}

inline void AppendRunStr(ParsedPara& p, const RtfGroupState& st, const std::wstring& str) {
    for (wchar_t ch : str) AppendRunChar(p, st, ch);
}

inline std::wstring ParaPlainText(const ParsedPara& p) {
    std::wstring out;
    for (const auto& r : p.runs) out += r.text;
    return out;
}

struct FontInfo {
    bool isCode = false;
    bool isMath = false;
    UINT codePage = 1252;
};

using FontTableMap = std::unordered_map<int, FontInfo>;

inline UINT CharsetToCodePage(int charset) {
    switch (charset) {
        case 163: return 1258; // Vietnamese
        case 238: return 1250; // Central/Eastern European (Đ/đ = 0xD0/0xF0)
        case 204: return 1251; // Cyrillic
        case 161: return 1253; // Greek
        case 162: return 1254; // Turkish
        case 177: return 1255; // Hebrew
        case 178: return 1256; // Arabic
        case 186: return 1257; // Baltic
        default:  return 1252;
    }
}

struct MdRun {
    std::wstring text;
    bool isCode = false;
    bool isInlineImage = false;
    bool bold = false;
    bool italic = false;
    bool strike = false;
    bool underline = false;
};

inline std::wstring SerializeRuns(
    const std::vector<StyledRun>& runs,
    size_t skipChars,
    const FontTableMap& fontTable,
    bool ignoreBaseBold,
    const VisualLinkMap& linkMap) {

    auto fontIsCode = [&](int fidx) -> bool {
        auto it = fontTable.find(fidx);
        return (it != fontTable.end()) ? it->second.isCode : (fidx == 1);
    };

    // 1. Project into normalized MdRuns and coalesce adjacent runs with identical Markdown formatting
    std::vector<MdRun> merged;
    size_t skipped = 0;
    for (const auto& r : runs) {
        std::wstring txt = r.text;
        if (skipped < skipChars) {
            size_t take = std::min(txt.size(), skipChars - skipped);
            txt.erase(0, take);
            skipped += take;
            if (txt.empty()) continue;
        }
        bool isCode = fontIsCode(r.fontIdx);
        bool isImg = isCode && (txt.rfind(L"![", 0) == 0);
        bool b = (!isCode && !r.underline) ? (r.bold && !ignoreBaseBold) : false;
        bool it = (!isCode && !r.underline) ? r.italic : false;
        bool st = (!isCode && !r.underline) ? r.strike : false;
        bool ul = (!isCode) ? r.underline : false;

        if (!merged.empty() && !isImg && !merged.back().isInlineImage) {
            auto& prev = merged.back();
            if (prev.isCode == isCode &&
                prev.bold == b &&
                prev.italic == it &&
                prev.strike == st &&
                prev.underline == ul) {
                prev.text += txt;
                continue;
            }
        }
        merged.push_back({std::move(txt), isCode, isImg, b, it, st, ul});
    }

    // 2. Serialize each coalesced MdRun cleanly
    std::wstring out;
    for (const auto& mr : merged) {
        const std::wstring& txt = mr.text;
        size_t lws = 0;
        while (lws < txt.size() && txt[lws] == L' ') ++lws;
        size_t rws = txt.size();
        while (rws > lws && txt[rws - 1] == L' ') --rws;

        if (lws == txt.size()) {
            out += txt;
            continue;
        }

        std::wstring lead = txt.substr(0, lws);
        std::wstring core = txt.substr(lws, rws - lws);
        std::wstring trail = txt.substr(rws);

        out += lead;

        if (mr.isCode) {
            if (mr.isInlineImage) {
                out += core;
            } else {
                out.push_back(L'`');
                out += core;
                out.push_back(L'`');
            }
            out += trail;
            continue;
        }

        if (mr.underline) {
            auto it = linkMap.find(core);
            if (it != linkMap.end() && !it->second.empty()) {
                out += L"[" + core + L"](" + it->second + L")";
            } else if (core.rfind(L"http://", 0) == 0 || core.rfind(L"https://", 0) == 0) {
                out += L"[" + core + L"](" + core + L")";
            } else {
                out += L"[" + core + L"](url)";
            }
            out += trail;
            continue;
        }

        if (mr.strike) out += L"~~";
        if (mr.bold && mr.italic) out += L"***";
        else if (mr.bold) out += L"**";
        else if (mr.italic) out += L"*";

        out += core;

        if (mr.bold && mr.italic) out += L"***";
        else if (mr.bold) out += L"**";
        else if (mr.italic) out += L"*";
        if (mr.strike) out += L"~~";

        out += trail;
    }
    return out;
}

inline int DetectHeadingTier(const ParsedPara& p, const FontTableMap& fontTable, float zoom) {
    if (p.runs.empty()) return 0;
    size_t nonSpaceTotal = 0;
    int weightedFontIdx = -1;
    int maxNonSpaceFs = 0;
    bool allBold = true;

    for (const auto& r : p.runs) {
        for (wchar_t c : r.text) {
            if (!std::iswspace(c)) {
                ++nonSpaceTotal;
                if (weightedFontIdx < 0) weightedFontIdx = r.fontIdx;
                maxNonSpaceFs = std::max(maxNonSpaceFs, r.fsHalfPt);
                if (!r.bold) allBold = false;
            }
        }
    }
    if (nonSpaceTotal == 0) return 0;
    if (auto it = fontTable.find(weightedFontIdx); it != fontTable.end()) {
        if (it->second.isCode || it->second.isMath) return 0;
    }

    int baseHp = BaseHalfPt(zoom);
    int h1 = HeadingHalfPt(1, zoom);
    int h2 = HeadingHalfPt(2, zoom);
    int h3 = HeadingHalfPt(3, zoom);
    int h4 = HeadingHalfPt(4, zoom);

    if (maxNonSpaceFs >= (h1 + h2) / 2) return 1;
    if (maxNonSpaceFs >= (h2 + h3) / 2) return 2;
    if (maxNonSpaceFs >= (h3 + h4) / 2) return 3;
    if (maxNonSpaceFs >= (h4 + baseHp + 1) / 2 && (allBold || p.para.sbTwips >= 80)) return 4;
    if (allBold && p.para.sbTwips >= 100 && maxNonSpaceFs >= baseHp - 1) return 5;
    if (allBold && p.para.sbTwips >= 80 && maxNonSpaceFs < baseHp - 1) return 6;
    return 0;
}

inline bool IsAllCodeFont(const ParsedPara& p, const FontTableMap& fontTable) {
    if (p.runs.empty()) return false;
    bool hasAny = false;
    for (const auto& r : p.runs) {
        bool isCode = false;
        if (auto it = fontTable.find(r.fontIdx); it != fontTable.end()) isCode = it->second.isCode;
        for (wchar_t c : r.text) {
            if (!std::iswspace(c)) {
                hasAny = true;
                if (!isCode) return false;
            }
        }
    }
    return hasAny;
}

} // namespace vdetail

inline std::string MarkdownToRtf(
    const std::string& utf8,
    const VisualPalette& pal,
    float zoom,
    VisualLinkMap& outLinks) {

    outLinks.clear();
    std::wstring wide = vdetail::Utf8ToWideLocal(utf8);

    std::vector<std::wstring> lines;
    {
        size_t pos = 0;
        while (pos <= wide.size()) {
            size_t nl = wide.find(L'\n', pos);
            std::wstring ln = (nl == std::wstring::npos) ? wide.substr(pos) : wide.substr(pos, nl - pos);
            if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
            lines.push_back(std::move(ln));
            if (nl == std::wstring::npos) break;
            pos = nl + 1;
        }
    }

    int baseHp = vdetail::BaseHalfPt(zoom);
    int codeHp = vdetail::CodeHalfPt(zoom);

    std::string rtf;
    rtf.reserve(utf8.size() * 2 + 1024);
    rtf += "{\\rtf1\\ansi\\ansicpg1252\\deff0"
           "{\\fonttbl"
           "{\\f0\\fnil\\fcharset0 Segoe UI;}"
           "{\\f1\\fnil\\fcharset0 Consolas;}"
           "{\\f2\\fnil\\fcharset0 Cambria Math;}"
           "}"
           "{\\colortbl;";
    vdetail::AppendRtfColor(rtf, pal.text);           // 1
    vdetail::AppendRtfColor(rtf, pal.textMuted);      // 2
    vdetail::AppendRtfColor(rtf, pal.link);           // 3
    vdetail::AppendRtfColor(rtf, pal.accent);         // 4
    vdetail::AppendRtfColor(rtf, pal.border);         // 5
    vdetail::AppendRtfColor(rtf, pal.bgCode);         // 6
    vdetail::AppendRtfColor(rtf, pal.bgElevated);     // 7
    vdetail::AppendRtfColor(rtf, pal.alertNote);      // 8
    vdetail::AppendRtfColor(rtf, pal.alertTip);       // 9
    vdetail::AppendRtfColor(rtf, pal.alertImportant); // 10
    vdetail::AppendRtfColor(rtf, pal.alertWarning);   // 11
    vdetail::AppendRtfColor(rtf, pal.alertCaution);   // 12
    rtf += "}";

    bool inFence = false;
    wchar_t fenceChar = L'`';
    size_t fenceLen = 0;
    bool inMathBlock = false;
    int activeAlertColor = 0;

    for (size_t li = 0; li < lines.size(); ++li) {
        const std::wstring& ln = lines[li];
        std::wstring trimmed = vdetail::TrimW(ln);

        if (li > 0) rtf += "\\par\n";

        // 1. Inside fenced code block
        if (inFence) {
            wchar_t fc = 0;
            size_t fl = 0;
            bool isClose = vdetail::IsFenceLine(trimmed, fc, fl) && fc == fenceChar && fl >= fenceLen &&
                           vdetail::TrimW(trimmed.substr(fl)).empty();
            rtf += "\\pard\\plain\\li180\\sa20\\f1\\fs" + std::to_string(codeHp) + "\\highlight6";
            rtf += isClose ? "\\cf2 " : "\\cf1 ";
            vdetail::AppendRtfEscapedWide(rtf, ln);
            if (isClose) inFence = false;
            continue;
        }

        // 2. Inside $$ display math block
        if (inMathBlock) {
            bool isClose = (trimmed == L"$$");
            rtf += "\\pard\\plain\\li180\\sa20\\f2\\fs" + std::to_string(baseHp) + "\\highlight7";
            rtf += isClose ? "\\cf2 " : "\\cf1 ";
            vdetail::AppendRtfEscapedWide(rtf, ln);
            if (isClose) inMathBlock = false;
            continue;
        }

        // 3. Opening code fence
        {
            wchar_t fc = 0;
            size_t fl = 0;
            if (vdetail::IsFenceLine(trimmed, fc, fl)) {
                inFence = true;
                fenceChar = fc;
                fenceLen = fl;
                rtf += "\\pard\\plain\\sb60\\li180\\sa20\\f1\\fs" + std::to_string(codeHp) + "\\highlight6\\cf2 ";
                vdetail::AppendRtfEscapedWide(rtf, ln);
                continue;
            }
        }

        // 4. Display math $$ ... $$
        if (trimmed.rfind(L"$$", 0) == 0) {
            bool singleLineMath = (trimmed.size() > 4 && trimmed.rfind(L"$$") == trimmed.size() - 2);
            rtf += "\\pard\\plain\\sb60\\li180\\sa60\\f2\\fs" + std::to_string(baseHp) + "\\highlight7\\cf1 ";
            vdetail::AppendRtfEscapedWide(rtf, ln);
            if (!singleLineMath) inMathBlock = true;
            continue;
        }

        // 5. Empty line
        if (trimmed.empty()) {
            activeAlertColor = 0;
            rtf += "\\pard\\plain\\sa40\\f0\\fs" + std::to_string(baseHp) + "\\cf1 ";
            continue;
        }

        // 6. Table rows (header or body or separator)
        if (!trimmed.empty() && trimmed.front() == L'|') {
            bool isSep = vdetail::IsTableSeparatorLine(trimmed);
            bool nextIsSep = (li + 1 < lines.size()) && vdetail::IsTableSeparatorLine(vdetail::TrimW(lines[li + 1]));
            rtf += "\\pard\\plain\\li100\\sa20\\f1\\fs" + std::to_string(codeHp) + "\\highlight7";
            if (isSep) rtf += "\\cf5 ";
            else if (nextIsSep) rtf += "\\b\\cf1 ";
            else rtf += "\\cf1 ";
            vdetail::AppendRtfEscapedWide(rtf, ln);
            continue;
        }

        // 7. Horizontal rule
        if (vdetail::IsHorizontalRuleLine(trimmed)) {
            activeAlertColor = 0;
            rtf += "\\pard\\plain\\sb80\\sa80\\f0\\fs" + std::to_string(baseHp) + "\\cf5 ";
            vdetail::AppendRtfEscapedWide(rtf, L"\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500");
            continue;
        }

        // 8. ATX Heading #..######
        {
            size_t h = 0;
            while (h < trimmed.size() && h < 6 && trimmed[h] == L'#') ++h;
            if (h >= 1 && h <= 6 && (h == trimmed.size() || trimmed[h] == L' ' || trimmed[h] == L'\t')) {
                activeAlertColor = 0;
                std::wstring body = (h < trimmed.size()) ? vdetail::TrimW(trimmed.substr(h + 1)) : L"";
                int hp = vdetail::HeadingHalfPt(static_cast<int>(h), zoom);
                int sb = (h == 1) ? 160 : (h == 2 ? 140 : (h <= 4 ? 100 : 80));
                int sa = (h <= 2) ? 80 : 60;
                int col = (h >= 5) ? 2 : 1;
                rtf += "\\pard\\plain\\sb" + std::to_string(sb) + "\\sa" + std::to_string(sa) +
                       "\\f0\\b\\fs" + std::to_string(hp) + "\\cf" + std::to_string(col) + " ";
                vdetail::EmitInlineRtf(rtf, body, 0, hp, col, true, false, outLinks);
                continue;
            }
        }

        // 9. Blockquote & GitHub Alerts
        if (!trimmed.empty() && trimmed[0] == L'>') {
            std::wstring body = trimmed.substr(1);
            if (!body.empty() && body[0] == L' ') body.erase(0, 1);

            int barColor = activeAlertColor ? activeAlertColor : 5;
            bool isAlertTag = false;
            if (_wcsnicmp(body.c_str(), L"[!NOTE]", 7) == 0) { barColor = 8; activeAlertColor = 8; isAlertTag = true; }
            else if (_wcsnicmp(body.c_str(), L"[!TIP]", 6) == 0) { barColor = 9; activeAlertColor = 9; isAlertTag = true; }
            else if (_wcsnicmp(body.c_str(), L"[!IMPORTANT]", 12) == 0) { barColor = 10; activeAlertColor = 10; isAlertTag = true; }
            else if (_wcsnicmp(body.c_str(), L"[!WARNING]", 10) == 0) { barColor = 11; activeAlertColor = 11; isAlertTag = true; }
            else if (_wcsnicmp(body.c_str(), L"[!CAUTION]", 10) == 0) { barColor = 12; activeAlertColor = 12; isAlertTag = true; }

            rtf += "\\pard\\plain\\li300\\fi-180\\sa60\\f0\\fs" + std::to_string(baseHp) +
                   "{\\cf" + std::to_string(barColor) + "\\b ";
            vdetail::AppendRtfEscapedWide(rtf, L"\u2503 ");
            rtf += "}";
            if (isAlertTag) {
                rtf += "\\b\\cf" + std::to_string(barColor) + " ";
                vdetail::EmitInlineRtf(rtf, body, 0, baseHp, barColor, true, false, outLinks);
            } else {
                rtf += "\\cf2 ";
                vdetail::EmitInlineRtf(rtf, body, 0, baseHp, 2, false, false, outLinks);
            }
            continue;
        }
        activeAlertColor = 0;

        // Measure indentation for list items
        size_t indentSpaces = 0;
        size_t idx = 0;
        while (idx < ln.size() && (ln[idx] == L' ' || ln[idx] == L'\t')) {
            indentSpaces += (ln[idx] == L'\t') ? 2 : 1;
            ++idx;
        }
        int level = static_cast<int>(indentSpaces / 2);
        int liTwips = (level + 1) * 320;

        // 10. Task list item: - [ ] / - [x]
        if (idx + 5 < ln.size() &&
            (ln[idx] == L'-' || ln[idx] == L'*' || ln[idx] == L'+') &&
            ln[idx + 1] == L' ' && ln[idx + 2] == L'[' &&
            (ln[idx + 3] == L' ' || ln[idx + 3] == L'x' || ln[idx + 3] == L'X') &&
            ln[idx + 4] == L']' && ln[idx + 5] == L' ') {
            bool checked = (ln[idx + 3] == L'x' || ln[idx + 3] == L'X');
            std::wstring body = ln.substr(idx + 6);
            rtf += "\\pard\\plain\\li" + std::to_string(liTwips) + "\\fi-220\\sa50\\f0\\fs" + std::to_string(baseHp);
            rtf += checked ? "{\\cf4 " : "{\\cf2 ";
            vdetail::AppendRtfEscapedWide(rtf, checked ? L"\u2611 " : L"\u2610 ");
            rtf += "}\\cf1 ";
            vdetail::EmitInlineRtf(rtf, body, 0, baseHp, 1, false, false, outLinks);
            continue;
        }

        // 11. Unordered list item: -, *, +
        if (idx + 1 < ln.size() &&
            (ln[idx] == L'-' || ln[idx] == L'*' || ln[idx] == L'+') &&
            (ln[idx + 1] == L' ' || ln[idx + 1] == L'\t')) {
            std::wstring body = ln.substr(idx + 2);
            rtf += "\\pard\\plain\\li" + std::to_string(liTwips) + "\\fi-220\\sa50\\f0\\fs" + std::to_string(baseHp) + "{\\cf2 ";
            vdetail::AppendRtfEscapedWide(rtf, L"\u2022 ");
            rtf += "}\\cf1 ";
            vdetail::EmitInlineRtf(rtf, body, 0, baseHp, 1, false, false, outLinks);
            continue;
        }

        // 12. Ordered list item: 1. ...
        {
            size_t d = idx;
            while (d < ln.size() && std::iswdigit(ln[d])) ++d;
            if (d > idx && d + 1 < ln.size() && ln[d] == L'.' && (ln[d + 1] == L' ' || ln[d + 1] == L'\t')) {
                std::wstring num = ln.substr(idx, d - idx + 1) + L" ";
                std::wstring body = ln.substr(d + 2);
                rtf += "\\pard\\plain\\li" + std::to_string(liTwips) + "\\fi-280\\sa50\\f0\\fs" + std::to_string(baseHp) + "{\\cf2 ";
                vdetail::AppendRtfEscapedWide(rtf, num);
                rtf += "}\\cf1 ";
                vdetail::EmitInlineRtf(rtf, body, 0, baseHp, 1, false, false, outLinks);
                continue;
            }
        }

        // 13. Normal paragraph
        rtf += "\\pard\\plain\\sa100\\f0\\fs" + std::to_string(baseHp) + "\\cf1 ";
        vdetail::EmitInlineRtf(rtf, ln, 0, baseHp, 1, false, false, outLinks);
    }

    rtf += "}";
    return rtf;
}

inline std::string RtfToMarkdown(
    const std::string& rtf,
    const VisualLinkMap& linkMap,
    float zoom) {

    using namespace vdetail;

    std::vector<ParsedPara> paras(1);
    std::vector<RtfGroupState> stack;
    stack.push_back(RtfGroupState{});
    RtfParaState curPara;

    FontTableMap fontTable;

    // Parse \fonttbl if present to detect all Consolas / Cambria Math / fcharsetN font indices
    {
        size_t ftPos = rtf.find("{\\fonttbl");
        if (ftPos != std::string::npos) {
            size_t depth = 0;
            size_t p = ftPos;
            size_t endFt = rtf.size();
            for (; p < rtf.size(); ++p) {
                if (rtf[p] == '{') ++depth;
                else if (rtf[p] == '}') {
                    if (depth > 0) --depth;
                    if (depth == 0) { endFt = p + 1; break; }
                }
            }
            std::string ft = rtf.substr(ftPos, endFt - ftPos);
            size_t scan = 0;
            while ((scan = ft.find("\\f", scan)) != std::string::npos) {
                scan += 2;
                if (scan >= ft.size() || !std::isdigit(static_cast<unsigned char>(ft[scan]))) continue;
                int fidx = 0;
                while (scan < ft.size() && std::isdigit(static_cast<unsigned char>(ft[scan]))) {
                    fidx = fidx * 10 + (ft[scan] - '0');
                    ++scan;
                }
                size_t semi = ft.find(';', scan);
                if (semi != std::string::npos) {
                    std::string entry = ft.substr(scan, semi - scan);
                    FontInfo fi;
                    size_t csPos = entry.find("\\fcharset");
                    if (csPos != std::string::npos) {
                        csPos += 9;
                        int cs = 0;
                        while (csPos < entry.size() && std::isdigit(static_cast<unsigned char>(entry[csPos]))) {
                            cs = cs * 10 + (entry[csPos] - '0');
                            ++csPos;
                        }
                        fi.codePage = CharsetToCodePage(cs);
                    }
                    if (entry.find("Consolas") != std::string::npos || entry.find("Courier") != std::string::npos) {
                        fi.isCode = true;
                    } else if (entry.find("Cambria Math") != std::string::npos) {
                        fi.isMath = true;
                    }
                    fontTable[fidx] = fi;
                }
            }
        }
    }

    auto flushPara = [&]() {
        paras.back().para = curPara;
        paras.emplace_back();
    };

    const size_t n = rtf.size();
    size_t i = 0;
    int skipChars = 0;

    while (i < n) {
        char c = rtf[i];

        if (c == '{') {
            RtfGroupState next = stack.back();
            stack.push_back(next);
            ++i;
            continue;
        }
        if (c == '}') {
            if (stack.size() > 1) stack.pop_back();
            ++i;
            continue;
        }

        if (stack.back().skipGroup) {
            ++i;
            continue;
        }

        if (c == '\r' || c == '\n') {
            ++i;
            continue;
        }

        if (c == '\\') {
            ++i;
            if (i >= n) break;
            char esc = rtf[i];

            // Destination \* ignorable group
            if (esc == '*') {
                stack.back().skipGroup = true;
                ++i;
                continue;
            }
            if (esc == '\\' || esc == '{' || esc == '}') {
                if (skipChars > 0) --skipChars;
                else AppendRunChar(paras.back(), stack.back(), static_cast<wchar_t>(esc));
                ++i;
                continue;
            }
            if (esc == '~') {
                if (skipChars > 0) --skipChars;
                else AppendRunChar(paras.back(), stack.back(), L' ');
                ++i;
                continue;
            }
            if (esc == '-' || esc == '_') {
                if (skipChars > 0) --skipChars;
                else if (esc == '_') AppendRunChar(paras.back(), stack.back(), L'-');
                ++i;
                continue;
            }
            if (esc == '\'') {
                // Hex char \'hh (Windows-1252)
                if (i + 2 < n) {
                    auto hexVal = [](char h) -> int {
                        if (h >= '0' && h <= '9') return h - '0';
                        if (h >= 'a' && h <= 'f') return 10 + (h - 'a');
                        if (h >= 'A' && h <= 'F') return 10 + (h - 'A');
                        return 0;
                    };
                    unsigned char byteVal = static_cast<unsigned char>((hexVal(rtf[i + 1]) << 4) | hexVal(rtf[i + 2]));
                    i += 3;
                    if (skipChars > 0) {
                        --skipChars;
                    } else {
                        UINT cp = 1252;
                        if (auto it = fontTable.find(stack.back().fontIdx); it != fontTable.end()) {
                            cp = it->second.codePage;
                        }
                        wchar_t wch = 0;
                        char chA = static_cast<char>(byteVal);
                        if (MultiByteToWideChar(cp, 0, &chA, 1, &wch, 1) > 0) {
                            AppendRunChar(paras.back(), stack.back(), wch);
                        }
                    }
                } else {
                    ++i;
                }
                continue;
            }

            // Control word: letters + optional signed number + optional single space delimiter
            std::string word;
            while (i < n && std::isalpha(static_cast<unsigned char>(rtf[i]))) {
                word.push_back(rtf[i++]);
            }
            bool hasParam = false;
            int param = 0;
            bool neg = false;
            if (i < n && rtf[i] == '-') {
                neg = true;
                ++i;
            }
            while (i < n && std::isdigit(static_cast<unsigned char>(rtf[i]))) {
                hasParam = true;
                param = param * 10 + (rtf[i++] - '0');
            }
            if (neg) param = -param;
            if (i < n && rtf[i] == ' ') ++i;

            if (word == "fonttbl" || word == "colortbl" || word == "stylesheet" ||
                word == "info" || word == "pict" || word == "object" || word == "generator") {
                stack.back().skipGroup = true;
                continue;
            }
            if (word == "u" && hasParam) {
                wchar_t wc = static_cast<wchar_t>(static_cast<uint16_t>(static_cast<int16_t>(param)));
                AppendRunChar(paras.back(), stack.back(), wc);
                skipChars = stack.back().ucSkip;
                continue;
            }
            if (word == "uc" && hasParam) {
                stack.back().ucSkip = std::max(0, param);
                continue;
            }
            if (word == "par" || word == "line") {
                flushPara();
                skipChars = 0;
                continue;
            }
            if (word == "tab") {
                AppendRunChar(paras.back(), stack.back(), L'\t');
                continue;
            }
            if (word == "bullet") {
                AppendRunChar(paras.back(), stack.back(), L'\u2022');
                continue;
            }
            if (word == "endash") { AppendRunChar(paras.back(), stack.back(), L'\u2013'); continue; }
            if (word == "emdash") { AppendRunChar(paras.back(), stack.back(), L'\u2014'); continue; }
            if (word == "lquote") { AppendRunChar(paras.back(), stack.back(), L'\u2018'); continue; }
            if (word == "rquote") { AppendRunChar(paras.back(), stack.back(), L'\u2019'); continue; }
            if (word == "ldblquote") { AppendRunChar(paras.back(), stack.back(), L'\u201C'); continue; }
            if (word == "rdblquote") { AppendRunChar(paras.back(), stack.back(), L'\u201D'); continue; }
            if (word == "plain") {
                stack.back().fontIdx = 0;
                stack.back().fsHalfPt = 24;
                stack.back().bold = false;
                stack.back().italic = false;
                stack.back().strike = false;
                stack.back().underline = false;
                stack.back().cfIdx = 0;
                stack.back().highlightIdx = 0;
                continue;
            }
            if (word == "pard") {
                curPara = RtfParaState{};
                continue;
            }
            if (word == "li" && hasParam) { curPara.liTwips = param; continue; }
            if (word == "fi" && hasParam) { curPara.fiTwips = param; continue; }
            if (word == "sb" && hasParam) { curPara.sbTwips = param; continue; }
            if (word == "sa" && hasParam) { curPara.saTwips = param; continue; }
            if (word == "f" && hasParam) { stack.back().fontIdx = param; continue; }
            if (word == "fs" && hasParam) { stack.back().fsHalfPt = param; continue; }
            if (word == "cf" && hasParam) { stack.back().cfIdx = param; continue; }
            if (word == "highlight" && hasParam) { stack.back().highlightIdx = param; continue; }
            if (word == "b") { stack.back().bold = !hasParam || param != 0; continue; }
            if (word == "i") { stack.back().italic = !hasParam || param != 0; continue; }
            if (word == "strike") { stack.back().strike = !hasParam || param != 0; continue; }
            if (word == "ul") { stack.back().underline = !hasParam || param != 0; continue; }
            if (word == "ulnone" || word == "ul0") { stack.back().underline = false; continue; }
            continue;
        }

        // Plain character
        if (skipChars > 0) {
            --skipChars;
        } else {
            AppendRunChar(paras.back(), stack.back(), static_cast<wchar_t>(static_cast<unsigned char>(c)));
        }
        ++i;
    }

    paras.back().para = curPara;
    // RichEdit often emits a trailing empty \par at end of document
    if (paras.size() > 1 && paras.back().runs.empty()) {
        paras.pop_back();
    }

    std::vector<std::wstring> mdLines;
    mdLines.reserve(paras.size());

    bool inFence = false;
    wchar_t fenceChar = L'`';
    size_t fenceLen = 0;
    bool inMath = false;

    for (const auto& p : paras) {
        std::wstring plain = ParaPlainText(p);
        std::wstring trimmed = TrimW(plain);

        if (inFence) {
            mdLines.push_back(plain);
            wchar_t fc = 0;
            size_t fl = 0;
            if (IsFenceLine(trimmed, fc, fl) && fc == fenceChar && fl >= fenceLen &&
                TrimW(trimmed.substr(fl)).empty()) {
                inFence = false;
            }
            continue;
        }
        if (inMath) {
            mdLines.push_back(plain);
            if (trimmed == L"$$") inMath = false;
            continue;
        }

        {
            wchar_t fc = 0;
            size_t fl = 0;
            if (IsFenceLine(trimmed, fc, fl)) {
                inFence = true;
                fenceChar = fc;
                fenceLen = fl;
                mdLines.push_back(plain);
                continue;
            }
        }
        if (trimmed.rfind(L"$$", 0) == 0) {
            mdLines.push_back(plain);
            if (!(trimmed.size() > 4 && trimmed.rfind(L"$$") == trimmed.size() - 2)) {
                inMath = true;
            }
            continue;
        }
        if (trimmed.empty()) {
            mdLines.push_back(L"");
            continue;
        }
        if (trimmed.front() == L'|' && IsAllCodeFont(p, fontTable)) {
            mdLines.push_back(plain);
            continue;
        }
        if (trimmed.rfind(L"![", 0) == 0 && IsAllCodeFont(p, fontTable)) {
            mdLines.push_back(plain);
            continue;
        }
        {
            bool allRule = trimmed.size() >= 6;
            for (wchar_t ch : trimmed) {
                if (ch != L'\u2500') { allRule = false; break; }
            }
            if (allRule) {
                mdLines.push_back(L"---");
                continue;
            }
        }

        // Blockquote / Alert marker "┃ "
        if (plain.rfind(L"\u2503 ", 0) == 0) {
            bool isAlertTag = (plain.rfind(L"\u2503 [!", 0) == 0);
            mdLines.push_back(L"> " + SerializeRuns(p.runs, 2, fontTable, isAlertTag, linkMap));
            continue;
        }
        if (plain == L"\u2503") {
            mdLines.push_back(L">");
            continue;
        }

        // Compute list indent level from paragraph indent
        int level = std::max(0, (p.para.liTwips / 320) - 1);
        std::wstring indent(static_cast<size_t>(level) * 2, L' ');

        // Task list "☐ " / "☑ "
        if (plain.rfind(L"\u2610 ", 0) == 0) {
            mdLines.push_back(indent + L"- [ ] " + SerializeRuns(p.runs, 2, fontTable, false, linkMap));
            continue;
        }
        if (plain.rfind(L"\u2611 ", 0) == 0) {
            mdLines.push_back(indent + L"- [x] " + SerializeRuns(p.runs, 2, fontTable, false, linkMap));
            continue;
        }

        // Bullet list "• "
        if (plain.rfind(L"\u2022 ", 0) == 0) {
            mdLines.push_back(indent + L"- " + SerializeRuns(p.runs, 2, fontTable, false, linkMap));
            continue;
        }

        // Ordered list "1. "
        {
            size_t d = 0;
            while (d < plain.size() && std::iswdigit(plain[d])) ++d;
            if (d > 0 && d + 1 < plain.size() && plain[d] == L'.' && plain[d + 1] == L' ') {
                std::wstring prefix = plain.substr(0, d + 2);
                mdLines.push_back(indent + prefix + SerializeRuns(p.runs, d + 2, fontTable, false, linkMap));
                continue;
            }
        }

        // Headings
        int hTier = DetectHeadingTier(p, fontTable, zoom);
        if (hTier >= 1 && hTier <= 6) {
            std::wstring hashes(static_cast<size_t>(hTier), L'#');
            mdLines.push_back(hashes + L" " + SerializeRuns(p.runs, 0, fontTable, true, linkMap));
            continue;
        }

        // Normal paragraph
        mdLines.push_back(SerializeRuns(p.runs, 0, fontTable, false, linkMap));
    }

    std::wstring joined;
    for (size_t k = 0; k < mdLines.size(); ++k) {
        if (k > 0) joined.push_back(L'\n');
        joined += mdLines[k];
    }
    return WideToUtf8Local(joined);
}

// --- RichEdit Streaming & Formatting Helpers ---

namespace vdetail {
struct StreamBufCtx {
    const char* data = nullptr;
    size_t size = 0;
    size_t pos = 0;
    std::string* out = nullptr;
};

inline DWORD CALLBACK StreamInCb(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG* pcb) {
    auto* ctx = reinterpret_cast<StreamBufCtx*>(dwCookie);
    if (!ctx || !pcb) return 1;
    size_t rem = (ctx->pos < ctx->size) ? (ctx->size - ctx->pos) : 0;
    LONG toCopy = static_cast<LONG>(std::min<size_t>(rem, static_cast<size_t>(std::max<LONG>(0, cb))));
    if (toCopy > 0) {
        std::memcpy(pbBuff, ctx->data + ctx->pos, static_cast<size_t>(toCopy));
        ctx->pos += static_cast<size_t>(toCopy);
    }
    *pcb = toCopy;
    return 0;
}

inline DWORD CALLBACK StreamOutCb(DWORD_PTR dwCookie, LPBYTE pbBuff, LONG cb, LONG* pcb) {
    auto* ctx = reinterpret_cast<StreamBufCtx*>(dwCookie);
    if (!ctx || !ctx->out || !pcb) return 1;
    if (cb > 0) {
        ctx->out->append(reinterpret_cast<const char*>(pbBuff), static_cast<size_t>(cb));
    }
    *pcb = cb;
    return 0;
}
} // namespace vdetail

inline void StreamRtfIn(HWND hwnd, const std::string& rtf) {
    if (!hwnd) return;
    vdetail::StreamBufCtx ctx{rtf.data(), rtf.size(), 0, nullptr};
    EDITSTREAM es{};
    es.dwCookie = reinterpret_cast<DWORD_PTR>(&ctx);
    es.pfnCallback = vdetail::StreamInCb;
    SendMessageW(hwnd, EM_STREAMIN, SF_RTF, reinterpret_cast<LPARAM>(&es));
    SendMessageW(hwnd, EM_EMPTYUNDOBUFFER, 0, 0);
}

inline std::string StreamRtfOut(HWND hwnd) {
    if (!hwnd) return {};
    std::string out;
    out.reserve(4096);
    vdetail::StreamBufCtx ctx{nullptr, 0, 0, &out};
    EDITSTREAM es{};
    es.dwCookie = reinterpret_cast<DWORD_PTR>(&ctx);
    es.pfnCallback = vdetail::StreamOutCb;
    SendMessageW(hwnd, EM_STREAMOUT, SF_RTF | SFF_PLAINRTF, reinterpret_cast<LPARAM>(&es));
    return out;
}

inline void ApplyVisualThemeAndMargins(
    HWND hwnd,
    const VisualPalette& pal,
    int clientPxW,
    int clientPxH,
    float dpi,
    float zoom,
    bool centered) {

    if (!hwnd) return;
    SendMessageW(hwnd, EM_SETBKGNDCOLOR, 0, static_cast<LPARAM>(pal.bg));

    float scale = dpi / 96.0f;
    int padY = static_cast<int>(16.0f * scale);
    int padX = static_cast<int>(18.0f * scale);
    if (centered) {
        float dipW = static_cast<float>(clientPxW) / scale;
        float maxCol = std::min(840.0f * std::max(1.0f, zoom * 0.95f), std::max(240.0f, dipW - 48.0f));
        float side = std::max(24.0f, (dipW - maxCol) * 0.5f);
        padX = static_cast<int>(side * scale);
    }
    RECT rc{padX, padY, std::max(padX + 60, clientPxW - padX), std::max(padY + 40, clientPxH - padY)};
    SendMessageW(hwnd, EM_SETRECT, 0, reinterpret_cast<LPARAM>(&rc));
}

inline std::wstring GetRichEditLineText(HWND hwnd, LONG lineIdx) {
    if (!hwnd || lineIdx < 0) return {};
    LONG charIdx = static_cast<LONG>(SendMessageW(hwnd, EM_LINEINDEX, static_cast<WPARAM>(lineIdx), 0));
    if (charIdx < 0) return {};
    LONG lineLen = static_cast<LONG>(SendMessageW(hwnd, EM_LINELENGTH, static_cast<WPARAM>(charIdx), 0));
    if (lineLen <= 0) return {};
    std::wstring buf(static_cast<size_t>(std::max<LONG>(4, lineLen + 2)), L'\0');
    buf[0] = static_cast<wchar_t>(std::min<LONG>(lineLen + 1, 32760));
    LRESULT copied = SendMessageW(hwnd, EM_GETLINE, static_cast<WPARAM>(lineIdx), reinterpret_cast<LPARAM>(buf.data()));
    buf.resize(static_cast<size_t>(std::max<LRESULT>(0, copied)));
    while (!buf.empty() && (buf.back() == L'\r' || buf.back() == L'\n')) buf.pop_back();
    return buf;
}

inline void VisualApplyHeading(HWND hwnd, int level, const VisualPalette& pal, float zoom) {
    if (!hwnd) return;
    CHARRANGE origSel{};
    SendMessageW(hwnd, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&origSel));
    LONG lineIdx = static_cast<LONG>(SendMessageW(hwnd, EM_EXLINEFROMCHAR, 0, static_cast<LPARAM>(origSel.cpMin)));
    LONG lineStart = static_cast<LONG>(SendMessageW(hwnd, EM_LINEINDEX, static_cast<WPARAM>(lineIdx), 0));
    LONG lineLen = static_cast<LONG>(SendMessageW(hwnd, EM_LINELENGTH, static_cast<WPARAM>(lineStart), 0));

    CHARRANGE lineRange{lineStart, lineStart + lineLen};
    SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&lineRange));

    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_SIZE | CFM_BOLD | CFM_COLOR | CFM_BACKCOLOR | CFM_UNDERLINE;
    wcsncpy(cf.szFaceName, L"Segoe UI", LF_FACESIZE - 1);
    int hp = (level >= 1 && level <= 6) ? vdetail::HeadingHalfPt(level, zoom) : vdetail::BaseHalfPt(zoom);
    cf.yHeight = hp * 10; // twips = half-pt * 10
    cf.dwEffects = (level >= 1 && level <= 6) ? CFE_BOLD : 0;
    cf.crTextColor = (level >= 5) ? pal.textMuted : pal.text;
    cf.dwEffects |= CFE_AUTOBACKCOLOR;
    SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));

    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_SPACEBEFORE | PFM_SPACEAFTER | PFM_OFFSET | PFM_STARTINDENT;
    if (level >= 1 && level <= 6) {
        pf.dySpaceBefore = (level <= 2 ? 150 : 100);
        pf.dySpaceAfter = 60;
    } else {
        pf.dySpaceBefore = 0;
        pf.dySpaceAfter = 100;
    }
    SendMessageW(hwnd, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
    SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&origSel));
}

inline void VisualToggleCharFormat(HWND hwnd, DWORD mask, DWORD effect) {
    if (!hwnd) return;
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = mask;
    SendMessageW(hwnd, EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    bool on = (cf.dwEffects & effect) != 0;
    cf.dwMask = mask;
    cf.dwEffects = on ? 0 : effect;
    SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
}

inline void VisualToggleInlineCode(HWND hwnd, const VisualPalette& pal, float zoom) {
    if (!hwnd) return;
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_FACE | CFM_BACKCOLOR | CFM_SIZE | CFM_COLOR;
    SendMessageW(hwnd, EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
    bool isCode = (_wcsicmp(cf.szFaceName, L"Consolas") == 0);

    CHARFORMAT2W next{};
    next.cbSize = sizeof(next);
    next.dwMask = CFM_FACE | CFM_SIZE | CFM_BACKCOLOR | CFM_COLOR;
    if (isCode) {
        wcsncpy(next.szFaceName, L"Segoe UI", LF_FACESIZE - 1);
        next.yHeight = vdetail::BaseHalfPt(zoom) * 10;
        next.crTextColor = pal.text;
        next.dwEffects = CFE_AUTOBACKCOLOR;
    } else {
        wcsncpy(next.szFaceName, L"Consolas", LF_FACESIZE - 1);
        next.yHeight = std::max(14, vdetail::BaseHalfPt(zoom) - 2) * 10;
        next.crTextColor = pal.text;
        next.crBackColor = pal.bgCode;
        next.dwEffects = 0;
    }
    SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&next));
}

inline void VisualTogglePrefix(
    HWND hwnd,
    const wchar_t* prefix,
    LONG indentTwips,
    LONG offsetTwips,
    COLORREF prefixColor,
    COLORREF bodyColor) {

    if (!hwnd || !prefix) return;
    CHARRANGE origSel{};
    SendMessageW(hwnd, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&origSel));
    LONG lineIdx = static_cast<LONG>(SendMessageW(hwnd, EM_EXLINEFROMCHAR, 0, static_cast<LPARAM>(origSel.cpMin)));
    LONG lineStart = static_cast<LONG>(SendMessageW(hwnd, EM_LINEINDEX, static_cast<WPARAM>(lineIdx), 0));
    std::wstring lineTxt = GetRichEditLineText(hwnd, lineIdx);

    size_t plen = wcslen(prefix);
    bool hasPrefix = lineTxt.size() >= plen && wcsncmp(lineTxt.c_str(), prefix, plen) == 0;

    if (hasPrefix) {
        CHARRANGE delR{lineStart, lineStart + static_cast<LONG>(plen)};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&delR));
        SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));

        PARAFORMAT2 pf{};
        pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_STARTINDENT | PFM_OFFSET | PFM_SPACEAFTER;
        pf.dxStartIndent = 0;
        pf.dxOffset = 0;
        pf.dySpaceAfter = 100;
        SendMessageW(hwnd, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));

        LONG delta = static_cast<LONG>(plen);
        CHARRANGE newSel{std::max(lineStart, origSel.cpMin - delta), std::max(lineStart, origSel.cpMax - delta)};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&newSel));
    } else {
        // Strip other list/quote prefixes if present before inserting
        const wchar_t* known[] = {L"\u2022 ", L"\u2610 ", L"\u2611 ", L"\u2503 "};
        for (const wchar_t* kp : known) {
            size_t klen = wcslen(kp);
            if (lineTxt.size() >= klen && wcsncmp(lineTxt.c_str(), kp, klen) == 0) {
                CHARRANGE delR{lineStart, lineStart + static_cast<LONG>(klen)};
                SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&delR));
                SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
                origSel.cpMin = std::max(lineStart, origSel.cpMin - static_cast<LONG>(klen));
                origSel.cpMax = std::max(lineStart, origSel.cpMax - static_cast<LONG>(klen));
                break;
            }
        }

        CHARRANGE insR{lineStart, lineStart};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&insR));
        SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(prefix));

        CHARRANGE pfxR{lineStart, lineStart + static_cast<LONG>(plen)};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&pfxR));
        CHARFORMAT2W cf{};
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_COLOR;
        cf.crTextColor = prefixColor;
        SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));

        PARAFORMAT2 pf{};
        pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_STARTINDENT | PFM_OFFSET | PFM_SPACEAFTER;
        pf.dxStartIndent = indentTwips;
        pf.dxOffset = offsetTwips;
        pf.dySpaceAfter = 50;
        SendMessageW(hwnd, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));

        CHARRANGE endPfx{lineStart + static_cast<LONG>(plen), lineStart + static_cast<LONG>(plen)};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&endPfx));
        cf.crTextColor = bodyColor;
        SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));

        LONG delta = static_cast<LONG>(plen);
        CHARRANGE newSel{origSel.cpMin + delta, origSel.cpMax + delta};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&newSel));
    }
}

inline void VisualInsertLink(HWND hwnd, const VisualPalette& pal, VisualLinkMap& linkMap) {
    if (!hwnd) return;
    CHARRANGE sel{};
    SendMessageW(hwnd, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&sel));
    std::wstring label;
    if (sel.cpMax > sel.cpMin && sel.cpMax - sel.cpMin < 512) {
        std::wstring buf(static_cast<size_t>(sel.cpMax - sel.cpMin + 1), L'\0');
        TEXTRANGEW tr{};
        tr.chrg = sel;
        tr.lpstrText = buf.data();
        LRESULT got = SendMessageW(hwnd, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&tr));
        if (got > 0) {
            buf.resize(static_cast<size_t>(got));
            label = vdetail::TrimW(buf);
        }
    }
    if (label.empty()) {
        label = L"li\u00ean k\u1ebft";
        SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(label.c_str()));
        CHARRANGE newSel{sel.cpMin, sel.cpMin + static_cast<LONG>(label.size())};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&newSel));
    }
    if (linkMap.find(label) == linkMap.end()) {
        linkMap[label] = L"https://";
    }
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_UNDERLINE | CFM_COLOR;
    cf.dwEffects = CFE_UNDERLINE;
    cf.crTextColor = pal.link;
    SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
}

inline bool VisualHandleClickTaskToggle(HWND hwnd, POINT clientPt, const VisualPalette& pal) {
    if (!hwnd) return false;
    POINTL pt{clientPt.x, clientPt.y};
    LRESULT charIdx = SendMessageW(hwnd, EM_CHARFROMPOS, 0, reinterpret_cast<LPARAM>(&pt));
    if (charIdx < 0) return false;

    LONG c = static_cast<LONG>(charIdx);
    LONG lineIdx = static_cast<LONG>(SendMessageW(hwnd, EM_EXLINEFROMCHAR, 0, static_cast<LPARAM>(c)));
    LONG lineStart = static_cast<LONG>(SendMessageW(hwnd, EM_LINEINDEX, static_cast<WPARAM>(lineIdx), 0));
    if (lineStart < 0 || c > lineStart + 3) return false;

    wchar_t buf[4]{};
    TEXTRANGEW tr{};
    tr.chrg = {lineStart, lineStart + 2};
    tr.lpstrText = buf;
    LRESULT got = SendMessageW(hwnd, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&tr));
    if (got <= 0) return false;

    if (buf[0] == L'\u2610' || buf[0] == L'\u2611') {
        bool currentlyChecked = (buf[0] == L'\u2611');
        CHARRANGE origSel{};
        SendMessageW(hwnd, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&origSel));

        CHARRANGE chR{lineStart, lineStart + 1};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&chR));
        const wchar_t* rep = currentlyChecked ? L"\u2610" : L"\u2611";
        SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(rep));

        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&chR));
        CHARFORMAT2W cf{};
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_COLOR;
        cf.crTextColor = currentlyChecked ? pal.textMuted : pal.accent;
        SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));

        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&origSel));
        return true;
    }
    return false;
}

inline bool VisualHandleSmartEnter(HWND hwnd, const VisualPalette& pal, float zoom) {
    if (!hwnd) return false;
    CHARRANGE sel{};
    SendMessageW(hwnd, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&sel));
    if (sel.cpMin != sel.cpMax) return false;

    LONG lineIdx = static_cast<LONG>(SendMessageW(hwnd, EM_EXLINEFROMCHAR, 0, static_cast<LPARAM>(sel.cpMin)));
    LONG lineStart = static_cast<LONG>(SendMessageW(hwnd, EM_LINEINDEX, static_cast<WPARAM>(lineIdx), 0));
    std::wstring lineTxt = GetRichEditLineText(hwnd, lineIdx);

    auto clearEmptyPrefixAndExit = [&](size_t pfxLen) -> bool {
        CHARRANGE lineR{lineStart, lineStart + static_cast<LONG>(pfxLen)};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&lineR));
        SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
        PARAFORMAT2 pf{};
        pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_STARTINDENT | PFM_OFFSET | PFM_SPACEAFTER | PFM_SPACEBEFORE;
        pf.dxStartIndent = 0;
        pf.dxOffset = 0;
        pf.dySpaceAfter = 100;
        SendMessageW(hwnd, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
        CHARFORMAT2W cf{};
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_COLOR | CFM_BOLD | CFM_SIZE | CFM_FACE;
        wcsncpy(cf.szFaceName, L"Segoe UI", LF_FACESIZE - 1);
        cf.yHeight = vdetail::BaseHalfPt(zoom) * 10;
        cf.crTextColor = pal.text;
        SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
        return true;
    };

    // Bullet / Task / Quote continuation
    const wchar_t* prefixes[] = {L"\u2610 ", L"\u2611 ", L"\u2022 ", L"\u2503 "};
    for (const wchar_t* pfx : prefixes) {
        size_t plen = wcslen(pfx);
        if (lineTxt.size() >= plen && wcsncmp(lineTxt.c_str(), pfx, plen) == 0) {
            if (vdetail::TrimW(lineTxt.substr(plen)).empty()) {
                return clearEmptyPrefixAndExit(plen);
            }
            const wchar_t* nextPfx = (wcscmp(pfx, L"\u2611 ") == 0) ? L"\r\n\u2610 " :
                                     (wcscmp(pfx, L"\u2610 ") == 0) ? L"\r\n\u2610 " :
                                     (wcscmp(pfx, L"\u2022 ") == 0) ? L"\r\n\u2022 " : L"\r\n\u2503 ";
            SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(nextPfx));
            CHARRANGE cur{};
            SendMessageW(hwnd, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&cur));
            CHARRANGE pfxR{cur.cpMin - static_cast<LONG>(plen), cur.cpMin};
            SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&pfxR));
            CHARFORMAT2W cf{};
            cf.cbSize = sizeof(cf);
            cf.dwMask = CFM_COLOR | CFM_BOLD;
            cf.crTextColor = (wcscmp(pfx, L"\u2503 ") == 0) ? pal.border : pal.textMuted;
            SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
            SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&cur));
            cf.crTextColor = (wcscmp(pfx, L"\u2503 ") == 0) ? pal.textMuted : pal.text;
            SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
            return true;
        }
    }

    // Ordered list continuation: 1. ...
    {
        size_t d = 0;
        while (d < lineTxt.size() && std::iswdigit(lineTxt[d])) ++d;
        if (d > 0 && d + 1 < lineTxt.size() && lineTxt[d] == L'.' && lineTxt[d + 1] == L' ') {
            if (vdetail::TrimW(lineTxt.substr(d + 2)).empty()) {
                return clearEmptyPrefixAndExit(d + 2);
            }
            int num = _wtoi(lineTxt.substr(0, d).c_str()) + 1;
            std::wstring nextPfx = L"\r\n" + std::to_wstring(num) + L". ";
            SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(nextPfx.c_str()));
            CHARRANGE cur{};
            SendMessageW(hwnd, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&cur));
            CHARFORMAT2W cf{};
            cf.cbSize = sizeof(cf);
            cf.dwMask = CFM_COLOR;
            cf.crTextColor = pal.text;
            SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
            return true;
        }
    }

    // If current line was a Heading, insert newline and reset new paragraph to Body style
    CHARFORMAT2W curCf{};
    curCf.cbSize = sizeof(curCf);
    curCf.dwMask = CFM_SIZE | CFM_FACE;
    SendMessageW(hwnd, EM_GETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&curCf));
    int baseTwips = vdetail::BaseHalfPt(zoom) * 10;
    if (_wcsicmp(curCf.szFaceName, L"Consolas") != 0 && curCf.yHeight > baseTwips + 10) {
        SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"\r\n"));
        CHARFORMAT2W bodyCf{};
        bodyCf.cbSize = sizeof(bodyCf);
        bodyCf.dwMask = CFM_FACE | CFM_SIZE | CFM_BOLD | CFM_COLOR;
        wcsncpy(bodyCf.szFaceName, L"Segoe UI", LF_FACESIZE - 1);
        bodyCf.yHeight = baseTwips;
        bodyCf.crTextColor = pal.text;
        SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&bodyCf));

        PARAFORMAT2 pf{};
        pf.cbSize = sizeof(pf);
        pf.dwMask = PFM_SPACEBEFORE | PFM_SPACEAFTER | PFM_STARTINDENT | PFM_OFFSET;
        pf.dySpaceBefore = 0;
        pf.dySpaceAfter = 100;
        SendMessageW(hwnd, EM_SETPARAFORMAT, 0, reinterpret_cast<LPARAM>(&pf));
        return true;
    }

    return false;
}

inline bool VisualHandleAutoMarkdownSpace(HWND hwnd, const VisualPalette& pal, float zoom) {
    if (!hwnd) return false;
    CHARRANGE sel{};
    SendMessageW(hwnd, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&sel));
    if (sel.cpMin != sel.cpMax) return false;

    LONG lineIdx = static_cast<LONG>(SendMessageW(hwnd, EM_EXLINEFROMCHAR, 0, static_cast<LPARAM>(sel.cpMin)));
    LONG lineStart = static_cast<LONG>(SendMessageW(hwnd, EM_LINEINDEX, static_cast<WPARAM>(lineIdx), 0));
    LONG offsetInLine = sel.cpMin - lineStart;
    if (offsetInLine <= 0 || offsetInLine > 6) return false;

    std::wstring lineTxt = GetRichEditLineText(hwnd, lineIdx);
    if (offsetInLine != static_cast<LONG>(lineTxt.size())) return false;

    auto replaceWithPrefix = [&](const wchar_t* pfx, LONG indentTwips, LONG offTwips, COLORREF pfxColor, COLORREF bodyColor) {
        CHARRANGE lineR{lineStart, lineStart + offsetInLine};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&lineR));
        SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
        VisualTogglePrefix(hwnd, pfx, indentTwips, offTwips, pfxColor, bodyColor);
    };

    if (lineTxt == L"#" || lineTxt == L"##" || lineTxt == L"###" || lineTxt == L"####") {
        int lvl = static_cast<int>(lineTxt.size());
        CHARRANGE lineR{lineStart, lineStart + offsetInLine};
        SendMessageW(hwnd, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&lineR));
        SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L""));
        VisualApplyHeading(hwnd, lvl, pal, zoom);
        return true;
    }
    if (lineTxt == L"-" || lineTxt == L"*") {
        replaceWithPrefix(L"\u2022 ", 320, 220, pal.textMuted, pal.text);
        return true;
    }
    if (lineTxt == L"[]" || lineTxt == L"-[]") {
        replaceWithPrefix(L"\u2610 ", 320, 220, pal.textMuted, pal.text);
        return true;
    }
    if (lineTxt == L">") {
        replaceWithPrefix(L"\u2503 ", 300, 180, pal.border, pal.textMuted);
        return true;
    }
    return false;
}

inline std::vector<std::pair<LONG, LONG>> FindAllInRichEdit(
    HWND hwnd,
    const std::wstring& query,
    bool matchCase) {

    std::vector<std::pair<LONG, LONG>> hits;
    if (!hwnd || query.empty()) return hits;

    FINDTEXTEXW ft{};
    ft.chrg.cpMin = 0;
    ft.chrg.cpMax = -1;
    ft.lpstrText = query.c_str();
    WPARAM flags = FR_DOWN | (matchCase ? FR_MATCHCASE : 0);

    while (true) {
        LRESULT pos = SendMessageW(hwnd, EM_FINDTEXTEXW, flags, reinterpret_cast<LPARAM>(&ft));
        if (pos < 0 || ft.chrgText.cpMax <= ft.chrgText.cpMin) break;
        hits.emplace_back(ft.chrgText.cpMin, ft.chrgText.cpMax);
        ft.chrg.cpMin = ft.chrgText.cpMax;
    }
    return hits;
}

} // namespace xm

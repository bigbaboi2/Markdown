#pragma once

#include <d2d1.h>
#include <dwrite.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cwctype>
#include <string>
#include <unordered_map>
#include <vector>

namespace xm {

struct SvgStop {
    float offset = 0.0f;
    D2D1_COLOR_F color{0, 0, 0, 1};
};

struct SvgLinearGradient {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 1.0f;
    float y2 = 0.0f;
    bool x1Pct = true, y1Pct = true, x2Pct = true, y2Pct = true;
    std::vector<SvgStop> stops;
};

struct SvgPaint {
    bool isNone = false;
    bool isUrl = false;
    std::wstring urlId;
    D2D1_COLOR_F color{0, 0, 0, 1};
};

enum class SvgShapeKind {
    Rect,
    Circle,
    Ellipse,
    Line,
    Polygon,
    Polyline,
    Path,
    Text,
};

struct SvgElement {
    SvgShapeKind kind = SvgShapeKind::Rect;
    SvgPaint fill{false, false, {}, {0, 0, 0, 1}};
    SvgPaint stroke{true, false, {}, {0, 0, 0, 1}};
    float strokeWidth = 1.0f;
    float opacity = 1.0f;

    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f, rx = 0.0f, ry = 0.0f;
    float cx = 0.0f, cy = 0.0f, r = 0.0f;
    float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;

    std::vector<D2D1_POINT_2F> points;
    std::wstring pathData;

    std::wstring text;
    std::wstring fontFamily = L"Segoe UI";
    float fontSize = 14.0f;
    int fontWeight = 400;
    int textAnchor = 0; // 0=start, 1=middle, 2=end
};

struct SvgDocument {
    float viewX = 0.0f;
    float viewY = 0.0f;
    float viewW = 300.0f;
    float viewH = 150.0f;
    float width = 300.0f;
    float height = 150.0f;

    std::unordered_map<std::wstring, SvgLinearGradient> gradients;
    std::vector<SvgElement> elements;
};

namespace svg_detail {

inline std::wstring Utf8ToW(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

inline std::wstring Trim(const std::wstring& s) {
    size_t a = 0;
    while (a < s.size() && std::iswspace(s[a])) ++a;
    size_t b = s.size();
    while (b > a && std::iswspace(s[b - 1])) --b;
    return s.substr(a, b - a);
}

inline std::wstring Lower(std::wstring s) {
    for (wchar_t& c : s) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    }
    return s;
}

inline float ParseCoord(const std::wstring& raw, bool& outPct, float defVal = 0.0f) {
    std::wstring s = Trim(raw);
    outPct = false;
    if (s.empty()) return defVal;
    if (s.back() == L'%') {
        outPct = true;
        return static_cast<float>(wcstod(s.c_str(), nullptr) / 100.0);
    }
    return static_cast<float>(wcstod(s.c_str(), nullptr));
}

inline float ParseFloat(const std::wstring& raw, float defVal = 0.0f) {
    bool pct = false;
    return ParseCoord(raw, pct, defVal);
}

inline bool ParseColor(const std::wstring& rawIn, D2D1_COLOR_F& outCol) {
    std::wstring s = Lower(Trim(rawIn));
    if (s.empty() || s == L"none") return false;
    if (s == L"transparent") { outCol = {0, 0, 0, 0}; return true; }
    if (s == L"white") { outCol = {1, 1, 1, 1}; return true; }
    if (s == L"black") { outCol = {0, 0, 0, 1}; return true; }
    if (s == L"red") { outCol = {1, 0, 0, 1}; return true; }
    if (s == L"green") { outCol = {0, 0.5f, 0, 1}; return true; }
    if (s == L"blue") { outCol = {0, 0, 1, 1}; return true; }
    if (s == L"gray" || s == L"grey") { outCol = {0.5f, 0.5f, 0.5f, 1}; return true; }

    if (s[0] == L'#') {
        auto hex = [](wchar_t c) -> int {
            if (c >= L'0' && c <= L'9') return c - L'0';
            if (c >= L'a' && c <= L'f') return c - L'a' + 10;
            return 0;
        };
        if (s.size() == 4) {
            int r = hex(s[1]) * 17, g = hex(s[2]) * 17, b = hex(s[3]) * 17;
            outCol = {r / 255.0f, g / 255.0f, b / 255.0f, 1.0f};
            return true;
        }
        if (s.size() >= 7) {
            int r = hex(s[1]) * 16 + hex(s[2]);
            int g = hex(s[3]) * 16 + hex(s[4]);
            int b = hex(s[5]) * 16 + hex(s[6]);
            float a = 1.0f;
            if (s.size() == 9) a = (hex(s[7]) * 16 + hex(s[8])) / 255.0f;
            outCol = {r / 255.0f, g / 255.0f, b / 255.0f, a};
            return true;
        }
    }

    if (s.rfind(L"rgba(", 0) == 0 || s.rfind(L"rgb(", 0) == 0) {
        size_t lp = s.find(L'(');
        size_t rp = s.find(L')');
        if (lp != std::wstring::npos && rp != std::wstring::npos && rp > lp) {
            std::wstring inside = s.substr(lp + 1, rp - lp - 1);
            std::vector<float> vals;
            size_t p = 0;
            while (p < inside.size()) {
                size_t comma = inside.find(L',', p);
                std::wstring part = (comma == std::wstring::npos) ? inside.substr(p) : inside.substr(p, comma - p);
                vals.push_back(static_cast<float>(wcstod(Trim(part).c_str(), nullptr)));
                if (comma == std::wstring::npos) break;
                p = comma + 1;
            }
            if (vals.size() >= 3) {
                float a = (vals.size() >= 4) ? std::clamp(vals[3], 0.0f, 1.0f) : 1.0f;
                outCol = {std::clamp(vals[0] / 255.0f, 0.0f, 1.0f),
                          std::clamp(vals[1] / 255.0f, 0.0f, 1.0f),
                          std::clamp(vals[2] / 255.0f, 0.0f, 1.0f),
                          a};
                return true;
            }
        }
    }
    return false;
}

inline SvgPaint ParsePaint(const std::wstring& raw) {
    SvgPaint p;
    std::wstring s = Trim(raw);
    std::wstring low = Lower(s);
    if (low == L"none") {
        p.isNone = true;
        return p;
    }
    if (low.rfind(L"url(#", 0) == 0) {
        size_t close = s.find(L')', 5);
        if (close != std::wstring::npos) {
            p.isUrl = true;
            p.urlId = s.substr(5, close - 5);
            return p;
        }
    }
    if (ParseColor(s, p.color)) {
        p.isNone = false;
        return p;
    }
    p.isNone = true;
    return p;
}

inline std::wstring DecodeXmlEntities(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'&') {
            size_t semi = s.find(L';', i + 1);
            if (semi != std::wstring::npos && semi - i <= 12) {
                std::wstring ent = s.substr(i, semi - i + 1);
                if (ent == L"&amp;") out.push_back(L'&');
                else if (ent == L"&lt;") out.push_back(L'<');
                else if (ent == L"&gt;") out.push_back(L'>');
                else if (ent == L"&quot;") out.push_back(L'"');
                else if (ent == L"&apos;") out.push_back(L'\'');
                else if (ent.size() >= 4 && ent[1] == L'#') {
                    unsigned long code = (ent[2] == L'x' || ent[2] == L'X')
                        ? wcstoul(ent.c_str() + 3, nullptr, 16)
                        : wcstoul(ent.c_str() + 2, nullptr, 10);
                    if (code > 0 && code <= 0xFFFF) out.push_back(static_cast<wchar_t>(code));
                } else {
                    out += ent;
                }
                i = semi;
                continue;
            }
        }
        out.push_back(s[i]);
    }
    return out;
}

inline std::unordered_map<std::wstring, std::wstring> ParseAttributes(const std::wstring& tagBody) {
    std::unordered_map<std::wstring, std::wstring> attrs;
    size_t i = 0;
    const size_t n = tagBody.size();
    while (i < n) {
        while (i < n && std::iswspace(tagBody[i])) ++i;
        if (i >= n) break;
        size_t nameStart = i;
        while (i < n && !std::iswspace(tagBody[i]) && tagBody[i] != L'=') ++i;
        std::wstring name = Lower(tagBody.substr(nameStart, i - nameStart));
        while (i < n && std::iswspace(tagBody[i])) ++i;
        if (i >= n || tagBody[i] != L'=') continue;
        ++i;
        while (i < n && std::iswspace(tagBody[i])) ++i;
        if (i >= n) break;
        wchar_t q = tagBody[i];
        std::wstring val;
        if (q == L'"' || q == L'\'') {
            ++i;
            size_t vs = i;
            while (i < n && tagBody[i] != q) ++i;
            val = DecodeXmlEntities(tagBody.substr(vs, i - vs));
            if (i < n) ++i;
        } else {
            size_t vs = i;
            while (i < n && !std::iswspace(tagBody[i])) ++i;
            val = DecodeXmlEntities(tagBody.substr(vs, i - vs));
        }
        if (!name.empty()) attrs[name] = val;
    }

    // Expand inline style="fill:...;stroke:..."
    auto stIt = attrs.find(L"style");
    if (stIt != attrs.end()) {
        std::wstring st = stIt->second;
        size_t p = 0;
        while (p < st.size()) {
            size_t semi = st.find(L';', p);
            std::wstring item = (semi == std::wstring::npos) ? st.substr(p) : st.substr(p, semi - p);
            size_t colon = item.find(L':');
            if (colon != std::wstring::npos) {
                std::wstring k = Lower(Trim(item.substr(0, colon)));
                std::wstring v = Trim(item.substr(colon + 1));
                if (!k.empty()) attrs[k] = v;
            }
            if (semi == std::wstring::npos) break;
            p = semi + 1;
        }
    }
    return attrs;
}

inline std::vector<float> ParseNumberList(const std::wstring& s) {
    std::vector<float> nums;
    size_t i = 0;
    const size_t n = s.size();
    while (i < n) {
        while (i < n && (std::iswspace(s[i]) || s[i] == L',')) ++i;
        if (i >= n) break;
        wchar_t* endPtr = nullptr;
        float v = static_cast<float>(wcstod(s.c_str() + i, &endPtr));
        if (endPtr == s.c_str() + i) {
            ++i;
        } else {
            nums.push_back(v);
            i = static_cast<size_t>(endPtr - s.c_str());
        }
    }
    return nums;
}

inline void ApplyCommonPaint(const std::unordered_map<std::wstring, std::wstring>& attrs, SvgElement& el) {
    auto it = attrs.find(L"fill");
    if (it != attrs.end()) el.fill = ParsePaint(it->second);
    it = attrs.find(L"stroke");
    if (it != attrs.end()) el.stroke = ParsePaint(it->second);
    it = attrs.find(L"stroke-width");
    if (it != attrs.end()) el.strokeWidth = std::max(0.1f, ParseFloat(it->second, 1.0f));
    it = attrs.find(L"opacity");
    if (it != attrs.end()) el.opacity = std::clamp(ParseFloat(it->second, 1.0f), 0.0f, 1.0f);
    it = attrs.find(L"fill-opacity");
    if (it != attrs.end()) el.fill.color.a *= std::clamp(ParseFloat(it->second, 1.0f), 0.0f, 1.0f);
    it = attrs.find(L"stroke-opacity");
    if (it != attrs.end()) el.stroke.color.a *= std::clamp(ParseFloat(it->second, 1.0f), 0.0f, 1.0f);
}

inline ID2D1Brush* ResolvePaintBrush(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* sharedSolid,
    const SvgDocument& doc,
    const SvgPaint& paint,
    D2D1_RECT_F objBounds,
    float opacity,
    std::vector<ID2D1Brush*>& ownedTempBrushes) {

    if (paint.isNone) return nullptr;
    if (paint.isUrl) {
        auto git = doc.gradients.find(paint.urlId);
        if (git != doc.gradients.end() && !git->second.stops.empty()) {
            const auto& g = git->second;
            float w = std::max(1.0f, objBounds.right - objBounds.left);
            float h = std::max(1.0f, objBounds.bottom - objBounds.top);
            D2D1_POINT_2F pStart = D2D1::Point2F(
                g.x1Pct ? (objBounds.left + g.x1 * w) : g.x1,
                g.y1Pct ? (objBounds.top + g.y1 * h) : g.y1);
            D2D1_POINT_2F pEnd = D2D1::Point2F(
                g.x2Pct ? (objBounds.left + g.x2 * w) : g.x2,
                g.y2Pct ? (objBounds.top + g.y2 * h) : g.y2);

            std::vector<D2D1_GRADIENT_STOP> dStops;
            dStops.reserve(g.stops.size());
            for (const auto& s : g.stops) {
                D2D1_COLOR_F c = s.color;
                c.a *= opacity;
                dStops.push_back({s.offset, c});
            }
            ID2D1GradientStopCollection* stopCol = nullptr;
            if (SUCCEEDED(rt->CreateGradientStopCollection(
                    dStops.data(), static_cast<UINT32>(dStops.size()),
                    D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &stopCol)) && stopCol) {
                ID2D1LinearGradientBrush* lg = nullptr;
                if (SUCCEEDED(rt->CreateLinearGradientBrush(
                        D2D1::LinearGradientBrushProperties(pStart, pEnd), stopCol, &lg)) && lg) {
                    stopCol->Release();
                    ownedTempBrushes.push_back(lg);
                    return lg;
                }
                stopCol->Release();
            }
        }
        return nullptr;
    }

    D2D1_COLOR_F c = paint.color;
    c.a *= opacity;
    sharedSolid->SetColor(c);
    return sharedSolid;
}

inline ID2D1PathGeometry* BuildPathGeometry(ID2D1Factory* factory, const std::wstring& d, bool filled) {
    if (!factory || d.empty()) return nullptr;
    ID2D1PathGeometry* geo = nullptr;
    if (FAILED(factory->CreatePathGeometry(&geo)) || !geo) return nullptr;
    ID2D1GeometrySink* sink = nullptr;
    if (FAILED(geo->Open(&sink)) || !sink) {
        geo->Release();
        return nullptr;
    }

    size_t i = 0;
    const size_t n = d.size();
    auto skipSep = [&]() {
        while (i < n && (std::iswspace(d[i]) || d[i] == L',')) ++i;
    };
    auto hasNum = [&]() -> bool {
        skipSep();
        return i < n && (std::iswdigit(d[i]) || d[i] == L'-' || d[i] == L'+' || d[i] == L'.');
    };
    auto nextNum = [&]() -> float {
        skipSep();
        wchar_t* endPtr = nullptr;
        float v = static_cast<float>(wcstod(d.c_str() + i, &endPtr));
        if (endPtr == d.c_str() + i) ++i;
        else i = static_cast<size_t>(endPtr - d.c_str());
        return v;
    };

    wchar_t cmd = 0;
    bool figureOpen = false;
    D2D1_POINT_2F cur{0, 0};
    D2D1_POINT_2F figStart{0, 0};

    while (i < n) {
        skipSep();
        if (i >= n) break;
        if (std::iswalpha(d[i])) {
            cmd = d[i++];
        } else if (cmd == 0) {
            ++i;
            continue;
        }

        wchar_t uCmd = static_cast<wchar_t>(std::towupper(cmd));
        bool rel = std::iswlower(cmd) != 0;

        if (uCmd == L'Z') {
            if (figureOpen) {
                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                figureOpen = false;
                cur = figStart;
            }
            cmd = 0;
            continue;
        }

        if (uCmd == L'M') {
            if (figureOpen) {
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                figureOpen = false;
            }
            if (hasNum()) {
                float x = nextNum();
                float y = hasNum() ? nextNum() : 0.0f;
                if (rel) { x += cur.x; y += cur.y; }
                cur = {x, y};
                figStart = cur;
                sink->BeginFigure(cur, filled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
                figureOpen = true;
                cmd = rel ? L'l' : L'L';
            }
        } else if (uCmd == L'L') {
            while (hasNum()) {
                float x = nextNum();
                float y = hasNum() ? nextNum() : cur.y;
                if (rel) { x += cur.x; y += cur.y; }
                cur = {x, y};
                if (!figureOpen) {
                    sink->BeginFigure(cur, filled ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
                    figureOpen = true;
                    figStart = cur;
                } else {
                    sink->AddLine(cur);
                }
            }
        } else if (uCmd == L'H') {
            while (hasNum()) {
                float x = nextNum();
                if (rel) x += cur.x;
                cur.x = x;
                if (figureOpen) sink->AddLine(cur);
            }
        } else if (uCmd == L'V') {
            while (hasNum()) {
                float y = nextNum();
                if (rel) y += cur.y;
                cur.y = y;
                if (figureOpen) sink->AddLine(cur);
            }
        } else if (uCmd == L'C') {
            while (hasNum()) {
                float x1 = nextNum(), y1 = nextNum();
                float x2 = nextNum(), y2 = nextNum();
                float x = nextNum(), y = nextNum();
                if (rel) {
                    x1 += cur.x; y1 += cur.y;
                    x2 += cur.x; y2 += cur.y;
                    x += cur.x; y += cur.y;
                }
                cur = {x, y};
                if (figureOpen) sink->AddBezier(D2D1::BezierSegment({x1, y1}, {x2, y2}, cur));
            }
        } else if (uCmd == L'Q') {
            while (hasNum()) {
                float x1 = nextNum(), y1 = nextNum();
                float x = nextNum(), y = nextNum();
                if (rel) {
                    x1 += cur.x; y1 += cur.y;
                    x += cur.x; y += cur.y;
                }
                cur = {x, y};
                if (figureOpen) sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment({x1, y1}, cur));
            }
        } else {
            // Skip unknown segment numbers
            while (hasNum()) nextNum();
        }
    }

    if (figureOpen) {
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
    }
    sink->Close();
    sink->Release();
    return geo;
}

} // namespace svg_detail

inline SvgDocument ParseSvgUtf8(const std::string& utf8) {
    SvgDocument doc;
    std::wstring xml = svg_detail::Utf8ToW(utf8);

    std::wstring curGradId;
    bool inGradient = false;
    size_t i = 0;
    const size_t n = xml.size();

    while (i < n) {
        size_t lt = xml.find(L'<', i);
        if (lt == std::wstring::npos) break;

        if (xml.compare(lt, 4, L"<!--") == 0) {
            size_t endC = xml.find(L"-->", lt + 4);
            i = (endC == std::wstring::npos) ? n : endC + 3;
            continue;
        }
        if (xml.compare(lt, 2, L"<?") == 0) {
            size_t endPi = xml.find(L"?>", lt + 2);
            i = (endPi == std::wstring::npos) ? n : endPi + 2;
            continue;
        }

        size_t gt = xml.find(L'>', lt + 1);
        if (gt == std::wstring::npos) break;

        std::wstring inside = svg_detail::Trim(xml.substr(lt + 1, gt - lt - 1));
        i = gt + 1;
        if (inside.empty()) continue;

        if (inside[0] == L'/') {
            std::wstring closeTag = svg_detail::Lower(svg_detail::Trim(inside.substr(1)));
            if (closeTag == L"lineargradient") inGradient = false;
            continue;
        }

        bool selfClosing = (inside.back() == L'/');
        if (selfClosing) inside.pop_back();

        size_t sp = 0;
        while (sp < inside.size() && !std::iswspace(inside[sp])) ++sp;
        std::wstring tag = svg_detail::Lower(inside.substr(0, sp));
        auto attrs = svg_detail::ParseAttributes(sp < inside.size() ? inside.substr(sp) : L"");

        if (tag == L"svg") {
            if (attrs.count(L"width")) doc.width = std::max(1.0f, svg_detail::ParseFloat(attrs[L"width"], 300.0f));
            if (attrs.count(L"height")) doc.height = std::max(1.0f, svg_detail::ParseFloat(attrs[L"height"], 150.0f));
            doc.viewW = doc.width;
            doc.viewH = doc.height;
            if (attrs.count(L"viewbox")) {
                auto nums = svg_detail::ParseNumberList(attrs[L"viewbox"]);
                if (nums.size() == 4) {
                    doc.viewX = nums[0];
                    doc.viewY = nums[1];
                    doc.viewW = std::max(1.0f, nums[2]);
                    doc.viewH = std::max(1.0f, nums[3]);
                    if (!attrs.count(L"width")) doc.width = doc.viewW;
                    if (!attrs.count(L"height")) doc.height = doc.viewH;
                }
            }
        } else if (tag == L"lineargradient") {
            if (attrs.count(L"id")) {
                curGradId = attrs[L"id"];
                SvgLinearGradient g;
                if (attrs.count(L"x1")) g.x1 = svg_detail::ParseCoord(attrs[L"x1"], g.x1Pct, 0.0f);
                if (attrs.count(L"y1")) g.y1 = svg_detail::ParseCoord(attrs[L"y1"], g.y1Pct, 0.0f);
                if (attrs.count(L"x2")) g.x2 = svg_detail::ParseCoord(attrs[L"x2"], g.x2Pct, 1.0f);
                if (attrs.count(L"y2")) g.y2 = svg_detail::ParseCoord(attrs[L"y2"], g.y2Pct, 0.0f);
                doc.gradients[curGradId] = std::move(g);
                inGradient = !selfClosing;
            }
        } else if (tag == L"stop" && inGradient && !curGradId.empty()) {
            SvgStop st;
            bool pct = false;
            if (attrs.count(L"offset")) st.offset = std::clamp(svg_detail::ParseCoord(attrs[L"offset"], pct, 0.0f), 0.0f, 1.0f);
            if (attrs.count(L"stop-color")) svg_detail::ParseColor(attrs[L"stop-color"], st.color);
            if (attrs.count(L"stop-opacity")) st.color.a *= std::clamp(svg_detail::ParseFloat(attrs[L"stop-opacity"], 1.0f), 0.0f, 1.0f);
            doc.gradients[curGradId].stops.push_back(st);
        } else if (tag == L"rect") {
            SvgElement el;
            el.kind = SvgShapeKind::Rect;
            svg_detail::ApplyCommonPaint(attrs, el);
            if (attrs.count(L"x")) el.x = svg_detail::ParseFloat(attrs[L"x"]);
            if (attrs.count(L"y")) el.y = svg_detail::ParseFloat(attrs[L"y"]);
            if (attrs.count(L"width")) el.w = svg_detail::ParseFloat(attrs[L"width"]);
            if (attrs.count(L"height")) el.h = svg_detail::ParseFloat(attrs[L"height"]);
            if (attrs.count(L"rx")) el.rx = svg_detail::ParseFloat(attrs[L"rx"]);
            el.ry = attrs.count(L"ry") ? svg_detail::ParseFloat(attrs[L"ry"]) : el.rx;
            if (!attrs.count(L"rx") && attrs.count(L"ry")) el.rx = el.ry;
            doc.elements.push_back(std::move(el));
        } else if (tag == L"circle") {
            SvgElement el;
            el.kind = SvgShapeKind::Circle;
            svg_detail::ApplyCommonPaint(attrs, el);
            if (attrs.count(L"cx")) el.cx = svg_detail::ParseFloat(attrs[L"cx"]);
            if (attrs.count(L"cy")) el.cy = svg_detail::ParseFloat(attrs[L"cy"]);
            if (attrs.count(L"r")) el.r = svg_detail::ParseFloat(attrs[L"r"]);
            doc.elements.push_back(std::move(el));
        } else if (tag == L"ellipse") {
            SvgElement el;
            el.kind = SvgShapeKind::Ellipse;
            svg_detail::ApplyCommonPaint(attrs, el);
            if (attrs.count(L"cx")) el.cx = svg_detail::ParseFloat(attrs[L"cx"]);
            if (attrs.count(L"cy")) el.cy = svg_detail::ParseFloat(attrs[L"cy"]);
            if (attrs.count(L"rx")) el.rx = svg_detail::ParseFloat(attrs[L"rx"]);
            if (attrs.count(L"ry")) el.ry = svg_detail::ParseFloat(attrs[L"ry"]);
            doc.elements.push_back(std::move(el));
        } else if (tag == L"line") {
            SvgElement el;
            el.kind = SvgShapeKind::Line;
            el.fill.isNone = true;
            svg_detail::ApplyCommonPaint(attrs, el);
            if (attrs.count(L"x1")) el.x1 = svg_detail::ParseFloat(attrs[L"x1"]);
            if (attrs.count(L"y1")) el.y1 = svg_detail::ParseFloat(attrs[L"y1"]);
            if (attrs.count(L"x2")) el.x2 = svg_detail::ParseFloat(attrs[L"x2"]);
            if (attrs.count(L"y2")) el.y2 = svg_detail::ParseFloat(attrs[L"y2"]);
            doc.elements.push_back(std::move(el));
        } else if (tag == L"polygon" || tag == L"polyline") {
            SvgElement el;
            el.kind = (tag == L"polygon") ? SvgShapeKind::Polygon : SvgShapeKind::Polyline;
            if (tag == L"polyline") el.fill.isNone = true;
            svg_detail::ApplyCommonPaint(attrs, el);
            if (attrs.count(L"points")) {
                auto nums = svg_detail::ParseNumberList(attrs[L"points"]);
                for (size_t k = 0; k + 1 < nums.size(); k += 2) {
                    el.points.push_back(D2D1::Point2F(nums[k], nums[k + 1]));
                }
            }
            doc.elements.push_back(std::move(el));
        } else if (tag == L"path") {
            SvgElement el;
            el.kind = SvgShapeKind::Path;
            svg_detail::ApplyCommonPaint(attrs, el);
            if (attrs.count(L"d")) el.pathData = attrs[L"d"];
            doc.elements.push_back(std::move(el));
        } else if (tag == L"text") {
            SvgElement el;
            el.kind = SvgShapeKind::Text;
            svg_detail::ApplyCommonPaint(attrs, el);
            if (attrs.count(L"x")) el.x = svg_detail::ParseFloat(attrs[L"x"]);
            if (attrs.count(L"y")) el.y = svg_detail::ParseFloat(attrs[L"y"]);
            if (attrs.count(L"font-size")) el.fontSize = std::max(6.0f, svg_detail::ParseFloat(attrs[L"font-size"], 14.0f));
            if (attrs.count(L"font-family")) {
                std::wstring ff = attrs[L"font-family"];
                size_t comma = ff.find(L',');
                if (comma != std::wstring::npos) ff = ff.substr(0, comma);
                ff = svg_detail::Trim(ff);
                if (!ff.empty()) el.fontFamily = ff;
            }
            if (attrs.count(L"font-weight")) {
                std::wstring fw = svg_detail::Lower(attrs[L"font-weight"]);
                if (fw == L"bold") el.fontWeight = 700;
                else {
                    int w = _wtoi(fw.c_str());
                    if (w >= 100 && w <= 950) el.fontWeight = w;
                }
            }
            if (attrs.count(L"text-anchor")) {
                std::wstring ta = svg_detail::Lower(attrs[L"text-anchor"]);
                if (ta == L"middle") el.textAnchor = 1;
                else if (ta == L"end") el.textAnchor = 2;
            }
            if (!selfClosing) {
                size_t endTag = xml.find(L"</text>", i);
                if (endTag != std::wstring::npos) {
                    el.text = svg_detail::DecodeXmlEntities(svg_detail::Trim(xml.substr(i, endTag - i)));
                    i = endTag + 7;
                }
            }
            if (!el.text.empty()) {
                doc.elements.push_back(std::move(el));
            }
        }
    }
    return doc;
}

inline void DrawSvgDocument(
    ID2D1Factory* factory,
    IDWriteFactory* dwFactory,
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* sharedBrush,
    const SvgDocument& doc,
    D2D1_RECT_F destRect) {

    if (!factory || !rt || !sharedBrush) return;
    float destW = destRect.right - destRect.left;
    float destH = destRect.bottom - destRect.top;
    if (destW <= 1.0f || destH <= 1.0f || doc.viewW <= 0.0f || doc.viewH <= 0.0f) return;

    D2D1_MATRIX_3X2_F oldTx{};
    rt->GetTransform(&oldTx);
    rt->PushAxisAlignedClip(destRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    float sx = destW / doc.viewW;
    float sy = destH / doc.viewH;
    D2D1_MATRIX_3X2_F svgTx =
        D2D1::Matrix3x2F::Translation(-doc.viewX, -doc.viewY) *
        D2D1::Matrix3x2F::Scale(sx, sy) *
        D2D1::Matrix3x2F::Translation(destRect.left, destRect.top);
    rt->SetTransform(svgTx * oldTx);

    std::vector<ID2D1Brush*> tempBrushes;

    for (const auto& el : doc.elements) {
        if (el.kind == SvgShapeKind::Rect) {
            D2D1_RECT_F r = D2D1::RectF(el.x, el.y, el.x + el.w, el.y + el.h);
            ID2D1Brush* fb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.fill, r, el.opacity, tempBrushes);
            if (fb) {
                if (el.rx > 0.0f || el.ry > 0.0f) rt->FillRoundedRectangle(D2D1::RoundedRect(r, el.rx, el.ry), fb);
                else rt->FillRectangle(r, fb);
            }
            ID2D1Brush* sb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.stroke, r, el.opacity, tempBrushes);
            if (sb) {
                if (el.rx > 0.0f || el.ry > 0.0f) rt->DrawRoundedRectangle(D2D1::RoundedRect(r, el.rx, el.ry), sb, el.strokeWidth);
                else rt->DrawRectangle(r, sb, el.strokeWidth);
            }
        } else if (el.kind == SvgShapeKind::Circle || el.kind == SvgShapeKind::Ellipse) {
            float rx = (el.kind == SvgShapeKind::Circle) ? el.r : el.rx;
            float ry = (el.kind == SvgShapeKind::Circle) ? el.r : el.ry;
            D2D1_RECT_F r = D2D1::RectF(el.cx - rx, el.cy - ry, el.cx + rx, el.cy + ry);
            D2D1_ELLIPSE ell = D2D1::Ellipse(D2D1::Point2F(el.cx, el.cy), rx, ry);
            ID2D1Brush* fb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.fill, r, el.opacity, tempBrushes);
            if (fb) rt->FillEllipse(ell, fb);
            ID2D1Brush* sb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.stroke, r, el.opacity, tempBrushes);
            if (sb) rt->DrawEllipse(ell, sb, el.strokeWidth);
        } else if (el.kind == SvgShapeKind::Line) {
            D2D1_RECT_F r = D2D1::RectF(std::min(el.x1, el.x2), std::min(el.y1, el.y2),
                                        std::max(el.x1, el.x2), std::max(el.y1, el.y2));
            ID2D1Brush* sb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.stroke, r, el.opacity, tempBrushes);
            if (sb) rt->DrawLine(D2D1::Point2F(el.x1, el.y1), D2D1::Point2F(el.x2, el.y2), sb, el.strokeWidth);
        } else if ((el.kind == SvgShapeKind::Polygon || el.kind == SvgShapeKind::Polyline) && el.points.size() >= 2) {
            ID2D1PathGeometry* geo = nullptr;
            if (SUCCEEDED(factory->CreatePathGeometry(&geo)) && geo) {
                ID2D1GeometrySink* sink = nullptr;
                if (SUCCEEDED(geo->Open(&sink)) && sink) {
                    sink->BeginFigure(el.points[0], !el.fill.isNone ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
                    for (size_t k = 1; k < el.points.size(); ++k) sink->AddLine(el.points[k]);
                    sink->EndFigure(el.kind == SvgShapeKind::Polygon ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
                    sink->Close();
                    sink->Release();
                }
                D2D1_RECT_F bnd{0, 0, doc.viewW, doc.viewH};
                ID2D1Brush* fb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.fill, bnd, el.opacity, tempBrushes);
                if (fb && el.kind == SvgShapeKind::Polygon) rt->FillGeometry(geo, fb);
                ID2D1Brush* sb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.stroke, bnd, el.opacity, tempBrushes);
                if (sb) rt->DrawGeometry(geo, sb, el.strokeWidth);
                geo->Release();
            }
        } else if (el.kind == SvgShapeKind::Path) {
            ID2D1PathGeometry* geo = svg_detail::BuildPathGeometry(factory, el.pathData, !el.fill.isNone);
            if (geo) {
                D2D1_RECT_F bnd{0, 0, doc.viewW, doc.viewH};
                ID2D1Brush* fb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.fill, bnd, el.opacity, tempBrushes);
                if (fb) rt->FillGeometry(geo, fb);
                ID2D1Brush* sb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.stroke, bnd, el.opacity, tempBrushes);
                if (sb) rt->DrawGeometry(geo, sb, el.strokeWidth);
                geo->Release();
            }
        } else if (el.kind == SvgShapeKind::Text && dwFactory && !el.text.empty()) {
            D2D1_RECT_F bnd{0, 0, doc.viewW, doc.viewH};
            ID2D1Brush* fb = svg_detail::ResolvePaintBrush(rt, sharedBrush, doc, el.fill, bnd, el.opacity, tempBrushes);
            if (fb) {
                IDWriteTextFormat* fmt = nullptr;
                dwFactory->CreateTextFormat(
                    el.fontFamily.c_str(), nullptr,
                    static_cast<DWRITE_FONT_WEIGHT>(el.fontWeight),
                    DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                    el.fontSize, L"vi-VN", &fmt);
                if (fmt) {
                    IDWriteTextLayout* layout = nullptr;
                    dwFactory->CreateTextLayout(el.text.c_str(), static_cast<UINT32>(el.text.size()),
                                                fmt, 4096.0f, 512.0f, &layout);
                    fmt->Release();
                    if (layout) {
                        DWRITE_TEXT_METRICS tm{};
                        layout->GetMetrics(&tm);
                        DWRITE_LINE_METRICS lm{};
                        UINT32 cnt = 0;
                        layout->GetLineMetrics(&lm, 1, &cnt);
                        float baseline = (cnt > 0 && lm.baseline > 0.0f) ? lm.baseline : (el.fontSize * 0.8f);
                        float dx = el.x;
                        if (el.textAnchor == 1) dx -= tm.widthIncludingTrailingWhitespace * 0.5f;
                        else if (el.textAnchor == 2) dx -= tm.widthIncludingTrailingWhitespace;
                        float dy = el.y - baseline;
                        rt->DrawTextLayout(D2D1::Point2F(dx, dy), layout, fb, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
                        layout->Release();
                    }
                }
            }
        }
    }

    for (ID2D1Brush* b : tempBrushes) {
        b->Release();
    }

    rt->SetTransform(oldTx);
    rt->PopAxisAlignedClip();
}

} // namespace xm

#pragma once

#include <d2d1.h>
#include <dwrite.h>

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <queue>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace xm {

struct MermaidTheme {
    D2D1_COLOR_F cardBg{};
    D2D1_COLOR_F cardBorder{};
    D2D1_COLOR_F nodeBg{};
    D2D1_COLOR_F nodeBorder{};
    D2D1_COLOR_F diamondBg{};
    D2D1_COLOR_F textColor{};
    D2D1_COLOR_F mutedColor{};
    D2D1_COLOR_F edgeColor{};
    D2D1_COLOR_F labelBg{};
    D2D1_COLOR_F accent{};
};

enum class MermaidKind {
    Flowchart,
    Sequence,
    Pie,
    Fallback,
};

enum class FlowShape {
    Rect,
    Rounded,
    Diamond,
    Circle,
};

struct FlowNode {
    std::wstring id;
    std::wstring label;
    FlowShape shape = FlowShape::Rect;
    int rank = 0;
    int lane = 0;
    float x = 0.0f;
    float y = 0.0f;
    float w = 100.0f;
    float h = 40.0f;
};

struct FlowEdge {
    int from = -1;
    int to = -1;
    std::wstring label;
    bool dashed = false;
    bool arrow = true;
};

struct SeqParticipant {
    std::wstring id;
    std::wstring label;
    float centerX = 0.0f;
    float boxW = 100.0f;
};

struct SeqMessage {
    int from = -1;
    int to = -1;
    std::wstring label;
    bool dashed = false;
};

struct PieSlice {
    std::wstring label;
    double value = 0.0;
};

struct CompiledMermaid {
    MermaidKind kind = MermaidKind::Fallback;
    bool horizontal = true; // LR vs TD
    float width = 400.0f;
    float height = 180.0f;

    std::vector<FlowNode> flowNodes;
    std::vector<FlowEdge> flowEdges;

    std::vector<SeqParticipant> seqParts;
    std::vector<SeqMessage> seqMsgs;

    std::wstring pieTitle;
    std::vector<PieSlice> pieSlices;

    std::wstring rawSource;
};

namespace mermaid_detail {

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

inline std::wstring Unquote(std::wstring s) {
    s = Trim(s);
    if (s.size() >= 2 && ((s.front() == L'"' && s.back() == L'"') || (s.front() == L'\'' && s.back() == L'\''))) {
        return s.substr(1, s.size() - 2);
    }
    return s;
}

inline void MeasureTextBox(
    IDWriteFactory* dw,
    const std::wstring& text,
    float fontSize,
    float maxW,
    float& outW,
    float& outH) {

    outW = 40.0f;
    outH = fontSize * 1.4f;
    if (!dw || text.empty()) return;

    IDWriteTextFormat* fmt = nullptr;
    dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                         DWRITE_FONT_STRETCH_NORMAL, fontSize, L"vi-VN", &fmt);
    if (!fmt) return;
    IDWriteTextLayout* layout = nullptr;
    dw->CreateTextLayout(text.c_str(), static_cast<UINT32>(text.size()), fmt, maxW, 2000.0f, &layout);
    fmt->Release();
    if (layout) {
        DWRITE_TEXT_METRICS tm{};
        layout->GetMetrics(&tm);
        outW = tm.widthIncludingTrailingWhitespace;
        outH = tm.height;
        layout->Release();
    }
}

inline int EnsureFlowNode(
    std::vector<FlowNode>& nodes,
    std::unordered_map<std::wstring, int>& byId,
    const std::wstring& tokenRaw) {

    std::wstring tok = Trim(tokenRaw);
    if (tok.empty()) return -1;

    std::wstring id = tok;
    std::wstring label;
    FlowShape shape = FlowShape::Rect;
    bool hasExplicitShape = false;

    auto tryShape = [&](const wchar_t* open, const wchar_t* close, FlowShape sh) -> bool {
        size_t oLen = wcslen(open);
        size_t cLen = wcslen(close);
        size_t pos = tok.find(open);
        if (pos != std::wstring::npos && tok.size() >= pos + oLen + cLen &&
            tok.compare(tok.size() - cLen, cLen, close) == 0) {
            id = Trim(tok.substr(0, pos));
            label = Unquote(tok.substr(pos + oLen, tok.size() - pos - oLen - cLen));
            shape = sh;
            hasExplicitShape = true;
            return true;
        }
        return false;
    };

    if (!tryShape(L"((", L"))", FlowShape::Circle) &&
        !tryShape(L"([", L"])", FlowShape::Rounded) &&
        !tryShape(L"[", L"]", FlowShape::Rect) &&
        !tryShape(L"(", L")", FlowShape::Rounded)) {
        tryShape(L"{", L"}", FlowShape::Diamond);
    }

    if (id.empty()) return -1;

    auto it = byId.find(id);
    if (it != byId.end()) {
        if (hasExplicitShape) {
            nodes[it->second].label = label.empty() ? id : label;
            nodes[it->second].shape = shape;
        }
        return it->second;
    }

    FlowNode fn;
    fn.id = id;
    fn.label = label.empty() ? id : label;
    fn.shape = shape;
    int idx = static_cast<int>(nodes.size());
    byId[id] = idx;
    nodes.push_back(std::move(fn));
    return idx;
}

inline bool TrySplitFlowEdge(
    const std::wstring& line,
    std::wstring& outLeft,
    std::wstring& outRight,
    std::wstring& outLabel,
    bool& outDashed,
    bool& outArrow) {

    // Match patterns like:
    // A -- label --> B
    // A -->|label| B
    // A -.-> B, A ==> B, A --> B, A --- B
    struct Op { const wchar_t* pat; bool dashed; bool arrow; };
    static constexpr Op kOps[] = {
        {L"-.->", true, true},
        {L"==>", false, true},
        {L"-->", false, true},
        {L"---", false, false},
        {L"->", false, true},
    };

    // Check `-- label -->` or `-- label ---`
    size_t dblDash = line.find(L" -- ");
    if (dblDash != std::wstring::npos) {
        size_t arrowPos = line.find(L" --> ", dblDash + 4);
        size_t linePos = line.find(L" --- ", dblDash + 4);
        size_t endOp = std::wstring::npos;
        bool isArrow = true;
        if (arrowPos != std::wstring::npos && (linePos == std::wstring::npos || arrowPos < linePos)) {
            endOp = arrowPos;
            isArrow = true;
        } else if (linePos != std::wstring::npos) {
            endOp = linePos;
            isArrow = false;
        }
        if (endOp != std::wstring::npos) {
            outLeft = Trim(line.substr(0, dblDash));
            outLabel = Unquote(line.substr(dblDash + 4, endOp - (dblDash + 4)));
            outRight = Trim(line.substr(endOp + 5));
            outDashed = false;
            outArrow = isArrow;
            return !outLeft.empty() && !outRight.empty();
        }
    }

    // Check `-. label .->`
    size_t dotStart = line.find(L" -. ");
    if (dotStart != std::wstring::npos) {
        size_t dotEnd = line.find(L" .-> ", dotStart + 4);
        if (dotEnd != std::wstring::npos) {
            outLeft = Trim(line.substr(0, dotStart));
            outLabel = Unquote(line.substr(dotStart + 4, dotEnd - (dotStart + 4)));
            outRight = Trim(line.substr(dotEnd + 5));
            outDashed = true;
            outArrow = true;
            return !outLeft.empty() && !outRight.empty();
        }
    }

    for (const auto& op : kOps) {
        size_t pos = line.find(op.pat);
        if (pos == std::wstring::npos) continue;
        size_t opLen = wcslen(op.pat);
        outLeft = Trim(line.substr(0, pos));
        std::wstring rest = Trim(line.substr(pos + opLen));
        outLabel.clear();
        if (!rest.empty() && rest[0] == L'|') {
            size_t closePipe = rest.find(L'|', 1);
            if (closePipe != std::wstring::npos) {
                outLabel = Unquote(rest.substr(1, closePipe - 1));
                rest = Trim(rest.substr(closePipe + 1));
            }
        }
        outRight = rest;
        outDashed = op.dashed;
        outArrow = op.arrow;
        return !outLeft.empty() && !outRight.empty();
    }
    return false;
}

inline void ParseAndLayoutFlowchart(
    IDWriteFactory* dw,
    const std::vector<std::wstring>& lines,
    float maxW,
    CompiledMermaid& out) {

    out.kind = MermaidKind::Flowchart;
    std::unordered_map<std::wstring, int> byId;

    for (size_t li = 1; li < lines.size(); ++li) {
        std::wstring line = Trim(lines[li]);
        if (line.empty() || line.rfind(L"%%", 0) == 0) continue;
        if (Lower(line).rfind(L"subgraph ", 0) == 0 || Lower(line) == L"end" ||
            Lower(line).rfind(L"classdef ", 0) == 0 || Lower(line).rfind(L"style ", 0) == 0) {
            continue;
        }
        if (!line.empty() && line.back() == L';') line.pop_back();

        std::wstring left, right, label;
        bool dashed = false, arrow = true;
        if (TrySplitFlowEdge(line, left, right, label, dashed, arrow)) {
            int u = EnsureFlowNode(out.flowNodes, byId, left);
            int v = EnsureFlowNode(out.flowNodes, byId, right);
            if (u >= 0 && v >= 0) {
                out.flowEdges.push_back({u, v, label, dashed, arrow});
            }
        } else {
            EnsureFlowNode(out.flowNodes, byId, line);
        }
    }

    if (out.flowNodes.empty()) {
        out.kind = MermaidKind::Fallback;
        return;
    }

    const int N = static_cast<int>(out.flowNodes.size());
    std::vector<std::vector<int>> adj(N);
    std::vector<int> indeg(N, 0);
    for (const auto& e : out.flowEdges) {
        adj[e.from].push_back(e.to);
        ++indeg[e.to];
    }

    std::queue<int> q;
    for (int i = 0; i < N; ++i) {
        if (indeg[i] == 0) q.push(i);
    }
    if (q.empty()) q.push(0);

    std::vector<int> relaxCount(N, 0);
    while (!q.empty()) {
        int u = q.front();
        q.pop();
        for (int v : adj[u]) {
            if (out.flowNodes[v].rank < out.flowNodes[u].rank + 1 && relaxCount[v] < N) {
                out.flowNodes[v].rank = out.flowNodes[u].rank + 1;
                ++relaxCount[v];
                q.push(v);
            }
        }
    }

    // Measure each node
    for (auto& node : out.flowNodes) {
        float tw = 0.0f, th = 0.0f;
        MeasureTextBox(dw, node.label, 13.0f, 175.0f, tw, th);
        if (node.shape == FlowShape::Diamond) {
            node.w = std::clamp(tw + 44.0f, 96.0f, 210.0f);
            node.h = std::clamp(th + 34.0f, 54.0f, 110.0f);
        } else if (node.shape == FlowShape::Circle) {
            float d = std::clamp(std::max(tw, th) + 28.0f, 54.0f, 140.0f);
            node.w = d;
            node.h = d;
        } else {
            node.w = std::clamp(tw + 26.0f, 76.0f, 210.0f);
            node.h = std::clamp(th + 18.0f, 36.0f, 96.0f);
        }
    }

    int maxRank = 0;
    for (const auto& node : out.flowNodes) maxRank = std::max(maxRank, node.rank);
    std::vector<std::vector<int>> layers(static_cast<size_t>(maxRank) + 1);
    for (int i = 0; i < N; ++i) {
        layers[out.flowNodes[i].rank].push_back(i);
    }

    const float pad = 24.0f;
    bool hasEdgeLabels = false;
    for (const auto& e : out.flowEdges) {
        if (!e.label.empty()) { hasEdgeLabels = true; break; }
    }
    if (out.horizontal) {
        float colGap = hasEdgeLabels ? 96.0f : 58.0f;
        float rowGap = 28.0f;
        float curX = pad;
        float maxTotalH = 0.0f;

        std::vector<float> colH(layers.size(), 0.0f);
        for (size_t r = 0; r < layers.size(); ++r) {
            float sumH = 0.0f;
            for (size_t j = 0; j < layers[r].size(); ++j) {
                sumH += out.flowNodes[layers[r][j]].h;
                if (j > 0) sumH += rowGap;
            }
            colH[r] = sumH;
            maxTotalH = std::max(maxTotalH, sumH);
        }

        for (size_t r = 0; r < layers.size(); ++r) {
            float colW = 0.0f;
            for (int idx : layers[r]) colW = std::max(colW, out.flowNodes[idx].w);
            float curY = pad + (maxTotalH - colH[r]) * 0.5f;
            for (int idx : layers[r]) {
                out.flowNodes[idx].x = curX + (colW - out.flowNodes[idx].w) * 0.5f;
                out.flowNodes[idx].y = curY;
                curY += out.flowNodes[idx].h + rowGap;
            }
            curX += colW + colGap;
        }
        out.width = curX - colGap + pad;
        out.height = maxTotalH + pad * 2.0f;
    } else {
        float colGap = 26.0f;
        float rowGap = 44.0f;
        float curY = pad;
        float maxTotalW = 0.0f;

        std::vector<float> rowW(layers.size(), 0.0f);
        for (size_t r = 0; r < layers.size(); ++r) {
            float sumW = 0.0f;
            for (size_t j = 0; j < layers[r].size(); ++j) {
                sumW += out.flowNodes[layers[r][j]].w;
                if (j > 0) sumW += colGap;
            }
            rowW[r] = sumW;
            maxTotalW = std::max(maxTotalW, sumW);
        }

        for (size_t r = 0; r < layers.size(); ++r) {
            float rowH = 0.0f;
            for (int idx : layers[r]) rowH = std::max(rowH, out.flowNodes[idx].h);
            float curX = pad + (maxTotalW - rowW[r]) * 0.5f;
            for (int idx : layers[r]) {
                out.flowNodes[idx].x = curX;
                out.flowNodes[idx].y = curY + (rowH - out.flowNodes[idx].h) * 0.5f;
                curX += out.flowNodes[idx].w + colGap;
            }
            curY += rowH + rowGap;
        }
        out.width = maxTotalW + pad * 2.0f;
        out.height = curY - rowGap + pad;
    }

    // Scale down uniformly if wider than maxW
    if (maxW > 180.0f && out.width > maxW) {
        float scale = maxW / out.width;
        for (auto& n : out.flowNodes) {
            n.x *= scale;
            n.y *= scale;
            n.w *= scale;
            n.h *= scale;
        }
        out.width *= scale;
        out.height *= scale;
    }
}

inline void ParseAndLayoutSequence(
    IDWriteFactory* dw,
    const std::vector<std::wstring>& lines,
    float maxW,
    CompiledMermaid& out) {

    out.kind = MermaidKind::Sequence;
    std::unordered_map<std::wstring, int> byId;
    auto ensurePart = [&](const std::wstring& id, const std::wstring& label) -> int {
        auto it = byId.find(id);
        if (it != byId.end()) {
            if (!label.empty()) out.seqParts[it->second].label = label;
            return it->second;
        }
        SeqParticipant sp;
        sp.id = id;
        sp.label = label.empty() ? id : label;
        int idx = static_cast<int>(out.seqParts.size());
        byId[id] = idx;
        out.seqParts.push_back(std::move(sp));
        return idx;
    };

    for (size_t li = 1; li < lines.size(); ++li) {
        std::wstring line = Trim(lines[li]);
        if (line.empty() || line.rfind(L"%%", 0) == 0) continue;
        std::wstring low = Lower(line);
        if (low.rfind(L"participant ", 0) == 0 || low.rfind(L"actor ", 0) == 0) {
            std::wstring rest = Trim(line.substr(low.rfind(L"actor ", 0) == 0 ? 6 : 12));
            size_t asPos = Lower(rest).find(L" as ");
            if (asPos != std::wstring::npos) {
                ensurePart(Trim(rest.substr(0, asPos)), Unquote(rest.substr(asPos + 4)));
            } else {
                ensurePart(rest, rest);
            }
            continue;
        }

        static constexpr std::pair<const wchar_t*, bool> kArrows[] = {
            {L"-->>", true}, {L"->>", true}, {L"-->", true}, {L"->", false}
        };
        for (const auto& [op, isDashed] : kArrows) {
            size_t pos = line.find(op);
            if (pos == std::wstring::npos) continue;
            size_t colon = line.find(L':', pos + wcslen(op));
            std::wstring fromId = Trim(line.substr(0, pos));
            std::wstring toId = Trim(colon == std::wstring::npos
                                         ? line.substr(pos + wcslen(op))
                                         : line.substr(pos + wcslen(op), colon - (pos + wcslen(op))));
            std::wstring msg = colon == std::wstring::npos ? L"" : Trim(line.substr(colon + 1));
            int u = ensurePart(fromId, L"");
            int v = ensurePart(toId, L"");
            if (u >= 0 && v >= 0) {
                out.seqMsgs.push_back({u, v, msg, isDashed});
            }
            break;
        }
    }

    if (out.seqParts.empty()) {
        out.kind = MermaidKind::Fallback;
        return;
    }

    for (auto& p : out.seqParts) {
        float tw = 0.0f, th = 0.0f;
        MeasureTextBox(dw, p.label, 12.5f, 180.0f, tw, th);
        p.boxW = std::clamp(tw + 26.0f, 92.0f, 200.0f);
    }

    float pad = 24.0f;
    float colGap = 44.0f;
    float availW = std::max(360.0f, maxW - pad * 2.0f);
    float totalBoxesW = 0.0f;
    for (const auto& p : out.seqParts) totalBoxesW += p.boxW;
    if (out.seqParts.size() > 1) {
        float minStep = totalBoxesW + colGap * static_cast<float>(out.seqParts.size() - 1);
        float targetSpan = std::max(minStep, std::min(availW, static_cast<float>(out.seqParts.size()) * 210.0f));
        colGap = (targetSpan - totalBoxesW) / static_cast<float>(out.seqParts.size() - 1);
    }

    float curX = pad;
    for (auto& p : out.seqParts) {
        p.centerX = curX + p.boxW * 0.5f;
        curX += p.boxW + colGap;
    }
    out.width = std::max(320.0f, curX - colGap + pad + 40.0f);
    out.height = 96.0f + static_cast<float>(out.seqMsgs.size()) * 44.0f + 44.0f;
}

inline void ParseAndLayoutPie(const std::vector<std::wstring>& lines, CompiledMermaid& out) {
    out.kind = MermaidKind::Pie;
    if (!lines.empty()) {
        std::wstring first = Trim(lines[0]);
        std::wstring firstLow = Lower(first);
        if (firstLow.rfind(L"pie", 0) == 0) {
            std::wstring rest = Trim(first.substr(3));
            std::wstring restLow = Lower(rest);
            if (restLow.rfind(L"showdata", 0) == 0) {
                rest = Trim(rest.substr(8));
                restLow = Lower(rest);
            }
            if (restLow.rfind(L"title ", 0) == 0) {
                out.pieTitle = Unquote(rest.substr(6));
            }
        }
    }
    for (size_t li = 1; li < lines.size(); ++li) {
        std::wstring line = Trim(lines[li]);
        if (line.empty()) continue;
        if (Lower(line).rfind(L"title ", 0) == 0) {
            out.pieTitle = Unquote(line.substr(6));
            continue;
        }
        size_t colon = line.find(L':');
        if (colon != std::wstring::npos) {
            std::wstring label = Unquote(line.substr(0, colon));
            double val = wcstod(Trim(line.substr(colon + 1)).c_str(), nullptr);
            if (!label.empty() && val > 0.0) {
                out.pieSlices.push_back({label, val});
            }
        }
    }
    if (out.pieSlices.empty()) {
        out.kind = MermaidKind::Fallback;
        return;
    }
    out.width = 500.0f;
    out.height = out.pieTitle.empty() ? 220.0f : 246.0f;
}

inline void DrawArrowHead(
    ID2D1Factory* factory,
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    D2D1_POINT_2F tip,
    float angleRad,
    float size = 8.5f) {

    float a1 = angleRad + 2.68f;
    float a2 = angleRad - 2.68f;
    D2D1_POINT_2F p1 = D2D1::Point2F(tip.x + std::cos(a1) * size, tip.y + std::sin(a1) * size);
    D2D1_POINT_2F p2 = D2D1::Point2F(tip.x + std::cos(a2) * size, tip.y + std::sin(a2) * size);

    ID2D1PathGeometry* geo = nullptr;
    if (SUCCEEDED(factory->CreatePathGeometry(&geo)) && geo) {
        ID2D1GeometrySink* sink = nullptr;
        if (SUCCEEDED(geo->Open(&sink)) && sink) {
            sink->BeginFigure(tip, D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLine(p1);
            sink->AddLine(p2);
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            sink->Release();
        }
        rt->FillGeometry(geo, brush);
        geo->Release();
    }
}

inline void DrawCenteredText(
    IDWriteFactory* dw,
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const std::wstring& text,
    D2D1_RECT_F rect,
    float fontSize) {

    if (text.empty()) return;
    IDWriteTextFormat* fmt = nullptr;
    dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                         DWRITE_FONT_STRETCH_NORMAL, fontSize, L"vi-VN", &fmt);
    if (!fmt) return;
    fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    rt->DrawText(text.c_str(), static_cast<UINT32>(text.size()), fmt, rect, brush);
    fmt->Release();
}

} // namespace mermaid_detail

inline CompiledMermaid BuildMermaidDiagram(IDWriteFactory* dw, const std::wstring& src, float maxWidth) {
    CompiledMermaid out;
    out.rawSource = src;

    std::vector<std::wstring> lines;
    std::wstringstream wss(src);
    std::wstring line;
    while (std::getline(wss, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        lines.push_back(line);
    }
    while (!lines.empty() && mermaid_detail::Trim(lines.front()).empty()) {
        lines.erase(lines.begin());
    }
    if (lines.empty()) {
        out.kind = MermaidKind::Fallback;
        return out;
    }

    std::wstring first = mermaid_detail::Lower(mermaid_detail::Trim(lines[0]));
    if (first.rfind(L"flowchart", 0) == 0 || first.rfind(L"graph", 0) == 0) {
        out.horizontal = (first.find(L" lr") != std::wstring::npos || first.find(L" rl") != std::wstring::npos);
        mermaid_detail::ParseAndLayoutFlowchart(dw, lines, maxWidth, out);
    } else if (first.rfind(L"sequencediagram", 0) == 0) {
        mermaid_detail::ParseAndLayoutSequence(dw, lines, maxWidth, out);
    } else if (first.rfind(L"pie", 0) == 0) {
        mermaid_detail::ParseAndLayoutPie(lines, out);
    } else {
        out.kind = MermaidKind::Fallback;
    }

    if (out.kind == MermaidKind::Fallback) {
        float tw = 0.0f, th = 0.0f;
        mermaid_detail::MeasureTextBox(dw, src, 12.5f, std::max(240.0f, maxWidth - 32.0f), tw, th);
        out.width = maxWidth;
        out.height = std::max(80.0f, th + 54.0f);
    }
    return out;
}

inline void DrawMermaidDiagram(
    ID2D1Factory* factory,
    IDWriteFactory* dw,
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    ID2D1StrokeStyle* dashedStroke,
    const CompiledMermaid& m,
    const MermaidTheme& theme,
    float boxX,
    float boxY,
    float boxW) {

    D2D1_ROUNDED_RECT card = D2D1::RoundedRect(
        D2D1::RectF(boxX, boxY, boxX + boxW, boxY + m.height), 8.0f, 8.0f);
    brush->SetColor(theme.cardBg);
    rt->FillRoundedRectangle(card, brush);
    brush->SetColor(theme.cardBorder);
    rt->DrawRoundedRectangle(card, brush, 1.0f);

    if (m.kind == MermaidKind::Fallback) {
        brush->SetColor(theme.mutedColor);
        IDWriteTextFormat* hdrFmt = nullptr;
        dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                             DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"vi-VN", &hdrFmt);
        if (hdrFmt) {
            std::wstring tag = L"mermaid (chế độ mã nguồn)";
            rt->DrawText(tag.c_str(), static_cast<UINT32>(tag.size()), hdrFmt,
                         D2D1::RectF(boxX + 14.0f, boxY + 10.0f, boxX + boxW - 14.0f, boxY + 28.0f), brush);
            hdrFmt->Release();
        }
        brush->SetColor(theme.textColor);
        IDWriteTextFormat* codeFmt = nullptr;
        dw->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                             DWRITE_FONT_STRETCH_NORMAL, 12.5f, L"en-US", &codeFmt);
        if (codeFmt) {
            rt->DrawText(m.rawSource.c_str(), static_cast<UINT32>(m.rawSource.size()), codeFmt,
                         D2D1::RectF(boxX + 14.0f, boxY + 34.0f, boxX + boxW - 14.0f, boxY + m.height - 12.0f), brush);
            codeFmt->Release();
        }
        return;
    }

    float ox = boxX + std::max(0.0f, (boxW - m.width) * 0.5f);
    float oy = boxY;

    if (m.kind == MermaidKind::Flowchart) {
        const size_t nNodes = m.flowNodes.size();
        std::vector<int> inDeg(nNodes, 0), outDeg(nNodes, 0);
        for (const auto& e : m.flowEdges) {
            if (e.from >= 0 && static_cast<size_t>(e.from) < nNodes) ++outDeg[e.from];
            if (e.to >= 0 && static_cast<size_t>(e.to) < nNodes) ++inDeg[e.to];
        }

        // Draw crisp orthogonal step-routed polyline with gently rounded corners
        auto drawOrthoPolyline = [&](const std::vector<D2D1_POINT_2F>& pts, bool dashed) {
            if (pts.size() < 2) return;
            ID2D1PathGeometry* geo = nullptr;
            if (SUCCEEDED(factory->CreatePathGeometry(&geo)) && geo) {
                ID2D1GeometrySink* sink = nullptr;
                if (SUCCEEDED(geo->Open(&sink)) && sink) {
                    sink->BeginFigure(pts.front(), D2D1_FIGURE_BEGIN_HOLLOW);
                    for (size_t i = 1; i + 1 < pts.size(); ++i) {
                        D2D1_POINT_2F prev = pts[i - 1];
                        D2D1_POINT_2F cur = pts[i];
                        D2D1_POINT_2F next = pts[i + 1];
                        float dx1 = cur.x - prev.x, dy1 = cur.y - prev.y;
                        float dx2 = next.x - cur.x, dy2 = next.y - cur.y;
                        float len1 = std::hypot(dx1, dy1);
                        float len2 = std::hypot(dx2, dy2);
                        float rad = std::min({6.0f, len1 * 0.45f, len2 * 0.45f});
                        if (rad > 0.8f && len1 > 0.01f && len2 > 0.01f) {
                            D2D1_POINT_2F pIn = D2D1::Point2F(cur.x - (dx1 / len1) * rad, cur.y - (dy1 / len1) * rad);
                            D2D1_POINT_2F pOut = D2D1::Point2F(cur.x + (dx2 / len2) * rad, cur.y + (dy2 / len2) * rad);
                            sink->AddLine(pIn);
                            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(cur, pOut));
                        } else {
                            sink->AddLine(cur);
                        }
                    }
                    sink->AddLine(pts.back());
                    sink->EndFigure(D2D1_FIGURE_END_OPEN);
                    sink->Close();
                    sink->Release();
                }
                rt->DrawGeometry(geo, brush, 1.55f, dashed ? dashedStroke : nullptr);
                geo->Release();
            }
        };

        // Draw edges first
        for (const auto& e : m.flowEdges) {
            const FlowNode& a = m.flowNodes[e.from];
            const FlowNode& b = m.flowNodes[e.to];
            float ax = ox + a.x + a.w * 0.5f;
            float ay = oy + a.y + a.h * 0.5f;
            float bx = ox + b.x + b.w * 0.5f;
            float by = oy + b.y + b.h * 0.5f;

            std::vector<D2D1_POINT_2F> pts;
            D2D1_POINT_2F labelPos = D2D1::Point2F((ax + bx) * 0.5f, (ay + by) * 0.5f);
            float arrowAng = 0.0f;

            if (m.horizontal) {
                if (bx > ax + 4.0f) {
                    D2D1_POINT_2F p1 = D2D1::Point2F(ox + a.x + a.w, ay);
                    D2D1_POINT_2F p2 = D2D1::Point2F(ox + b.x, by);
                    arrowAng = 0.0f;
                    if (std::fabs(p2.y - p1.y) < 2.0f) {
                        pts = {p1, p2};
                        labelPos = D2D1::Point2F((p1.x + p2.x) * 0.5f, p1.y);
                    } else {
                        float dx = p2.x - p1.x;
                        float elbowX = (p1.x + p2.x) * 0.5f;
                        bool branchMode = (!e.label.empty() || outDeg[e.from] > 1);
                        if (branchMode) {
                            elbowX = p1.x + std::clamp(dx * 0.24f, 16.0f, 28.0f);
                            labelPos = D2D1::Point2F(elbowX + (p2.x - elbowX) * 0.44f, p2.y);
                        } else if (inDeg[e.to] > 1) {
                            elbowX = p2.x - std::clamp(dx * 0.26f, 16.0f, 26.0f);
                        }
                        pts = {p1, D2D1::Point2F(elbowX, p1.y), D2D1::Point2F(elbowX, p2.y), p2};
                    }
                } else {
                    D2D1_POINT_2F p1 = D2D1::Point2F(ax, oy + a.y + a.h);
                    D2D1_POINT_2F p2 = D2D1::Point2F(bx, oy + b.y + b.h);
                    float loopY = std::max(p1.y, p2.y) + 22.0f;
                    pts = {p1, D2D1::Point2F(p1.x, loopY), D2D1::Point2F(p2.x, loopY), p2};
                    labelPos = D2D1::Point2F((p1.x + p2.x) * 0.5f, loopY);
                    arrowAng = -1.5707963f;
                }
            } else {
                if (by > ay + 4.0f) {
                    D2D1_POINT_2F p1 = D2D1::Point2F(ax, oy + a.y + a.h);
                    D2D1_POINT_2F p2 = D2D1::Point2F(bx, oy + b.y);
                    arrowAng = 1.5707963f;
                    if (std::fabs(p2.x - p1.x) < 2.0f) {
                        pts = {p1, p2};
                        labelPos = D2D1::Point2F(p1.x, (p1.y + p2.y) * 0.5f);
                    } else {
                        float dy = p2.y - p1.y;
                        float elbowY = (p1.y + p2.y) * 0.5f;
                        bool branchMode = (!e.label.empty() || outDeg[e.from] > 1);
                        if (branchMode) {
                            elbowY = p1.y + std::clamp(dy * 0.28f, 14.0f, 24.0f);
                            labelPos = D2D1::Point2F(p2.x, elbowY + (p2.y - elbowY) * 0.45f);
                        } else if (inDeg[e.to] > 1) {
                            elbowY = p2.y - std::clamp(dy * 0.28f, 14.0f, 24.0f);
                        }
                        pts = {p1, D2D1::Point2F(p1.x, elbowY), D2D1::Point2F(p2.x, elbowY), p2};
                    }
                } else {
                    D2D1_POINT_2F p1 = D2D1::Point2F(ox + a.x + a.w, ay);
                    D2D1_POINT_2F p2 = D2D1::Point2F(ox + b.x + b.w, by);
                    float loopX = std::max(p1.x, p2.x) + 22.0f;
                    pts = {p1, D2D1::Point2F(loopX, p1.y), D2D1::Point2F(loopX, p2.y), p2};
                    labelPos = D2D1::Point2F(loopX, (p1.y + p2.y) * 0.5f);
                    arrowAng = 3.1415926f;
                }
            }

            brush->SetColor(theme.edgeColor);
            drawOrthoPolyline(pts, e.dashed);
            if (e.arrow && !pts.empty()) {
                mermaid_detail::DrawArrowHead(factory, rt, brush, pts.back(), arrowAng, 8.0f);
            }

            if (!e.label.empty()) {
                float lw = 0.0f, lh = 0.0f;
                mermaid_detail::MeasureTextBox(dw, e.label, 11.0f, 160.0f, lw, lh);
                D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(
                    D2D1::RectF(labelPos.x - lw * 0.5f - 7.0f, labelPos.y - lh * 0.5f - 3.0f,
                                labelPos.x + lw * 0.5f + 7.0f, labelPos.y + lh * 0.5f + 3.0f),
                    4.0f, 4.0f);
                brush->SetColor(theme.labelBg);
                rt->FillRoundedRectangle(pill, brush);
                brush->SetColor(theme.cardBorder);
                rt->DrawRoundedRectangle(pill, brush, 0.9f);
                brush->SetColor(theme.textColor);
                mermaid_detail::DrawCenteredText(dw, rt, brush, e.label, pill.rect, 11.0f);
            }
        }

        // Draw nodes
        for (const auto& n : m.flowNodes) {
            D2D1_RECT_F r = D2D1::RectF(ox + n.x, oy + n.y, ox + n.x + n.w, oy + n.y + n.h);
            if (n.shape == FlowShape::Diamond) {
                float cx = (r.left + r.right) * 0.5f;
                float cy = (r.top + r.bottom) * 0.5f;
                ID2D1PathGeometry* geo = nullptr;
                if (SUCCEEDED(factory->CreatePathGeometry(&geo)) && geo) {
                    ID2D1GeometrySink* sink = nullptr;
                    if (SUCCEEDED(geo->Open(&sink)) && sink) {
                        sink->BeginFigure(D2D1::Point2F(cx, r.top), D2D1_FIGURE_BEGIN_FILLED);
                        sink->AddLine(D2D1::Point2F(r.right, cy));
                        sink->AddLine(D2D1::Point2F(cx, r.bottom));
                        sink->AddLine(D2D1::Point2F(r.left, cy));
                        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                        sink->Close();
                        sink->Release();
                    }
                    brush->SetColor(theme.diamondBg);
                    rt->FillGeometry(geo, brush);
                    brush->SetColor(theme.nodeBorder);
                    rt->DrawGeometry(geo, brush, 1.5f);
                    geo->Release();
                }
            } else if (n.shape == FlowShape::Circle) {
                D2D1_ELLIPSE el = D2D1::Ellipse(
                    D2D1::Point2F((r.left + r.right) * 0.5f, (r.top + r.bottom) * 0.5f),
                    n.w * 0.5f, n.h * 0.5f);
                brush->SetColor(theme.nodeBg);
                rt->FillEllipse(el, brush);
                brush->SetColor(theme.nodeBorder);
                rt->DrawEllipse(el, brush, 1.5f);
            } else {
                float rad = (n.shape == FlowShape::Rounded) ? (n.h * 0.45f) : 6.0f;
                D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(r, rad, rad);
                brush->SetColor(theme.nodeBg);
                rt->FillRoundedRectangle(rr, brush);
                brush->SetColor(theme.nodeBorder);
                rt->DrawRoundedRectangle(rr, brush, 1.5f);
            }
            brush->SetColor(theme.textColor);
            mermaid_detail::DrawCenteredText(dw, rt, brush, n.label,
                D2D1::RectF(r.left + 6.0f, r.top + 4.0f, r.right - 6.0f, r.bottom - 4.0f), 12.5f);
        }
        return;
    }

    if (m.kind == MermaidKind::Sequence) {
        float topY = oy + 16.0f;
        float boxH = 34.0f;
        float botY = oy + m.height - 50.0f;

        // Lifelines
        brush->SetColor(theme.cardBorder);
        for (const auto& p : m.seqParts) {
            float cx = ox + p.centerX;
            rt->DrawLine(D2D1::Point2F(cx, topY + boxH), D2D1::Point2F(cx, botY), brush, 1.2f, dashedStroke);
        }

        // Participant boxes (top and bottom)
        for (const auto& p : m.seqParts) {
            float cx = ox + p.centerX;
            for (float py : {topY, botY}) {
                D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(
                    D2D1::RectF(cx - p.boxW * 0.5f, py, cx + p.boxW * 0.5f, py + boxH), 6.0f, 6.0f);
                brush->SetColor(theme.nodeBg);
                rt->FillRoundedRectangle(rr, brush);
                brush->SetColor(theme.nodeBorder);
                rt->DrawRoundedRectangle(rr, brush, 1.4f);
                brush->SetColor(theme.textColor);
                mermaid_detail::DrawCenteredText(dw, rt, brush, p.label, rr.rect, 12.0f);
            }
        }

        // Messages
        float msgY = topY + boxH + 34.0f;
        for (const auto& msg : m.seqMsgs) {
            float x1 = ox + m.seqParts[msg.from].centerX;
            float x2 = ox + m.seqParts[msg.to].centerX;
            ID2D1StrokeStyle* st = msg.dashed ? dashedStroke : nullptr;

            if (msg.from == msg.to) {
                float loopW = 34.0f;
                float loopH = 22.0f;
                brush->SetColor(theme.edgeColor);
                rt->DrawLine(D2D1::Point2F(x1, msgY - 6.0f), D2D1::Point2F(x1 + loopW, msgY - 6.0f), brush, 1.5f, st);
                rt->DrawLine(D2D1::Point2F(x1 + loopW, msgY - 6.0f), D2D1::Point2F(x1 + loopW, msgY - 6.0f + loopH), brush, 1.5f, st);
                rt->DrawLine(D2D1::Point2F(x1 + loopW, msgY - 6.0f + loopH), D2D1::Point2F(x1, msgY - 6.0f + loopH), brush, 1.5f, st);
                mermaid_detail::DrawArrowHead(factory, rt, brush, D2D1::Point2F(x1, msgY - 6.0f + loopH), 3.1415926f, 7.5f);

                brush->SetColor(theme.textColor);
                IDWriteTextFormat* fmt = nullptr;
                dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                     DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"vi-VN", &fmt);
                if (fmt) {
                    rt->DrawText(msg.label.c_str(), static_cast<UINT32>(msg.label.size()), fmt,
                                 D2D1::RectF(x1 + loopW + 6.0f, msgY - 8.0f, boxX + boxW - 10.0f, msgY + 20.0f), brush);
                    fmt->Release();
                }
            } else {
                brush->SetColor(theme.edgeColor);
                rt->DrawLine(D2D1::Point2F(x1, msgY), D2D1::Point2F(x2, msgY), brush, 1.6f, st);
                float ang = (x2 >= x1) ? 0.0f : 3.1415926f;
                mermaid_detail::DrawArrowHead(factory, rt, brush, D2D1::Point2F(x2, msgY), ang, 8.0f);

                float left = std::min(x1, x2) + 8.0f;
                float right = std::max(x1, x2) - 8.0f;
                brush->SetColor(theme.textColor);
                mermaid_detail::DrawCenteredText(dw, rt, brush, msg.label,
                    D2D1::RectF(left, msgY - 22.0f, right, msgY - 2.0f), 11.5f);
            }
            msgY += 44.0f;
        }
        return;
    }

    if (m.kind == MermaidKind::Pie) {
        static constexpr D2D1_COLOR_F kPieColors[] = {
            {0.23f, 0.53f, 0.96f, 1.0f}, // blue
            {0.13f, 0.72f, 0.48f, 1.0f}, // emerald
            {0.93f, 0.69f, 0.17f, 1.0f}, // amber
            {0.62f, 0.46f, 0.92f, 1.0f}, // violet
            {0.89f, 0.28f, 0.34f, 1.0f}, // rose
            {0.15f, 0.67f, 0.78f, 1.0f}, // cyan
        };
        double sum = 0.0;
        for (const auto& sl : m.pieSlices) sum += sl.value;
        if (sum <= 0.0) return;

        bool hasTitle = !m.pieTitle.empty();
        float cx = ox + 124.0f;
        float cy = oy + (hasTitle ? 132.0f : 112.0f);
        float r = 78.0f;
        if (hasTitle) {
            brush->SetColor(theme.textColor);
            IDWriteTextFormat* titleFmt = nullptr;
            dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                                 DWRITE_FONT_STRETCH_NORMAL, 14.0f, L"vi-VN", &titleFmt);
            if (titleFmt) {
                titleFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                titleFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                rt->DrawText(m.pieTitle.c_str(), static_cast<UINT32>(m.pieTitle.size()), titleFmt,
                             D2D1::RectF(boxX + 12.0f, oy + 12.0f, boxX + boxW - 12.0f, oy + 38.0f), brush);
                titleFmt->Release();
            }
        }

        // 1. Draw all slices + subtle border + in-slice percentage labels
        double angle = -1.57079632679;
        for (size_t i = 0; i < m.pieSlices.size(); ++i) {
            double sweep = (m.pieSlices[i].value / sum) * 6.28318530718;
            double endAng = angle + sweep;
            double midAng = angle + sweep * 0.5;
            D2D1_POINT_2F pStart = D2D1::Point2F(cx + static_cast<float>(std::cos(angle)) * r,
                                                cy + static_cast<float>(std::sin(angle)) * r);
            D2D1_POINT_2F pEnd = D2D1::Point2F(cx + static_cast<float>(std::cos(endAng)) * r,
                                              cy + static_cast<float>(std::sin(endAng)) * r);

            const D2D1_COLOR_F col = kPieColors[i % 6];
            ID2D1PathGeometry* geo = nullptr;
            if (SUCCEEDED(factory->CreatePathGeometry(&geo)) && geo) {
                ID2D1GeometrySink* sink = nullptr;
                if (SUCCEEDED(geo->Open(&sink)) && sink) {
                    sink->BeginFigure(D2D1::Point2F(cx, cy), D2D1_FIGURE_BEGIN_FILLED);
                    sink->AddLine(pStart);
                    sink->AddArc(D2D1::ArcSegment(
                        pEnd,
                        D2D1::SizeF(r, r),
                        0.0f,
                        D2D1_SWEEP_DIRECTION_CLOCKWISE,
                        (sweep > 3.14159265) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sink->Close();
                    sink->Release();
                }
                brush->SetColor(col);
                rt->FillGeometry(geo, brush);
                brush->SetColor(theme.cardBg);
                rt->DrawGeometry(geo, brush, 1.4f);
                geo->Release();
            }

            // Percentage inside slice
            double pct = (m.pieSlices[i].value / sum) * 100.0;
            if (pct >= 4.0) {
                float lblR = (pct < 12.0) ? (r * 0.68f) : (r * 0.58f);
                float tx = cx + static_cast<float>(std::cos(midAng)) * lblR;
                float ty = cy + static_cast<float>(std::sin(midAng)) * lblR;
                wchar_t pctBuf[32];
                if (std::fabs(pct - std::round(pct)) < 0.05) {
                    swprintf(pctBuf, 32, L"%.0f%%", std::round(pct));
                } else {
                    swprintf(pctBuf, 32, L"%.1f%%", pct);
                }
                // Contrast-aware dark/light text inside colored slice
                float luma = 0.299f * col.r + 0.587f * col.g + 0.114f * col.b;
                brush->SetColor(luma > 0.52f ? D2D1::ColorF(0.08f, 0.09f, 0.11f, 1.0f)
                                             : D2D1::ColorF(0.98f, 0.99f, 1.00f, 1.0f));
                IDWriteTextFormat* pctFmt = nullptr;
                dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
                                     DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"vi-VN", &pctFmt);
                if (pctFmt) {
                    pctFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                    pctFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    rt->DrawText(pctBuf, static_cast<UINT32>(wcslen(pctBuf)), pctFmt,
                                 D2D1::RectF(tx - 26.0f, ty - 11.0f, tx + 26.0f, ty + 11.0f), brush);
                    pctFmt->Release();
                }
            }

            // Legend item centered vertically beside the pie
            float legTotalH = static_cast<float>(m.pieSlices.size()) * 25.0f;
            float legStartY = cy - legTotalH * 0.5f + 4.0f;
            float ly = legStartY + static_cast<float>(i) * 25.0f;
            D2D1_ROUNDED_RECT swatch = D2D1::RoundedRect(
                D2D1::RectF(ox + 240.0f, ly + 1.0f, ox + 254.0f, ly + 15.0f), 3.5f, 3.5f);
            brush->SetColor(col);
            rt->FillRoundedRectangle(swatch, brush);
            brush->SetColor(theme.textColor);
            IDWriteTextFormat* fmt = nullptr;
            dw->CreateTextFormat(L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                                 DWRITE_FONT_STRETCH_NORMAL, 12.5f, L"vi-VN", &fmt);
            if (fmt) {
                rt->DrawText(m.pieSlices[i].label.c_str(), static_cast<UINT32>(m.pieSlices[i].label.size()), fmt,
                             D2D1::RectF(ox + 263.0f, ly - 1.0f, ox + m.width - 8.0f, ly + 19.0f), brush);
                fmt->Release();
            }
            angle = endAng;
        }
    }
}

} // namespace xm

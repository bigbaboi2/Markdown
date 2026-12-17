#pragma once

#include <d2d1.h>
#include <dwrite.h>

#include <algorithm>
#include <cmath>
#include <cwctype>
#include <memory>
#include <string>
#include <vector>

namespace xm {

enum class MathNodeKind {
    Row,
    Atom,
    Frac,
    Sqrt,
    SupSub,
    BigOp,
    Space,
};

struct MathNode {
    MathNodeKind kind = MathNodeKind::Row;
    std::wstring text;
    bool italic = false;
    bool bold = false;
    float spaceEm = 0.0f;

    std::vector<std::unique_ptr<MathNode>> children;
    std::unique_ptr<MathNode> num;
    std::unique_ptr<MathNode> den;
    std::unique_ptr<MathNode> base;
    std::unique_ptr<MathNode> sub;
    std::unique_ptr<MathNode> sup;
};

struct MathLayoutBox {
    const MathNode* node = nullptr;
    float width = 0.0f;
    float ascent = 0.0f;
    float descent = 0.0f;
    float fontSize = 18.0f;
    float x = 0.0f; // relative to parent
    float y = 0.0f; // baseline offset relative to parent's baseline

    IDWriteTextLayout* textLayout = nullptr;
    std::vector<MathLayoutBox> children;
    std::unique_ptr<MathLayoutBox> num;
    std::unique_ptr<MathLayoutBox> den;
    std::unique_ptr<MathLayoutBox> base;
    std::unique_ptr<MathLayoutBox> sub;
    std::unique_ptr<MathLayoutBox> sup;

    MathLayoutBox() = default;
    MathLayoutBox(MathLayoutBox&& o) noexcept { *this = std::move(o); }
    MathLayoutBox& operator=(MathLayoutBox&& o) noexcept {
        if (this != &o) {
            ReleaseLayouts();
            node = o.node;
            width = o.width;
            ascent = o.ascent;
            descent = o.descent;
            fontSize = o.fontSize;
            x = o.x;
            y = o.y;
            textLayout = o.textLayout;
            o.textLayout = nullptr;
            children = std::move(o.children);
            num = std::move(o.num);
            den = std::move(o.den);
            base = std::move(o.base);
            sub = std::move(o.sub);
            sup = std::move(o.sup);
        }
        return *this;
    }
    MathLayoutBox(const MathLayoutBox&) = delete;
    MathLayoutBox& operator=(const MathLayoutBox&) = delete;
    ~MathLayoutBox() { ReleaseLayouts(); }

    void ReleaseLayouts() {
        if (textLayout) {
            textLayout->Release();
            textLayout = nullptr;
        }
        children.clear();
        num.reset();
        den.reset();
        base.reset();
        sub.reset();
        sup.reset();
    }

    float Height() const { return ascent + descent; }
};

namespace math_detail {

inline std::wstring LookupLatexSymbol(const std::wstring& cmd) {
    static const std::pair<const wchar_t*, const wchar_t*> kSyms[] = {
        {L"alpha", L"\u03B1"}, {L"beta", L"\u03B2"}, {L"gamma", L"\u03B3"}, {L"delta", L"\u03B4"},
        {L"epsilon", L"\u03B5"}, {L"varepsilon", L"\u03B5"}, {L"zeta", L"\u03B6"}, {L"eta", L"\u03B7"},
        {L"theta", L"\u03B8"}, {L"vartheta", L"\u03D1"}, {L"iota", L"\u03B9"}, {L"kappa", L"\u03BA"},
        {L"lambda", L"\u03BB"}, {L"mu", L"\u03BC"}, {L"nu", L"\u03BD"}, {L"xi", L"\u03BE"},
        {L"pi", L"\u03C0"}, {L"rho", L"\u03C1"}, {L"sigma", L"\u03C3"}, {L"tau", L"\u03C4"},
        {L"upsilon", L"\u03C5"}, {L"phi", L"\u03C6"}, {L"varphi", L"\u03C6"}, {L"chi", L"\u03C7"},
        {L"psi", L"\u03C8"}, {L"omega", L"\u03C9"},
        {L"Gamma", L"\u0393"}, {L"Delta", L"\u0394"}, {L"Theta", L"\u0398"}, {L"Lambda", L"\u039B"},
        {L"Xi", L"\u039E"}, {L"Pi", L"\u03A0"}, {L"Sigma", L"\u03A3"}, {L"Phi", L"\u03A6"},
        {L"Psi", L"\u03A8"}, {L"Omega", L"\u03A9"},
        {L"pm", L"\u00B1"}, {L"mp", L"\u2213"}, {L"times", L"\u00D7"}, {L"div", L"\u00F7"},
        {L"cdot", L"\u00B7"}, {L"ast", L"*"}, {L"star", L"\u22C6"}, {L"circ", L"\u2218"},
        {L"leq", L"\u2264"}, {L"le", L"\u2264"}, {L"geq", L"\u2265"}, {L"ge", L"\u2265"},
        {L"neq", L"\u2260"}, {L"ne", L"\u2260"}, {L"approx", L"\u2248"}, {L"equiv", L"\u2261"},
        {L"sim", L"~"}, {L"propto", L"\u221D"}, {L"infty", L"\u221E"}, {L"partial", L"\u2202"},
        {L"nabla", L"\u2207"}, {L"to", L"\u2192"}, {L"rightarrow", L"\u2192"},
        {L"leftarrow", L"\u2190"}, {L"leftrightarrow", L"\u2194"},
        {L"Rightarrow", L"\u21D2"}, {L"Leftarrow", L"\u21D0"}, {L"Leftrightarrow", L"\u21D4"},
        {L"forall", L"\u2200"}, {L"exists", L"\u2203"}, {L"in", L"\u2208"}, {L"notin", L"\u2209"},
        {L"subset", L"\u2282"}, {L"subseteq", L"\u2286"}, {L"cup", L"\u222A"}, {L"cap", L"\u2229"},
        {L"emptyset", L"\u2205"}, {L"angle", L"\u2220"}, {L"perp", L"\u22A5"},
        {L"ldots", L"\u2026"}, {L"cdots", L"\u22EF"}, {L"vdots", L"\u22EE"},
        {L"sin", L"sin"}, {L"cos", L"cos"}, {L"tan", L"tan"}, {L"log", L"log"},
        {L"ln", L"ln"}, {L"exp", L"exp"}, {L"max", L"max"}, {L"min", L"min"},
        {L"det", L"det"}, {L"dim", L"dim"}, {L"mod", L"mod"},
        {L"{", L"{"}, {L"}", L"}"}, {L"%", L"%"}, {L"&", L"&"}, {L"#", L"#"}, {L"_", L"_"},
        {L"|", L"\u2016"},
    };
    for (const auto& [k, v] : kSyms) {
        if (cmd == k) return v;
    }
    return {};
}

class Parser {
public:
    explicit Parser(const std::wstring& src) : s_(src), pos_(0) {}

    std::unique_ptr<MathNode> ParseRoot() {
        return ParseRow(L'\0');
    }

private:
    const std::wstring& s_;
    size_t pos_;

    void SkipSpaces() {
        while (pos_ < s_.size() && std::iswspace(s_[pos_])) ++pos_;
    }

    std::wstring ReadCommandName() {
        if (pos_ >= s_.size()) return {};
        if (!std::iswalpha(s_[pos_])) {
            return std::wstring(1, s_[pos_++]);
        }
        size_t start = pos_;
        while (pos_ < s_.size() && std::iswalpha(s_[pos_])) ++pos_;
        return s_.substr(start, pos_ - start);
    }

    std::wstring ReadBracedRaw() {
        SkipSpaces();
        if (pos_ >= s_.size() || s_[pos_] != L'{') return {};
        ++pos_;
        int depth = 1;
        size_t start = pos_;
        while (pos_ < s_.size() && depth > 0) {
            if (s_[pos_] == L'\\' && pos_ + 1 < s_.size()) {
                pos_ += 2;
                continue;
            }
            if (s_[pos_] == L'{') ++depth;
            else if (s_[pos_] == L'}') --depth;
            ++pos_;
        }
        size_t end = (depth == 0) ? (pos_ - 1) : pos_;
        return s_.substr(start, end - start);
    }

    std::unique_ptr<MathNode> MakeAtom(const std::wstring& txt, bool italic = false, bool bold = false) {
        auto n = std::make_unique<MathNode>();
        n->kind = MathNodeKind::Atom;
        n->text = txt;
        n->italic = italic;
        n->bold = bold;
        return n;
    }

    std::unique_ptr<MathNode> ParseGroupOrAtom() {
        SkipSpaces();
        if (pos_ >= s_.size()) return MakeAtom(L"");
        if (s_[pos_] == L'{') {
            ++pos_;
            return ParseRow(L'}');
        }
        return ParsePrimary();
    }

    std::unique_ptr<MathNode> ParsePrimary() {
        SkipSpaces();
        if (pos_ >= s_.size()) return MakeAtom(L"");

        wchar_t ch = s_[pos_];
        if (ch == L'{') {
            ++pos_;
            return ParseRow(L'}');
        }
        if (ch == L'\\') {
            ++pos_;
            std::wstring cmd = ReadCommandName();

            if (cmd == L"," || cmd == L":") {
                auto sp = std::make_unique<MathNode>();
                sp->kind = MathNodeKind::Space;
                sp->spaceEm = 0.22f;
                return sp;
            }
            if (cmd == L";" || cmd == L" ") {
                auto sp = std::make_unique<MathNode>();
                sp->kind = MathNodeKind::Space;
                sp->spaceEm = 0.35f;
                return sp;
            }
            if (cmd == L"quad") {
                auto sp = std::make_unique<MathNode>();
                sp->kind = MathNodeKind::Space;
                sp->spaceEm = 1.0f;
                return sp;
            }
            if (cmd == L"qquad") {
                auto sp = std::make_unique<MathNode>();
                sp->kind = MathNodeKind::Space;
                sp->spaceEm = 2.0f;
                return sp;
            }
            if (cmd == L"left" || cmd == L"right") {
                SkipSpaces();
                if (pos_ < s_.size()) {
                    wchar_t delim = s_[pos_++];
                    if (delim == L'.') return MakeAtom(L"");
                    if (delim == L'\\' && pos_ < s_.size()) {
                        std::wstring dcmd = ReadCommandName();
                        std::wstring sym = LookupLatexSymbol(dcmd);
                        return MakeAtom(sym.empty() ? dcmd : sym);
                    }
                    return MakeAtom(std::wstring(1, delim));
                }
                return MakeAtom(L"");
            }
            if (cmd == L"frac" || cmd == L"dfrac" || cmd == L"tfrac") {
                auto fr = std::make_unique<MathNode>();
                fr->kind = MathNodeKind::Frac;
                fr->num = ParseGroupOrAtom();
                fr->den = ParseGroupOrAtom();
                return fr;
            }
            if (cmd == L"sqrt") {
                auto sq = std::make_unique<MathNode>();
                sq->kind = MathNodeKind::Sqrt;
                SkipSpaces();
                if (pos_ < s_.size() && s_[pos_] == L'[') {
                    ++pos_;
                    sq->sup = ParseRow(L']');
                }
                sq->base = ParseGroupOrAtom();
                return sq;
            }
            if (cmd == L"sum" || cmd == L"prod" || cmd == L"int" || cmd == L"oint" || cmd == L"lim") {
                auto op = std::make_unique<MathNode>();
                op->kind = MathNodeKind::BigOp;
                if (cmd == L"sum") op->text = L"\u2211";
                else if (cmd == L"prod") op->text = L"\u220F";
                else if (cmd == L"int") op->text = L"\u222B";
                else if (cmd == L"oint") op->text = L"\u222E";
                else op->text = L"lim";
                return op;
            }
            if (cmd == L"text" || cmd == L"textrm" || cmd == L"mathrm" || cmd == L"operatorname") {
                return MakeAtom(ReadBracedRaw(), false, false);
            }
            if (cmd == L"mathbf" || cmd == L"boldsymbol") {
                return MakeAtom(ReadBracedRaw(), false, true);
            }
            if (cmd == L"mathbb") {
                std::wstring raw = ReadBracedRaw();
                if (raw == L"R") return MakeAtom(L"\u211D");
                if (raw == L"N") return MakeAtom(L"\u2115");
                if (raw == L"Z") return MakeAtom(L"\u2124");
                if (raw == L"Q") return MakeAtom(L"\u211A");
                if (raw == L"C") return MakeAtom(L"\u2102");
                return MakeAtom(raw, false, true);
            }
            if (cmd == L"\\" ) {
                auto sp = std::make_unique<MathNode>();
                sp->kind = MathNodeKind::Space;
                sp->spaceEm = 1.2f;
                return sp;
            }

            std::wstring sym = LookupLatexSymbol(cmd);
            if (!sym.empty()) {
                bool isGreekLower = (cmd[0] >= L'a' && cmd[0] <= L'z' &&
                                     sym[0] >= 0x03B1 && sym[0] <= 0x03C9);
                return MakeAtom(sym, isGreekLower, false);
            }
            return MakeAtom(cmd, false, false);
        }

        // Plain character or number/operator run
        if (std::iswdigit(ch) || ch == L'.') {
            size_t start = pos_;
            while (pos_ < s_.size() && (std::iswdigit(s_[pos_]) || s_[pos_] == L'.')) ++pos_;
            return MakeAtom(s_.substr(start, pos_ - start), false, false);
        }
        ++pos_;
        if (ch == L'-') return MakeAtom(L"\u2212", false, false); // proper minus sign
        if (ch == L'+' || ch == L'=' || ch == L'<' || ch == L'>' || ch == L',' ||
            ch == L';' || ch == L':' || ch == L'(' || ch == L')' || ch == L'[' ||
            ch == L']' || ch == L'|' || ch == L'/' || ch == L'!') {
            return MakeAtom(std::wstring(1, ch), false, false);
        }
        bool isLetter = std::iswalpha(ch) != 0;
        return MakeAtom(std::wstring(1, ch), isLetter, false);
    }

    std::unique_ptr<MathNode> ParseAtomWithScripts() {
        auto atom = ParsePrimary();
        std::unique_ptr<MathNode> subNode;
        std::unique_ptr<MathNode> supNode;

        while (true) {
            SkipSpaces();
            if (pos_ >= s_.size()) break;
            if (s_[pos_] == L'_' && !subNode) {
                ++pos_;
                subNode = ParseGroupOrAtom();
            } else if (s_[pos_] == L'^' && !supNode) {
                ++pos_;
                supNode = ParseGroupOrAtom();
            } else {
                break;
            }
        }

        if (!subNode && !supNode) return atom;

        if (atom->kind == MathNodeKind::BigOp) {
            atom->sub = std::move(subNode);
            atom->sup = std::move(supNode);
            return atom;
        }

        auto wrap = std::make_unique<MathNode>();
        wrap->kind = MathNodeKind::SupSub;
        wrap->base = std::move(atom);
        wrap->sub = std::move(subNode);
        wrap->sup = std::move(supNode);
        return wrap;
    }

    std::unique_ptr<MathNode> ParseRow(wchar_t stopChar) {
        auto row = std::make_unique<MathNode>();
        row->kind = MathNodeKind::Row;
        while (pos_ < s_.size()) {
            SkipSpaces();
            if (pos_ >= s_.size()) break;
            if (stopChar != L'\0' && s_[pos_] == stopChar) {
                ++pos_;
                break;
            }
            if (s_[pos_] == L'}' && stopChar == L'\0') {
                ++pos_;
                continue;
            }
            row->children.push_back(ParseAtomWithScripts());
        }
        return row;
    }
};

inline bool IsBinaryOp(const std::wstring& t) {
    return t == L"+" || t == L"\u2212" || t == L"=" || t == L"\u2264" || t == L"\u2265" ||
           t == L"\u2260" || t == L"\u2248" || t == L"\u2261" || t == L"<" || t == L">" ||
           t == L"\u00B1" || t == L"\u2213" || t == L"\u00D7" || t == L"\u00F7" ||
           t == L"\u2192" || t == L"\u21D2" || t == L"\u2208";
}

inline MathLayoutBox LayoutNode(
    IDWriteFactory* dwFactory,
    const wchar_t* mathFont,
    const MathNode* node,
    float fontSize) {

    MathLayoutBox box;
    box.node = node;
    box.fontSize = fontSize;
    if (!node) return box;

    switch (node->kind) {
        case MathNodeKind::Space:
            box.width = fontSize * node->spaceEm;
            box.ascent = fontSize * 0.7f;
            box.descent = fontSize * 0.2f;
            return box;

        case MathNodeKind::Atom: {
            std::wstring txt = node->text;
            if (IsBinaryOp(txt)) {
                txt = L" " + txt + L" ";
            }
            if (txt.empty()) {
                box.ascent = fontSize * 0.7f;
                box.descent = fontSize * 0.2f;
                return box;
            }
            IDWriteTextFormat* fmt = nullptr;
            dwFactory->CreateTextFormat(
                mathFont,
                nullptr,
                node->bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                node->italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                fontSize,
                L"en-US",
                &fmt);
            if (fmt) {
                dwFactory->CreateTextLayout(txt.c_str(), static_cast<UINT32>(txt.size()), fmt, 4096.0f, 4096.0f, &box.textLayout);
                fmt->Release();
            }
            if (box.textLayout) {
                DWRITE_TEXT_METRICS tm{};
                box.textLayout->GetMetrics(&tm);
                DWRITE_LINE_METRICS lm{};
                UINT32 lineCount = 0;
                box.textLayout->GetLineMetrics(&lm, 1, &lineCount);
                box.width = std::max(tm.widthIncludingTrailingWhitespace, tm.width);
                box.ascent = (lineCount > 0 && lm.baseline > 0.0f) ? lm.baseline : (fontSize * 0.8f);
                box.descent = std::max(fontSize * 0.22f, tm.height - box.ascent);
            }
            return box;
        }

        case MathNodeKind::Row: {
            float curX = 0.0f;
            float maxAsc = fontSize * 0.72f;
            float maxDesc = fontSize * 0.22f;
            box.children.reserve(node->children.size());
            for (const auto& ch : node->children) {
                MathLayoutBox cb = LayoutNode(dwFactory, mathFont, ch.get(), fontSize);
                cb.x = curX;
                cb.y = 0.0f;
                curX += cb.width;
                maxAsc = std::max(maxAsc, cb.ascent);
                maxDesc = std::max(maxDesc, cb.descent);
                box.children.push_back(std::move(cb));
            }
            box.width = curX;
            box.ascent = maxAsc;
            box.descent = maxDesc;
            return box;
        }

        case MathNodeKind::Frac: {
            float subSize = std::max(10.0f, fontSize * 0.80f);
            auto numBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->num.get(), subSize));
            auto denBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->den.get(), subSize));

            float axis = fontSize * 0.30f;
            float gap = std::max(3.0f, fontSize * 0.16f);
            float barW = std::max(numBox->width, denBox->width) + fontSize * 0.35f;

            numBox->x = (barW - numBox->width) * 0.5f;
            numBox->y = -(axis + gap + numBox->descent);

            denBox->x = (barW - denBox->width) * 0.5f;
            denBox->y = -axis + gap + denBox->ascent;

            box.width = barW + 4.0f;
            box.ascent = std::max(fontSize * 0.8f, axis + gap + numBox->Height() + 2.0f);
            box.descent = std::max(fontSize * 0.35f, -axis + gap + denBox->Height() + 2.0f);
            box.num = std::move(numBox);
            box.den = std::move(denBox);
            return box;
        }

        case MathNodeKind::Sqrt: {
            auto inner = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->base.get(), fontSize));
            float hookW = fontSize * 0.65f;
            float topPad = std::max(3.5f, fontSize * 0.22f);
            float rightPad = fontSize * 0.18f;

            if (node->sup) {
                auto idxBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->sup.get(), std::max(9.0f, fontSize * 0.58f)));
                hookW = std::max(hookW, idxBox->width + fontSize * 0.28f);
                idxBox->x = 2.0f;
                idxBox->y = -(inner->ascent * 0.55f);
                box.sup = std::move(idxBox);
            }

            inner->x = hookW;
            inner->y = 0.0f;
            box.width = hookW + inner->width + rightPad;
            box.ascent = inner->ascent + topPad;
            box.descent = inner->descent + 2.0f;
            box.base = std::move(inner);
            return box;
        }

        case MathNodeKind::SupSub: {
            auto baseBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->base.get(), fontSize));
            float scriptSize = std::max(9.5f, fontSize * 0.68f);
            float extraW = 0.0f;
            float maxAsc = baseBox->ascent;
            float maxDesc = baseBox->descent;

            if (node->sup) {
                auto supBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->sup.get(), scriptSize));
                supBox->x = baseBox->width + 1.0f;
                supBox->y = -(baseBox->ascent * 0.52f);
                extraW = std::max(extraW, supBox->width + 2.0f);
                maxAsc = std::max(maxAsc, -supBox->y + supBox->ascent);
                box.sup = std::move(supBox);
            }
            if (node->sub) {
                auto subBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->sub.get(), scriptSize));
                subBox->x = baseBox->width + 1.0f;
                subBox->y = baseBox->descent + subBox->ascent * 0.35f;
                extraW = std::max(extraW, subBox->width + 2.0f);
                maxDesc = std::max(maxDesc, subBox->y + subBox->descent);
                box.sub = std::move(subBox);
            }

            baseBox->x = 0.0f;
            baseBox->y = 0.0f;
            box.width = baseBox->width + extraW;
            box.ascent = maxAsc;
            box.descent = maxDesc;
            box.base = std::move(baseBox);
            return box;
        }

        case MathNodeKind::BigOp: {
            bool isIntegral = (node->text == L"\u222B" || node->text == L"\u222E");
            float opSize = isIntegral ? (fontSize * 1.65f) : (node->text == L"lim" ? fontSize : fontSize * 1.45f);
            auto opNode = std::make_unique<MathNode>();
            opNode->kind = MathNodeKind::Atom;
            opNode->text = node->text;
            auto opBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, opNode.get(), opSize));
            // Keep opNode alive? No, LayoutNode already created IDWriteTextLayout, doesn't reference opNode later except node pointer.
            opBox->node = nullptr;

            float limSize = std::max(9.5f, fontSize * 0.66f);
            std::unique_ptr<MathLayoutBox> supBox, subBox;
            if (node->sup) supBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->sup.get(), limSize));
            if (node->sub) subBox = std::make_unique<MathLayoutBox>(LayoutNode(dwFactory, mathFont, node->sub.get(), limSize));

            if (isIntegral) {
                opBox->x = 2.0f;
                opBox->y = fontSize * 0.14f;
                float extraW = 0.0f;
                float maxAsc = opBox->ascent - opBox->y;
                float maxDesc = opBox->descent + opBox->y;
                if (supBox) {
                    supBox->x = opBox->x + opBox->width;
                    supBox->y = -(opBox->ascent * 0.58f);
                    extraW = std::max(extraW, supBox->width);
                    maxAsc = std::max(maxAsc, -supBox->y + supBox->ascent);
                }
                if (subBox) {
                    subBox->x = opBox->x + opBox->width - 2.0f;
                    subBox->y = opBox->descent * 0.75f;
                    extraW = std::max(extraW, subBox->width);
                    maxDesc = std::max(maxDesc, subBox->y + subBox->descent);
                }
                box.width = opBox->x + opBox->width + extraW + fontSize * 0.25f;
                box.ascent = maxAsc;
                box.descent = maxDesc;
            } else {
                float totalW = opBox->width;
                if (supBox) totalW = std::max(totalW, supBox->width);
                if (subBox) totalW = std::max(totalW, subBox->width);
                totalW += fontSize * 0.3f;

                opBox->x = (totalW - opBox->width) * 0.5f;
                opBox->y = fontSize * 0.08f;
                float maxAsc = opBox->ascent - opBox->y;
                float maxDesc = opBox->descent + opBox->y;

                if (supBox) {
                    supBox->x = (totalW - supBox->width) * 0.5f;
                    supBox->y = -(opBox->ascent + supBox->descent * 0.65f + 2.0f);
                    maxAsc = std::max(maxAsc, -supBox->y + supBox->ascent);
                }
                if (subBox) {
                    subBox->x = (totalW - subBox->width) * 0.5f;
                    subBox->y = opBox->descent + subBox->ascent + 2.0f;
                    maxDesc = std::max(maxDesc, subBox->y + subBox->descent);
                }
                box.width = totalW;
                box.ascent = maxAsc;
                box.descent = maxDesc;
            }
            box.base = std::move(opBox);
            box.sup = std::move(supBox);
            box.sub = std::move(subBox);
            return box;
        }
    }
    return box;
}

inline void DrawBox(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const MathLayoutBox& box,
    float originX,
    float baselineY) {

    if (box.textLayout) {
        rt->DrawTextLayout(
            D2D1::Point2F(originX, baselineY - box.ascent),
            box.textLayout,
            brush,
            D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    }

    for (const auto& ch : box.children) {
        DrawBox(rt, brush, ch, originX + ch.x, baselineY + ch.y);
    }

    if (box.node && box.node->kind == MathNodeKind::Frac) {
        float axis = baselineY - box.fontSize * 0.30f;
        float stroke = std::max(1.0f, box.fontSize * 0.065f);
        rt->DrawLine(
            D2D1::Point2F(originX + 2.0f, axis),
            D2D1::Point2F(originX + box.width - 2.0f, axis),
            brush,
            stroke);
        if (box.num) DrawBox(rt, brush, *box.num, originX + box.num->x, baselineY + box.num->y);
        if (box.den) DrawBox(rt, brush, *box.den, originX + box.den->x, baselineY + box.den->y);
        return;
    }

    if (box.node && box.node->kind == MathNodeKind::Sqrt && box.base) {
        float topY = baselineY - box.ascent + 1.5f;
        float botY = baselineY + box.base->descent;
        float hookX = originX + box.base->x;
        float midY = baselineY - box.base->ascent * 0.25f;
        float stroke = std::max(1.1f, box.fontSize * 0.065f);

        rt->DrawLine(D2D1::Point2F(originX + 2.0f, midY), D2D1::Point2F(hookX - box.fontSize * 0.22f, botY), brush, stroke * 1.15f);
        rt->DrawLine(D2D1::Point2F(hookX - box.fontSize * 0.22f, botY), D2D1::Point2F(hookX - 2.0f, topY), brush, stroke);
        rt->DrawLine(D2D1::Point2F(hookX - 2.0f, topY), D2D1::Point2F(originX + box.width - 2.0f, topY), brush, stroke);

        if (box.sup) DrawBox(rt, brush, *box.sup, originX + box.sup->x, baselineY + box.sup->y);
        DrawBox(rt, brush, *box.base, originX + box.base->x, baselineY + box.base->y);
        return;
    }

    if (box.base) DrawBox(rt, brush, *box.base, originX + box.base->x, baselineY + box.base->y);
    if (box.sup) DrawBox(rt, brush, *box.sup, originX + box.sup->x, baselineY + box.sup->y);
    if (box.sub) DrawBox(rt, brush, *box.sub, originX + box.sub->x, baselineY + box.sub->y);
}

} // namespace math_detail

struct CompiledMathBlock {
    std::unique_ptr<math_detail::Parser> parserKeep;
    std::unique_ptr<MathNode> ast;
    MathLayoutBox rootBox;
    float width = 0.0f;
    float height = 40.0f;
};

inline CompiledMathBlock BuildMathBlock(IDWriteFactory* dwFactory, const std::wstring& tex, float baseFontSize, float maxWidth) {
    CompiledMathBlock out;
    math_detail::Parser parser(tex);
    out.ast = parser.ParseRoot();

    float fontSize = baseFontSize;
    out.rootBox = math_detail::LayoutNode(dwFactory, L"Cambria Math", out.ast.get(), fontSize);
    if (maxWidth > 120.0f && out.rootBox.width > maxWidth - 24.0f) {
        float scale = std::max(0.62f, (maxWidth - 24.0f) / out.rootBox.width);
        fontSize *= scale;
        out.rootBox = math_detail::LayoutNode(dwFactory, L"Cambria Math", out.ast.get(), fontSize);
    }
    out.width = out.rootBox.width;
    out.height = std::max(36.0f, out.rootBox.Height() + 18.0f);
    return out;
}

inline void DrawMathBlock(
    ID2D1RenderTarget* rt,
    ID2D1SolidColorBrush* brush,
    const CompiledMathBlock& compiled,
    float boxX,
    float boxY,
    float boxW) {

    float drawX = boxX + std::max(8.0f, (boxW - compiled.rootBox.width) * 0.5f);
    float baselineY = boxY + 9.0f + compiled.rootBox.ascent;
    math_detail::DrawBox(rt, brush, compiled.rootBox, drawX, baselineY);
}

} // namespace xm

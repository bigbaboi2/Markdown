#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <richedit.h>

#include "md_doc.hpp"
#include "math_render.hpp"
#include "mermaid_render.hpp"
#include "svg_render.hpp"
#include "visual_editor.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr wchar_t kWindowClass[] = L"XM_Native_MD_WndClass";
constexpr wchar_t kAppTitle[] = L"XM Native";
constexpr wchar_t kMutexName[] = L"Local\\XM_Native_MarkdownViewer_SingleInstance";
constexpr ULONG_PTR kCopyDataMagic = 0x584D4E54; // "XMNT"

constexpr UINT_PTR kReloadTimerId = 1;
constexpr UINT kReloadIntervalMs = 700;
constexpr UINT_PTR kStatsTimerId = 2;
constexpr UINT kStatsIntervalMs = 2000;
constexpr UINT_PTR kEditDebounceTimerId = 3;
constexpr UINT kEditDebounceMs = 90;
constexpr UINT_PTR kCaretBlinkTimerId = 4;
constexpr UINT kCaretBlinkIntervalMs = 530;
constexpr UINT_PTR kCopyFeedbackTimerId = 5;
constexpr UINT kCopyFeedbackMs = 1500;

constexpr UINT kTrayCallbackMsg = WM_APP + 1;
constexpr UINT kTrayIconId = 1001;

constexpr UINT kCmdTrayRestore = 2001;
constexpr UINT kCmdTrayOpen = 2002;
constexpr UINT kCmdTrayExit = 2003;

constexpr UINT kCmdSetStartup = 3001;
constexpr UINT kCmdSetTray = 3002;
constexpr UINT kCmdSetDefaultMd = 3003;
constexpr UINT kCmdUnsetDefaultMd = 3004;
constexpr UINT kCmdOpenDefaultApps = 3005;
constexpr UINT kCmdSetEditorVisual = 3010;
constexpr UINT kCmdSetEditorCode = 3011;
constexpr UINT kCmdSetEditorPreview = 3012;
constexpr UINT kCmdSetEditorLiveSync = 3013;

constexpr int kCtrlEditId = 4001;
constexpr int kCtrlSearchId = 4002;
constexpr int kCtrlEditorSearchId = 4003;
constexpr int kCtrlVisualEditId = 4004;

constexpr wchar_t kRegRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRegRunValue[] = L"XM_Native_MarkdownViewer";
constexpr wchar_t kRegAppKey[] = L"Software\\XM_Native_MarkdownViewer";
constexpr wchar_t kRegMinimizeValue[] = L"MinimizeToTray";
constexpr wchar_t kRegThemeValue[] = L"ThemeIndex";
constexpr wchar_t kRegEditorModeValue[] = L"EditorMode";
constexpr wchar_t kRegEditorPreviewValue[] = L"EditorShowPreview";
constexpr wchar_t kRegEditorLiveSyncValue[] = L"EditorLiveSync";
constexpr wchar_t kProgId[] = L"XM.NativeMarkdownFile";

constexpr DWORD kMaxFileBytes = 32 * 1024 * 1024;
constexpr float kTabBarH = 32.0f;
constexpr float kToolbarH = 34.0f;
constexpr float kEditorBarH = 30.0f;
constexpr float kEditorFindH = 32.0f;
constexpr float kSplitterW = 5.0f;
constexpr float kStatusBarH = 24.0f;
constexpr float kTocW = 240.0f;

#ifndef DWMWA_USE_IMMUTABLE_DARK_MODE
#define DWMWA_USE_IMMUTABLE_DARK_MODE 20
#endif

struct VmCountersEx2 {
    SIZE_T PeakVirtualSize;
    SIZE_T VirtualSize;
    ULONG PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
    SIZE_T PrivateUsage;
    SIZE_T PrivateWorkingSetSize;
    ULONGLONG SharedCommitUsage;
};

using NtQueryInformationProcessFn = LONG(NTAPI*)(
    HANDLE ProcessHandle,
    ULONG ProcessInformationClass,
    PVOID ProcessInformation,
    ULONG ProcessInformationLength,
    PULONG ReturnLength);

enum class ThemeKind { Light = 0, Dark = 1, Sepia = 2 };
enum class EditorMode { Code = 0, Visual = 1 };

struct Palette {
    D2D1_COLOR_F bg;
    D2D1_COLOR_F bgChrome;
    D2D1_COLOR_F bgElevated;
    D2D1_COLOR_F bgHover;
    D2D1_COLOR_F bgCode;
    D2D1_COLOR_F text;
    D2D1_COLOR_F textMuted;
    D2D1_COLOR_F border;
    D2D1_COLOR_F accent;
    D2D1_COLOR_F accentSoft;
    D2D1_COLOR_F link;
    D2D1_COLOR_F markBg;
    D2D1_COLOR_F markActive;
    D2D1_COLOR_F synComment;
    D2D1_COLOR_F synString;
    D2D1_COLOR_F synKeyword;
    D2D1_COLOR_F synNumber;
    D2D1_COLOR_F synType;
    D2D1_COLOR_F synFunction;
    D2D1_COLOR_F synVariable;
    D2D1_COLOR_F alertNote;
    D2D1_COLOR_F alertTip;
    D2D1_COLOR_F alertImportant;
    D2D1_COLOR_F alertWarning;
    D2D1_COLOR_F alertCaution;
};

Palette GetPalette(ThemeKind kind) {
    if (kind == ThemeKind::Dark) {
        return {
            {0.051f, 0.067f, 0.090f, 1.0f}, // bg #0d1117
            {0.075f, 0.094f, 0.125f, 1.0f}, // bgChrome #131820
            {0.086f, 0.106f, 0.133f, 1.0f}, // bgElevated #161b22
            {0.129f, 0.149f, 0.176f, 1.0f}, // bgHover #21262d
            {0.086f, 0.106f, 0.133f, 1.0f}, // bgCode
            {0.902f, 0.929f, 0.953f, 1.0f}, // text #e6edf3
            {0.545f, 0.580f, 0.620f, 1.0f}, // textMuted #8b949e
            {0.188f, 0.212f, 0.239f, 1.0f}, // border #30363d
            {0.345f, 0.651f, 1.000f, 1.0f}, // accent #58a6ff
            {0.345f, 0.651f, 1.000f, 0.16f},
            {0.345f, 0.651f, 1.000f, 1.0f},
            {0.824f, 0.600f, 0.133f, 0.35f},
            {0.824f, 0.600f, 0.133f, 0.85f},
            {0.545f, 0.580f, 0.620f, 1.0f}, // comment #8b949e
            {0.494f, 0.906f, 0.529f, 1.0f}, // string #7ee787
            {1.000f, 0.482f, 0.447f, 1.0f}, // keyword #ff7b72
            {0.475f, 0.753f, 1.000f, 1.0f}, // number #79c0ff
            {1.000f, 0.651f, 0.341f, 1.0f}, // type #ffa657
            {0.824f, 0.659f, 1.000f, 1.0f}, // function #d2a8ff
            {0.337f, 0.831f, 0.867f, 1.0f}, // variable #56d4dd
            {0.267f, 0.576f, 0.973f, 1.0f},
            {0.247f, 0.725f, 0.314f, 1.0f},
            {0.671f, 0.490f, 0.973f, 1.0f},
            {0.824f, 0.600f, 0.133f, 1.0f},
            {0.973f, 0.318f, 0.286f, 1.0f},
        };
    }
    if (kind == ThemeKind::Sepia) {
        return {
            {0.965f, 0.937f, 0.886f, 1.0f}, // #f6efe2
            {0.902f, 0.855f, 0.776f, 1.0f}, // #e6dac6
            {0.929f, 0.890f, 0.824f, 1.0f}, // #ede3d2
            {0.875f, 0.820f, 0.729f, 1.0f}, // #dfd1ba
            {0.925f, 0.886f, 0.816f, 1.0f},
            {0.231f, 0.184f, 0.137f, 1.0f}, // #3b2f23
            {0.471f, 0.396f, 0.322f, 1.0f}, // #786552
            {0.831f, 0.769f, 0.675f, 1.0f}, // #d4c4ac
            {0.620f, 0.294f, 0.122f, 1.0f}, // #9e4b1f
            {0.620f, 0.294f, 0.122f, 0.14f},
            {0.560f, 0.255f, 0.098f, 1.0f},
            {0.961f, 0.847f, 0.494f, 0.85f},
            {0.851f, 0.467f, 0.024f, 0.85f},
            {0.471f, 0.412f, 0.345f, 1.0f}, // comment
            {0.122f, 0.431f, 0.212f, 1.0f}, // string #1f6e36
            {0.690f, 0.137f, 0.141f, 1.0f}, // keyword
            {0.020f, 0.314f, 0.682f, 1.0f}, // number
            {0.620f, 0.294f, 0.122f, 1.0f}, // type
            {0.431f, 0.251f, 0.788f, 1.0f}, // function
            {0.059f, 0.420f, 0.439f, 1.0f}, // variable
            {0.114f, 0.373f, 0.655f, 1.0f},
            {0.129f, 0.431f, 0.224f, 1.0f},
            {0.431f, 0.251f, 0.788f, 1.0f},
            {0.604f, 0.404f, 0.000f, 1.0f},
            {0.714f, 0.137f, 0.141f, 1.0f},
        };
    }
    return {
        {1.000f, 1.000f, 1.000f, 1.0f}, // bg #ffffff
        {0.941f, 0.949f, 0.961f, 1.0f}, // bgChrome #f0f2f5
        {0.965f, 0.973f, 0.980f, 1.0f}, // bgElevated #f6f8fa
        {0.902f, 0.922f, 0.945f, 1.0f}, // bgHover #e6ebf1
        {0.945f, 0.957f, 0.969f, 1.0f}, // bgCode #f1f4f7
        {0.122f, 0.137f, 0.157f, 1.0f}, // text #1f2328
        {0.396f, 0.427f, 0.463f, 1.0f}, // textMuted #656d76
        {0.816f, 0.843f, 0.871f, 1.0f}, // border #d0d7de
        {0.035f, 0.412f, 0.855f, 1.0f}, // accent #0969da
        {0.035f, 0.412f, 0.855f, 0.12f},
        {0.035f, 0.412f, 0.855f, 1.0f},
        {1.000f, 0.973f, 0.773f, 1.0f},
        {1.000f, 0.588f, 0.196f, 1.0f},
        {0.420f, 0.451f, 0.490f, 1.0f}, // comment #6b737d
        {0.067f, 0.388f, 0.161f, 1.0f}, // string #116329
        {0.812f, 0.133f, 0.180f, 1.0f}, // keyword #cf222e
        {0.020f, 0.314f, 0.682f, 1.0f}, // number #0550ae
        {0.584f, 0.220f, 0.000f, 1.0f}, // type #953800
        {0.510f, 0.314f, 0.875f, 1.0f}, // function #8250df
        {0.039f, 0.424f, 0.455f, 1.0f}, // variable #0a6c74
        {0.035f, 0.412f, 0.855f, 1.0f},
        {0.102f, 0.498f, 0.216f, 1.0f},
        {0.510f, 0.314f, 0.875f, 1.0f},
        {0.604f, 0.404f, 0.000f, 1.0f},
        {0.812f, 0.133f, 0.180f, 1.0f},
    };
}

struct FileStamp {
    bool valid = false;
    FILETIME mtime{};
    DWORD sizeLow = 0;
    DWORD sizeHigh = 0;
};

struct LaidOutCell {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    bool isHeader = false;
    size_t rowIdx = 0;
    size_t colIdx = 0;
    IDWriteTextLayout* layout = nullptr;

    LaidOutCell() = default;
    LaidOutCell(LaidOutCell&& o) noexcept { *this = std::move(o); }
    LaidOutCell& operator=(LaidOutCell&& o) noexcept {
        if (this != &o) {
            if (layout) layout->Release();
            x = o.x; y = o.y; w = o.w; h = o.h; isHeader = o.isHeader;
            rowIdx = o.rowIdx; colIdx = o.colIdx;
            layout = o.layout;
            o.layout = nullptr;
        }
        return *this;
    }
    LaidOutCell(const LaidOutCell&) = delete;
    LaidOutCell& operator=(const LaidOutCell&) = delete;
    ~LaidOutCell() { if (layout) layout->Release(); }
};

struct LaidOutBlock {
    size_t blockIdx = 0;
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    float textX = 0.0f;
    float textY = 0.0f;
    IDWriteTextLayout* layout = nullptr;
    bool isRawLine = false;
    int rawLineNum = 0; // 1-based when isRawLine == true
    std::wstring rawText;
    std::vector<LaidOutCell> cells;
    std::unique_ptr<xm::CompiledMathBlock> math;
    std::unique_ptr<xm::CompiledMermaid> mermaid;
    std::shared_ptr<xm::SvgDocument> svg;
    ID2D1Bitmap* bitmap = nullptr; // owned by tab.bitmapCache

    LaidOutBlock() = default;
    LaidOutBlock(LaidOutBlock&& o) noexcept { *this = std::move(o); }
    LaidOutBlock& operator=(LaidOutBlock&& o) noexcept {
        if (this != &o) {
            if (layout) layout->Release();
            blockIdx = o.blockIdx;
            x = o.x; y = o.y; w = o.w; h = o.h;
            textX = o.textX; textY = o.textY;
            layout = o.layout; o.layout = nullptr;
            isRawLine = o.isRawLine;
            rawLineNum = o.rawLineNum;
            rawText = std::move(o.rawText);
            cells = std::move(o.cells);
            math = std::move(o.math);
            mermaid = std::move(o.mermaid);
            svg = std::move(o.svg);
            bitmap = o.bitmap;
        }
        return *this;
    }
    LaidOutBlock(const LaidOutBlock&) = delete;
    LaidOutBlock& operator=(const LaidOutBlock&) = delete;
    ~LaidOutBlock() { if (layout) layout->Release(); }
};

struct SearchHit {
    size_t laidIdx = 0;
    uint32_t start = 0;
    uint32_t len = 0;
    float scrollY = 0.0f;
};

struct TabData {
    int id = 0;
    std::wstring path;
    std::wstring name;
    std::wstring dir;
    std::string rawUtf8;
    std::string savedUtf8;
    bool dirty = false;
    bool editMode = false;
    bool rawMode = false;
    bool pendingEditorFlush = false;
    float rawGutterW = 54.0f;
    FileStamp stamp;
    xm::VisualLinkMap visualLinkMap;

    xm::MarkdownDoc doc;
    std::vector<LaidOutBlock> laidBlocks;
    std::vector<size_t> tocBlockIndices; // indices into laidBlocks
    float contentHeight = 0.0f;
    float scrollY = 0.0f;
    float laidWidth = -1.0f;
    float laidZoom = -1.0f;
    ThemeKind laidTheme = ThemeKind::Light;

    std::unordered_map<std::wstring, ID2D1Bitmap*> bitmapCache;
    std::unordered_map<std::wstring, std::shared_ptr<xm::SvgDocument>> svgCache;

    void ClearBitmaps() {
        for (auto& [k, bmp] : bitmapCache) {
            if (bmp) bmp->Release();
        }
        bitmapCache.clear();
        for (auto& lb : laidBlocks) lb.bitmap = nullptr;
    }

    ~TabData() {
        laidBlocks.clear();
        ClearBitmaps();
    }
};

enum class HitKind {
    None,
    TabSelect,
    TabClose,
    TabNew,
    BtnOpen,
    BtnToc,
    BtnSearch,
    BtnEdit,
    BtnRaw,
    BtnSave,
    BtnZoomOut,
    BtnZoomReset,
    BtnZoomIn,
    BtnTheme,
    BtnSettings,
    BtnCopyDoc,
    TocItem,
    TaskCheckbox,
    CodeBlockCopy,
    SearchPrev,
    SearchNext,
    SearchClose,
    PopoverOpen,
    PopoverCopy,
    PopoverClose,
    ScrollThumb,
    EditorModeVisual,
    EditorModeCode,
    EditorBtnFind,
    EditorBtnPreview,
    EditorBtnLiveSync,
    EditorBtnRevert,
    EditorBtnSave,
    EditorBtnDone,
    EditorFmtH1,
    EditorFmtH2,
    EditorFmtH3,
    EditorFmtP,
    EditorFmtBold,
    EditorFmtItalic,
    EditorFmtStrike,
    EditorFmtCode,
    EditorFmtBullet,
    EditorFmtTask,
    EditorFmtQuote,
    EditorFmtLink,
    EditorSearchCase,
    EditorSearchPrev,
    EditorSearchNext,
    EditorSearchClose,
    EditorSplitter,
};

struct HitRect {
    D2D1_RECT_F rect{};
    HitKind kind = HitKind::None;
    int param = 0;
};

struct AppState {
    HWND hwnd = nullptr;
    HWND hwndEditor = nullptr;
    HWND hwndVisualEditor = nullptr;
    HWND hwndSearch = nullptr;
    HWND hwndEditorSearch = nullptr;
    HMODULE hMsftedit = nullptr;
    WNDPROC origSearchProc = nullptr;
    WNDPROC origEditorProc = nullptr;
    WNDPROC origVisualProc = nullptr;
    WNDPROC origEditorSearchProc = nullptr;
    HFONT uiEditFont = nullptr;
    HFONT uiSearchFont = nullptr;
    HBRUSH editBgBrush = nullptr;
    ThemeKind editBrushTheme = ThemeKind::Light;
    bool suppressEditChange = false;
    bool suppressScrollSync = false;

    ID2D1Factory* d2dFactory = nullptr;
    IDWriteFactory* dwFactory = nullptr;
    IWICImagingFactory* wicFactory = nullptr;
    ID2D1DCRenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* brush = nullptr;
    ID2D1SolidColorBrush* brushLink = nullptr;
    ID2D1SolidColorBrush* brushSynComment = nullptr;
    ID2D1SolidColorBrush* brushSynString = nullptr;
    ID2D1SolidColorBrush* brushSynKeyword = nullptr;
    ID2D1SolidColorBrush* brushSynNumber = nullptr;
    ID2D1SolidColorBrush* brushSynType = nullptr;
    ID2D1SolidColorBrush* brushSynFunction = nullptr;
    ID2D1SolidColorBrush* brushSynVariable = nullptr;
    ThemeKind cachedBrushTheme = ThemeKind::Light;
    ID2D1StrokeStyle* dashedStroke = nullptr;

    HDC memDc = nullptr;
    HBITMAP memBmp = nullptr;
    HBITMAP oldMemBmp = nullptr;
    UINT bufPxW = 0;
    UINT bufPxH = 0;

    float dpi = 96.0f;
    float winW = 1180.0f;
    float winH = 800.0f;

    ThemeKind theme = ThemeKind::Light;
    float zoom = 1.0f;
    bool tocVisible = false;
    bool searchVisible = false;
    bool minimizeToTray = false;
    bool startHidden = false;
    bool trayAdded = false;
    bool forceExit = false;
    bool isFullscreen = false;
    DWORD savedStyle = 0;
    RECT savedRect{};

    EditorMode editorMode = EditorMode::Code;
    bool editorShowPreview = true;
    bool visualShowPreview = false;
    bool editorLiveSync = true;
    float editorSplitRatio = 0.48f;
    bool draggingSplitter = false;
    D2D1_RECT_F splitterRect{};

    bool editorSearchVisible = false;
    bool editorSearchCase = false;
    std::wstring editorSearchQuery;
    std::vector<std::pair<LONG, LONG>> editorSearchHits;
    int activeEditorSearchHit = -1;

    std::wstring exePath;
    std::wstring exeDir;

    std::vector<std::unique_ptr<TabData>> tabs;
    int activeTabIdx = -1;
    int nextTabId = 1;

    std::vector<HitRect> hitRects;
    int hoverHitIdx = -1;
    std::wstring hoverUrl;
    bool hoverIsLink = false;
    bool hoverPreviewText = false;

    int previewCaretBlock = -1;
    uint32_t previewCaretPos = 0;
    uint32_t previewSelStart = 0;
    uint32_t previewSelEnd = 0;
    bool previewCaretBlinkOn = true;
    bool draggingPreviewSel = false;
    int previewDragAnchorBlock = -1;
    uint32_t previewDragAnchorPos = 0;

    bool copiedDocFeedback = false;
    int copiedCodeBlockIdx = -1;

    bool popoverVisible = false;
    D2D1_RECT_F popoverRect{};
    std::wstring popoverUrl;

    std::wstring searchQuery;
    std::vector<SearchHit> searchHits;
    int activeSearchHit = -1;

    bool draggingScroll = false;
    float scrollDragOffsetY = 0.0f;
    D2D1_RECT_F scrollThumbRect{};
    D2D1_RECT_F scrollTrackRect{};

    double cpuPercent = 0.0;
    double ramMb = 0.0;
    DWORD cpuCount = 1;
    uint64_t prevWall100ns = 0;
    uint64_t prevProcTime100ns = 0;
};

AppState g_app;

// --- Forward Declarations ---
void RelayoutTab(TabData& tab);
void RefreshControlsGeometry();
void SyncEditorTextFromTab(TabData& tab);
void SaveActiveTab();
void OpenFileDialogMulti();
void RunSearch();
void FlushPendingEditorChanges(TabData& tab, bool forceReparse);
void SyncPreviewScrollFromEditor(bool useCaretAnchor);
void SyncEditorScrollFromPreview();
void OpenEditorSearch();
void RunEditorSearch(bool jumpToNearest);
void JumpEditorSearch(int delta);
void SwitchEditorMode(EditorMode newMode);
void ToggleEditorPreview();
void ToggleEditorLiveSync();
void RevertActiveTabEdits();
void UpdateEditorFonts();
void RefreshVisualEditorAppearance(bool reloadContent);
void UpdateCaretBlinkTimer();
void SyncPreviewCaretFromEditor();
bool HitTestPreviewText(float mx, float my, int& outLaidIdx, uint32_t& outTextPos);
void SyncEditorCaretFromPreview(int anchorBlock, uint32_t anchorPos, int activeBlock, uint32_t activePos, bool focusEditor);

// --- String & Path Helpers ---

std::wstring GetExePath() {
    std::vector<wchar_t> buf(MAX_PATH, L'\0');
    while (true) {
        DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) return L"";
        if (len < buf.size() - 1) {
            buf.resize(len);
            break;
        }
        buf.resize(buf.size() * 2);
    }
    return std::wstring(buf.begin(), buf.end());
}

std::wstring ResolveFullPath(const std::wstring& rawPath) {
    if (rawPath.empty()) return L"";
    DWORD needed = GetFullPathNameW(rawPath.c_str(), 0, nullptr, nullptr);
    if (needed == 0) return rawPath;
    std::wstring out(needed, L'\0');
    DWORD written = GetFullPathNameW(rawPath.c_str(), needed, out.data(), nullptr);
    if (written == 0 || written >= needed) return rawPath;
    out.resize(written);
    return out;
}

std::wstring CombineAndResolvePath(const std::wstring& baseDir, const std::wstring& relOrAbs) {
    if (relOrAbs.empty()) return L"";
    if (!PathIsRelativeW(relOrAbs.c_str()) || baseDir.empty()) {
        return ResolveFullPath(relOrAbs);
    }
    std::wstring cleaned = relOrAbs;
    size_t qpos = cleaned.find_first_of(L"?#");
    if (qpos != std::wstring::npos) cleaned = cleaned.substr(0, qpos);
    std::replace(cleaned.begin(), cleaned.end(), L'/', L'\\');

    std::wstring combined = baseDir;
    if (!combined.empty() && combined.back() != L'\\' && combined.back() != L'/') {
        combined.push_back(L'\\');
    }
    combined += cleaned;
    return ResolveFullPath(combined);
}

std::wstring GetParentDir(const std::wstring& filePath) {
    size_t slash = filePath.find_last_of(L"\\/");
    return (slash != std::wstring::npos) ? filePath.substr(0, slash) : L"";
}

std::wstring GetFileNameOnly(const std::wstring& filePath) {
    size_t slash = filePath.find_last_of(L"\\/");
    return (slash != std::wstring::npos) ? filePath.substr(slash + 1) : filePath;
}

bool IsDirectoryPath(const std::wstring& path) {
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}

FileStamp QueryFileStamp(const std::wstring& path) {
    FileStamp stamp;
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!path.empty() && GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            stamp.valid = true;
            stamp.mtime = data.ftLastWriteTime;
            stamp.sizeLow = data.nFileSizeLow;
            stamp.sizeHigh = data.nFileSizeHigh;
        }
    }
    return stamp;
}

bool StampsEqual(const FileStamp& a, const FileStamp& b) {
    return a.valid == b.valid &&
           a.mtime.dwLowDateTime == b.mtime.dwLowDateTime &&
           a.mtime.dwHighDateTime == b.mtime.dwHighDateTime &&
           a.sizeLow == b.sizeLow &&
           a.sizeHigh == b.sizeHigh;
}

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

bool ReadUtf8File(const std::wstring& path, std::string& outUtf8) {
    HANDLE hFile = CreateFileW(
        path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(hFile, &sz) || sz.QuadPart > kMaxFileBytes) {
        CloseHandle(hFile);
        return false;
    }
    DWORD total = static_cast<DWORD>(sz.QuadPart);
    outUtf8.resize(total);
    DWORD off = 0;
    while (off < total) {
        DWORD n = 0;
        if (!ReadFile(hFile, outUtf8.data() + off, total - off, &n, nullptr) || n == 0) break;
        off += n;
    }
    CloseHandle(hFile);
    outUtf8.resize(off);
    while (!outUtf8.empty() && outUtf8.back() == '\0') {
        outUtf8.pop_back();
    }
    if (outUtf8.size() >= 3 &&
        static_cast<unsigned char>(outUtf8[0]) == 0xEF &&
        static_cast<unsigned char>(outUtf8[1]) == 0xBB &&
        static_cast<unsigned char>(outUtf8[2]) == 0xBF) {
        outUtf8.erase(0, 3);
    }
    return true;
}

bool WriteUtf8File(const std::wstring& path, const std::string& utf8) {
    HANDLE hFile = CreateFileW(
        path.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
        nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    DWORD total = static_cast<DWORD>(utf8.size());
    DWORD off = 0;
    while (off < total) {
        DWORD n = 0;
        if (!WriteFile(hFile, utf8.data() + off, total - off, &n, nullptr) || n == 0) {
            CloseHandle(hFile);
            return false;
        }
        off += n;
    }
    CloseHandle(hFile);
    return true;
}

// --- Registry & Windows Settings ---

bool RegReadString(HKEY root, const wchar_t* subKey, const wchar_t* valName, std::wstring& out) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) return false;
    DWORD type = 0, cb = 0;
    if (RegQueryValueExW(hKey, valName, nullptr, &type, nullptr, &cb) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || cb < sizeof(wchar_t)) {
        RegCloseKey(hKey);
        return false;
    }
    std::wstring buf(cb / sizeof(wchar_t), L'\0');
    bool ok = RegQueryValueExW(hKey, valName, nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &cb) == ERROR_SUCCESS;
    RegCloseKey(hKey);
    if (!ok) return false;
    while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
    out = std::move(buf);
    return true;
}

void RegWriteString(HKEY root, const wchar_t* subKey, const wchar_t* valName, const std::wstring& val) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(root, subKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(hKey, valName, 0, REG_SZ, reinterpret_cast<const BYTE*>(val.c_str()),
                       static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(hKey);
    }
}

DWORD RegReadDword(const wchar_t* valName, DWORD defVal) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegAppKey, 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) return defVal;
    DWORD val = defVal, cb = sizeof(val), type = 0;
    LSTATUS st = RegQueryValueExW(hKey, valName, nullptr, &type, reinterpret_cast<LPBYTE>(&val), &cb);
    RegCloseKey(hKey);
    return (st == ERROR_SUCCESS && type == REG_DWORD) ? val : defVal;
}

void RegWriteDword(const wchar_t* valName, DWORD val) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegAppKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(hKey, valName, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(val));
        RegCloseKey(hKey);
    }
}

bool GetStartWithWindows() {
    std::wstring val;
    return RegReadString(HKEY_CURRENT_USER, kRegRunKey, kRegRunValue, val) && !val.empty();
}

void SetStartWithWindows(bool enable) {
    if (enable) {
        RegWriteString(HKEY_CURRENT_USER, kRegRunKey, kRegRunValue, L"\"" + g_app.exePath + L"\" --background");
    } else {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegRunKey, 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            RegDeleteValueW(hKey, kRegRunValue);
            RegCloseKey(hKey);
        }
    }
}

bool GetDefaultMdRegistered() {
    std::wstring cmd, defProg;
    std::wstring cmdKey = std::wstring(L"Software\\Classes\\") + kProgId + L"\\shell\\open\\command";
    return RegReadString(HKEY_CURRENT_USER, cmdKey.c_str(), nullptr, cmd) &&
           RegReadString(HKEY_CURRENT_USER, L"Software\\Classes\\.md", nullptr, defProg) &&
           defProg == kProgId;
}

void RegisterDefaultMd(bool setDefault) {
    std::wstring base = std::wstring(L"Software\\Classes\\") + kProgId;
    RegWriteString(HKEY_CURRENT_USER, base.c_str(), nullptr, L"Markdown Document (XM Native)");
    RegWriteString(HKEY_CURRENT_USER, (base + L"\\DefaultIcon").c_str(), nullptr, L"\"" + g_app.exePath + L"\",0");
    RegWriteString(HKEY_CURRENT_USER, (base + L"\\shell\\open").c_str(), L"FriendlyAppName", L"XM Native");
    RegWriteString(HKEY_CURRENT_USER, (base + L"\\shell\\open\\command").c_str(), nullptr, L"\"" + g_app.exePath + L"\" \"%1\"");

    for (const wchar_t* ext : {L".md", L".markdown", L".mdown", L".mkd"}) {
        std::wstring ow = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        RegWriteString(HKEY_CURRENT_USER, ow.c_str(), kProgId, L"");
        if (setDefault) {
            RegWriteString(HKEY_CURRENT_USER, (std::wstring(L"Software\\Classes\\") + ext).c_str(), nullptr, kProgId);
        }
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

void UnregisterDefaultMd() {
    for (const wchar_t* ext : {L".md", L".markdown", L".mdown", L".mkd"}) {
        std::wstring ow = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        HKEY hOw = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, ow.c_str(), 0, KEY_SET_VALUE, &hOw) == ERROR_SUCCESS) {
            RegDeleteValueW(hOw, kProgId);
            RegCloseKey(hOw);
        }
        std::wstring extKey = std::wstring(L"Software\\Classes\\") + ext;
        std::wstring cur;
        if (RegReadString(HKEY_CURRENT_USER, extKey.c_str(), nullptr, cur) && cur == kProgId) {
            HKEY hExt = nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, extKey.c_str(), 0, KEY_SET_VALUE, &hExt) == ERROR_SUCCESS) {
                RegDeleteValueW(hExt, nullptr);
                RegCloseKey(hExt);
            }
        }
    }
    RegDeleteTreeW(HKEY_CURRENT_USER, (std::wstring(L"Software\\Classes\\") + kProgId).c_str());
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

// --- Direct2D / DirectWrite / WIC Lifecycle ---

void DiscardBackBuffer() {
    if (g_app.memDc) {
        if (g_app.oldMemBmp) {
            SelectObject(g_app.memDc, g_app.oldMemBmp);
            g_app.oldMemBmp = nullptr;
        }
        if (g_app.memBmp) {
            DeleteObject(g_app.memBmp);
            g_app.memBmp = nullptr;
        }
        DeleteDC(g_app.memDc);
        g_app.memDc = nullptr;
    }
    g_app.bufPxW = 0;
    g_app.bufPxH = 0;
}

bool EnsureBackBuffer(HDC refDc, UINT pxW, UINT pxH) {
    if (g_app.memDc && g_app.memBmp && g_app.bufPxW == pxW && g_app.bufPxH == pxH) {
        return true;
    }
    DiscardBackBuffer();
    g_app.memDc = CreateCompatibleDC(refDc);
    if (!g_app.memDc) return false;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = static_cast<LONG>(pxW);
    bmi.bmiHeader.biHeight = -static_cast<LONG>(pxH);
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    g_app.memBmp = CreateDIBSection(g_app.memDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!g_app.memBmp) {
        DiscardBackBuffer();
        return false;
    }
    g_app.oldMemBmp = static_cast<HBITMAP>(SelectObject(g_app.memDc, g_app.memBmp));
    g_app.bufPxW = pxW;
    g_app.bufPxH = pxH;
    return true;
}

void DiscardDeviceResources() {
    for (auto& tab : g_app.tabs) {
        tab->ClearBitmaps();
    }
    auto releaseBrush = [](ID2D1SolidColorBrush*& b) {
        if (b) { b->Release(); b = nullptr; }
    };
    releaseBrush(g_app.brush);
    releaseBrush(g_app.brushLink);
    releaseBrush(g_app.brushSynComment);
    releaseBrush(g_app.brushSynString);
    releaseBrush(g_app.brushSynKeyword);
    releaseBrush(g_app.brushSynNumber);
    releaseBrush(g_app.brushSynType);
    releaseBrush(g_app.brushSynFunction);
    releaseBrush(g_app.brushSynVariable);
    if (g_app.rt) { g_app.rt->Release(); g_app.rt = nullptr; }
    DiscardBackBuffer();
}

void EnsurePaletteBrushes(const Palette& pal) {
    if (!g_app.rt) return;
    if (g_app.brushLink && g_app.cachedBrushTheme == g_app.theme) return;
    auto makeBrush = [&](ID2D1SolidColorBrush*& dst, D2D1_COLOR_F col) {
        if (dst) { dst->Release(); dst = nullptr; }
        g_app.rt->CreateSolidColorBrush(col, &dst);
    };
    makeBrush(g_app.brushLink, pal.link);
    makeBrush(g_app.brushSynComment, pal.synComment);
    makeBrush(g_app.brushSynString, pal.synString);
    makeBrush(g_app.brushSynKeyword, pal.synKeyword);
    makeBrush(g_app.brushSynNumber, pal.synNumber);
    makeBrush(g_app.brushSynType, pal.synType);
    makeBrush(g_app.brushSynFunction, pal.synFunction);
    makeBrush(g_app.brushSynVariable, pal.synVariable);
    g_app.cachedBrushTheme = g_app.theme;
}

bool EnsureDeviceResources() {
    if (g_app.rt && g_app.brush) return true;
    if (!g_app.d2dFactory || !g_app.hwnd) return false;

    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        g_app.dpi,
        g_app.dpi);

    HRESULT hr = g_app.d2dFactory->CreateDCRenderTarget(&props, &g_app.rt);
    if (FAILED(hr) || !g_app.rt) return false;

    g_app.rt->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0), &g_app.brush);
    return g_app.brush != nullptr;
}

void ApplyTitlebarTheme() {
    if (!g_app.hwnd) return;
    BOOL useDark = (g_app.theme == ThemeKind::Dark) ? TRUE : FALSE;
    DwmSetWindowAttribute(g_app.hwnd, DWMWA_USE_IMMUTABLE_DARK_MODE, &useDark, sizeof(useDark));
}

TabData* ActiveTab() {
    if (g_app.activeTabIdx >= 0 && g_app.activeTabIdx < static_cast<int>(g_app.tabs.size())) {
        return g_app.tabs[g_app.activeTabIdx].get();
    }
    return nullptr;
}

void UpdateWindowTitle() {
    if (!g_app.hwnd) return;
    TabData* tab = ActiveTab();
    if (!tab) {
        SetWindowTextW(g_app.hwnd, kAppTitle);
    } else {
        std::wstring t = (tab->dirty ? L"\u25CF " : L"") + tab->name + L" \u2014 " + kAppTitle;
        SetWindowTextW(g_app.hwnd, t.c_str());
    }
}

void CopyTextToClipboard(const std::wstring& txt) {
    if (!OpenClipboard(g_app.hwnd)) return;
    EmptyClipboard();
    size_t bytes = (txt.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        void* dst = GlobalLock(hMem);
        if (dst) {
            memcpy(dst, txt.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        } else {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();
}

// --- Layout & Bitmap Loading ---

bool HasSvgExtension(const std::wstring& src) {
    std::wstring clean = src;
    size_t qpos = clean.find_first_of(L"?#");
    if (qpos != std::wstring::npos) clean = clean.substr(0, qpos);
    return clean.size() >= 4 && _wcsicmp(clean.c_str() + clean.size() - 4, L".svg") == 0;
}

std::shared_ptr<xm::SvgDocument> LoadSvgForTab(TabData& tab, const std::wstring& imgSrc) {
    if (imgSrc.empty() || !HasSvgExtension(imgSrc)) return nullptr;
    if (_wcsnicmp(imgSrc.c_str(), L"http://", 7) == 0 ||
        _wcsnicmp(imgSrc.c_str(), L"https://", 8) == 0 ||
        _wcsnicmp(imgSrc.c_str(), L"data:", 5) == 0) {
        return nullptr;
    }
    std::wstring resolved = CombineAndResolvePath(tab.dir, imgSrc);
    auto it = tab.svgCache.find(resolved);
    if (it != tab.svgCache.end()) return it->second;

    std::shared_ptr<xm::SvgDocument> parsed;
    std::string utf8;
    if (!IsDirectoryPath(resolved) && ReadUtf8File(resolved, utf8)) {
        parsed = std::make_shared<xm::SvgDocument>(xm::ParseSvgUtf8(utf8));
    }
    tab.svgCache[resolved] = parsed;
    return parsed;
}

ID2D1Bitmap* LoadBitmapForTab(TabData& tab, const std::wstring& imgSrc) {
    if (imgSrc.empty() || !g_app.wicFactory || !g_app.rt) return nullptr;
    if (_wcsnicmp(imgSrc.c_str(), L"http://", 7) == 0 ||
        _wcsnicmp(imgSrc.c_str(), L"https://", 8) == 0 ||
        _wcsnicmp(imgSrc.c_str(), L"data:", 5) == 0) {
        return nullptr;
    }

    std::wstring resolved = CombineAndResolvePath(tab.dir, imgSrc);
    auto it = tab.bitmapCache.find(resolved);
    if (it != tab.bitmapCache.end()) return it->second;

    ID2D1Bitmap* bmp = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    if (SUCCEEDED(g_app.wicFactory->CreateDecoderFromFilename(
            resolved.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder)) && decoder) {
        IWICBitmapFrameDecode* frame = nullptr;
        if (SUCCEEDED(decoder->GetFrame(0, &frame)) && frame) {
            IWICFormatConverter* conv = nullptr;
            if (SUCCEEDED(g_app.wicFactory->CreateFormatConverter(&conv)) && conv) {
                if (SUCCEEDED(conv->Initialize(frame, GUID_WICPixelFormat32bppPBGRA,
                                               WICBitmapDitherTypeNone, nullptr, 0.0f, WICBitmapPaletteTypeCustom))) {
                    g_app.rt->CreateBitmapFromWicBitmap(conv, nullptr, &bmp);
                }
                conv->Release();
            }
            frame->Release();
        }
        decoder->Release();
    }
    tab.bitmapCache[resolved] = bmp;
    return bmp;
}

IDWriteTextLayout* BuildStyledTextLayout(
    const std::wstring& text,
    const std::vector<xm::InlineSpan>& spans,
    const wchar_t* fontFamily,
    float fontSize,
    DWRITE_FONT_WEIGHT baseWeight,
    DWRITE_FONT_STYLE baseStyle,
    float maxWidth,
    const Palette& pal,
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {

    if (!g_app.dwFactory) return nullptr;
    const std::wstring& safeTxt = text.empty() ? std::wstring(L" ") : text;
    IDWriteTextFormat* fmt = nullptr;
    g_app.dwFactory->CreateTextFormat(
        fontFamily, nullptr, baseWeight, baseStyle, DWRITE_FONT_STRETCH_NORMAL,
        fontSize, L"vi-VN", &fmt);
    if (!fmt) return nullptr;
    fmt->SetTextAlignment(align);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);

    IDWriteTextLayout* layout = nullptr;
    g_app.dwFactory->CreateTextLayout(
        safeTxt.c_str(), static_cast<UINT32>(safeTxt.size()), fmt,
        std::max(40.0f, maxWidth), 100000.0f, &layout);
    fmt->Release();
    if (!layout) return nullptr;

    for (const auto& sp : spans) {
        if (sp.length == 0 || sp.start >= safeTxt.size()) continue;
        DWRITE_TEXT_RANGE r{sp.start, std::min<UINT32>(sp.length, static_cast<UINT32>(safeTxt.size() - sp.start))};
        if (sp.style & xm::StyleBold) layout->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, r);
        if (sp.style & xm::StyleItalic) layout->SetFontStyle(DWRITE_FONT_STYLE_ITALIC, r);
        if (sp.style & xm::StyleStrike) layout->SetStrikethrough(TRUE, r);
        if (sp.style & xm::StyleCode) {
            layout->SetFontFamilyName(L"Consolas", r);
            layout->SetFontSize(fontSize * 0.90f, r);
        }
        if (sp.style & xm::StyleMath) {
            layout->SetFontFamilyName(L"Cambria Math", r);
            layout->SetFontStyle(DWRITE_FONT_STYLE_ITALIC, r);
        }
        if (sp.style & xm::StyleLink) {
            layout->SetUnderline(TRUE, r);
        }
        if (sp.style & xm::StyleSyntaxComment) {
            layout->SetFontStyle(DWRITE_FONT_STYLE_ITALIC, r);
        }

        if (g_app.rt) {
            EnsurePaletteBrushes(pal);
            ID2D1SolidColorBrush* effBrush = nullptr;
            if (sp.style & xm::StyleLink) effBrush = g_app.brushLink;
            else if (sp.style & xm::StyleSyntaxComment) effBrush = g_app.brushSynComment;
            else if (sp.style & xm::StyleSyntaxString) effBrush = g_app.brushSynString;
            else if (sp.style & xm::StyleSyntaxKeyword) effBrush = g_app.brushSynKeyword;
            else if (sp.style & xm::StyleSyntaxNumber) effBrush = g_app.brushSynNumber;
            else if (sp.style & xm::StyleSyntaxType) effBrush = g_app.brushSynType;
            else if (sp.style & xm::StyleSyntaxFunction) effBrush = g_app.brushSynFunction;
            else if (sp.style & xm::StyleSyntaxVariable) effBrush = g_app.brushSynVariable;

            if (effBrush) {
                layout->SetDrawingEffect(effBrush, r);
            }
        }
    }
    return layout;
}

bool IsPreviewPaneVisible(const TabData* tab) {
    if (!tab || !tab->editMode) return true;
    return (g_app.editorMode == EditorMode::Code) ? g_app.editorShowPreview : g_app.visualShowPreview;
}

float PreviewTopY(const TabData* tab) {
    return kTabBarH + kToolbarH + ((tab && tab->editMode) ? kEditorBarH : 0.0f);
}

float EditorPaneWidth(const TabData* tab) {
    if (!tab || !tab->editMode) return 0.0f;
    float left = g_app.tocVisible ? kTocW : 0.0f;
    float avail = std::max(200.0f, g_app.winW - left);
    if (!IsPreviewPaneVisible(tab)) return avail;
    float maxEd = std::max(160.0f, avail - 180.0f - kSplitterW);
    return std::clamp(avail * g_app.editorSplitRatio, 160.0f, maxEd);
}

float ViewportLeftX(const TabData* tab) {
    float x = g_app.tocVisible ? kTocW : 0.0f;
    if (tab && tab->editMode) {
        if (!IsPreviewPaneVisible(tab)) return g_app.winW;
        x += EditorPaneWidth(tab) + kSplitterW;
    }
    return x;
}

COLORREF ToColorRef(D2D1_COLOR_F c) {
    return RGB(static_cast<BYTE>(std::clamp(c.r * 255.0f, 0.0f, 255.0f)),
               static_cast<BYTE>(std::clamp(c.g * 255.0f, 0.0f, 255.0f)),
               static_cast<BYTE>(std::clamp(c.b * 255.0f, 0.0f, 255.0f)));
}

xm::VisualPalette GetVisualPalette(ThemeKind kind) {
    const Palette pal = GetPalette(kind);
    return {
        ToColorRef(pal.bg),
        ToColorRef(pal.bgElevated),
        ToColorRef(pal.bgCode),
        ToColorRef(pal.text),
        ToColorRef(pal.textMuted),
        ToColorRef(pal.border),
        ToColorRef(pal.accent),
        ToColorRef(pal.link),
        ToColorRef(pal.alertNote),
        ToColorRef(pal.alertTip),
        ToColorRef(pal.alertImportant),
        ToColorRef(pal.alertWarning),
        ToColorRef(pal.alertCaution),
    };
}

void RelayoutTab(TabData& tab) {
    if (!IsPreviewPaneVisible(&tab)) {
        tab.laidWidth = -1.0f;
        return;
    }
    EnsureDeviceResources();
    tab.laidBlocks.clear();
    tab.tocBlockIndices.clear();

    float viewLeft = ViewportLeftX(&tab);
    float viewW = std::max(240.0f, g_app.winW - viewLeft - 14.0f);
    float docMaxW = std::min(840.0f * std::max(1.0f, g_app.zoom * 0.95f), viewW - 48.0f);
    float docX = viewLeft + std::max(24.0f, (viewW - docMaxW) * 0.5f);

    tab.laidWidth = viewW;
    tab.laidZoom = g_app.zoom;
    tab.laidTheme = g_app.theme;

    const Palette pal = GetPalette(g_app.theme);
    if (tab.rawMode && !tab.editMode) {
        std::wstring wide = xm::Utf8ToWide(tab.rawUtf8.data(), tab.rawUtf8.size());
        std::vector<std::wstring> rawLines;
        size_t pos = 0;
        while (pos <= wide.size()) {
            size_t nl = wide.find(L'\n', pos);
            std::wstring ln = (nl == std::wstring::npos) ? wide.substr(pos) : wide.substr(pos, nl - pos);
            if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
            rawLines.push_back(std::move(ln));
            if (nl == std::wstring::npos) break;
            pos = nl + 1;
        }
        if (rawLines.empty()) rawLines.emplace_back();

        int digits = std::max(2, static_cast<int>(std::to_wstring(rawLines.size()).size()));
        float fontSz = 13.8f * g_app.zoom;
        float lineMinH = std::max(18.0f, fontSz * 1.42f);
        float gutterW = std::max(46.0f, (static_cast<float>(digits) * 8.5f + 22.0f) * std::max(0.95f, g_app.zoom));
        tab.rawGutterW = gutterW;

        float textX = viewLeft + gutterW + 14.0f;
        float textMaxW = std::max(200.0f, viewW - gutterW - 32.0f);

        std::unordered_map<int, size_t> lineToHeadingBlock;
        for (size_t bi = 0; bi < tab.doc.blocks.size(); ++bi) {
            const auto& b = tab.doc.blocks[bi];
            if (b.kind == xm::BlockKind::Heading && b.level <= 4 && b.sourceLineStart >= 0) {
                lineToHeadingBlock.emplace(b.sourceLineStart, bi);
            }
        }

        IDWriteTextFormat* rawFmt = nullptr;
        if (g_app.dwFactory) {
            g_app.dwFactory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                              DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                              fontSz, L"vi-VN", &rawFmt);
            if (rawFmt) {
                rawFmt->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
            }
        }

        float y = 14.0f;
        for (size_t li = 0; li < rawLines.size(); ++li) {
            LaidOutBlock lb;
            lb.isRawLine = true;
            lb.rawLineNum = static_cast<int>(li) + 1;
            lb.rawText = rawLines[li];
            auto itH = lineToHeadingBlock.find(static_cast<int>(li));
            if (itH != lineToHeadingBlock.end()) {
                lb.blockIdx = itH->second;
                tab.tocBlockIndices.push_back(tab.laidBlocks.size());
            } else {
                lb.blockIdx = SIZE_MAX;
            }
            lb.x = viewLeft;
            lb.y = y;
            lb.w = viewW;
            lb.textX = textX;
            lb.textY = y;
            lb.h = lineMinH;
            if (rawFmt && !lb.rawText.empty() && g_app.dwFactory) {
                g_app.dwFactory->CreateTextLayout(lb.rawText.c_str(), static_cast<UINT32>(lb.rawText.size()),
                                                  rawFmt, textMaxW, 4000.0f, &lb.layout);
                if (lb.layout) {
                    DWRITE_TEXT_METRICS tm{};
                    if (SUCCEEDED(lb.layout->GetMetrics(&tm))) {
                        lb.h = std::max(lineMinH, tm.height);
                    }
                }
            }
            y += lb.h + 2.0f;
            tab.laidBlocks.push_back(std::move(lb));
        }
        if (rawFmt) rawFmt->Release();

        tab.contentHeight = y + 36.0f;
        float viewH = std::max(100.0f, g_app.winH - PreviewTopY(&tab) - kStatusBarH);
        tab.scrollY = std::clamp(tab.scrollY, 0.0f, std::max(0.0f, tab.contentHeight - viewH));
        if (g_app.searchVisible && !g_app.searchQuery.empty()) {
            RunSearch();
        }
        return;
    }

    const float baseFont = 15.5f * g_app.zoom;
    float y = 24.0f;

    for (size_t i = 0; i < tab.doc.blocks.size(); ++i) {
        const xm::Block& b = tab.doc.blocks[i];
        LaidOutBlock lb;
        lb.blockIdx = i;
        lb.x = docX;
        lb.w = docMaxW;

        if (b.kind == xm::BlockKind::Heading) {
            static constexpr float kScales[] = {1.9f, 1.5f, 1.25f, 1.08f, 0.95f, 0.88f};
            int lvl = std::clamp(b.level, 1, 6);
            float fsize = baseFont * kScales[lvl - 1];
            if (i > 0) y += 10.0f;
            lb.y = y;
            lb.textX = docX;
            lb.textY = y;
            lb.layout = BuildStyledTextLayout(
                b.text, b.spans, L"Segoe UI", fsize, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                DWRITE_FONT_STYLE_NORMAL, docMaxW, pal);
            DWRITE_TEXT_METRICS tm{};
            if (lb.layout) lb.layout->GetMetrics(&tm);
            lb.h = std::max(fsize * 1.3f, tm.height) + (lvl <= 2 ? 10.0f : 4.0f);
            if (lvl <= 4) tab.tocBlockIndices.push_back(tab.laidBlocks.size());
            y += lb.h + 10.0f;
        } else if (b.kind == xm::BlockKind::Paragraph) {
            float indent = static_cast<float>(b.level) * 22.0f;
            lb.y = y;
            lb.textX = docX + indent;
            lb.textY = y;
            lb.layout = BuildStyledTextLayout(
                b.text, b.spans, L"Segoe UI", baseFont, DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, docMaxW - indent, pal);
            DWRITE_TEXT_METRICS tm{};
            if (lb.layout) lb.layout->GetMetrics(&tm);
            lb.h = std::max(baseFont * 1.4f, tm.height);
            y += lb.h + 12.0f;
        } else if (b.kind == xm::BlockKind::ListItem) {
            float indent = static_cast<float>(b.level) * 22.0f + 24.0f;
            lb.y = y;
            lb.textX = docX + indent;
            lb.textY = y;
            lb.layout = BuildStyledTextLayout(
                b.text, b.spans, L"Segoe UI", baseFont, DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, docMaxW - indent, pal);
            DWRITE_TEXT_METRICS tm{};
            if (lb.layout) lb.layout->GetMetrics(&tm);
            lb.h = std::max(baseFont * 1.4f, tm.height);
            y += lb.h + 6.0f;
        } else if (b.kind == xm::BlockKind::Blockquote) {
            float indent = 16.0f;
            lb.y = y;
            lb.textX = docX + indent;
            lb.textY = y + 4.0f;
            lb.layout = BuildStyledTextLayout(
                b.text, b.spans, L"Segoe UI", baseFont, DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, docMaxW - indent - 8.0f, pal);
            DWRITE_TEXT_METRICS tm{};
            if (lb.layout) lb.layout->GetMetrics(&tm);
            lb.h = std::max(baseFont * 1.4f, tm.height) + 8.0f;
            y += lb.h + 12.0f;
        } else if (b.kind == xm::BlockKind::Alert) {
            lb.y = y;
            lb.textX = docX + 16.0f;
            lb.textY = y + 32.0f;
            lb.layout = BuildStyledTextLayout(
                b.text, b.spans, L"Segoe UI", baseFont * 0.96f, DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, docMaxW - 28.0f, pal);
            DWRITE_TEXT_METRICS tm{};
            if (lb.layout) lb.layout->GetMetrics(&tm);
            lb.h = 32.0f + std::max(baseFont * 1.3f, tm.height) + 12.0f;
            y += lb.h + 14.0f;
        } else if (b.kind == xm::BlockKind::CodeBlock) {
            float indent = static_cast<float>(std::min(b.level, 4)) * 22.0f;
            lb.x = docX + indent;
            lb.w = std::max(140.0f, docMaxW - indent);
            lb.y = y;
            lb.textX = lb.x + 14.0f;
            lb.textY = y + 34.0f;
            float codeFont = 13.5f * g_app.zoom;
            lb.layout = BuildStyledTextLayout(
                b.text, b.spans, L"Consolas", codeFont, DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, std::max(80.0f, lb.w - 28.0f), pal);
            DWRITE_TEXT_METRICS tm{};
            if (lb.layout) lb.layout->GetMetrics(&tm);
            lb.h = 34.0f + std::max(codeFont * 1.4f, tm.height) + 14.0f;
            y += lb.h + 14.0f;
        } else if (b.kind == xm::BlockKind::MathBlock) {
            lb.y = y;
            lb.math = std::make_unique<xm::CompiledMathBlock>(
                xm::BuildMathBlock(g_app.dwFactory, b.text, 19.0f * g_app.zoom, docMaxW));
            lb.h = lb.math->height;
            y += lb.h + 14.0f;
        } else if (b.kind == xm::BlockKind::MermaidBlock) {
            lb.y = y;
            lb.mermaid = std::make_unique<xm::CompiledMermaid>(
                xm::BuildMermaidDiagram(g_app.dwFactory, b.text, docMaxW));
            lb.h = lb.mermaid->height;
            y += lb.h + 14.0f;
        } else if (b.kind == xm::BlockKind::Table) {
            lb.y = y;
            size_t colCount = 0;
            for (const auto& row : b.rows) colCount = std::max(colCount, row.cells.size());
            if (colCount > 0) {
                float colW = docMaxW / static_cast<float>(colCount);
                float curRY = y;
                for (size_t rIdx = 0; rIdx < b.rows.size(); ++rIdx) {
                    const auto& row = b.rows[rIdx];
                    float maxCellH = 28.0f;
                    std::vector<LaidOutCell> rowCells;
                    rowCells.reserve(colCount);
                    for (size_t c = 0; c < colCount; ++c) {
                        LaidOutCell lc;
                        lc.x = docX + static_cast<float>(c) * colW;
                        lc.y = curRY;
                        lc.w = colW;
                        lc.isHeader = row.isHeader;
                        lc.rowIdx = rIdx;
                        lc.colIdx = c;
                        if (c < row.cells.size()) {
                            DWRITE_TEXT_ALIGNMENT al = DWRITE_TEXT_ALIGNMENT_LEADING;
                            if (row.cells[c].align == xm::CellAlign::Center) al = DWRITE_TEXT_ALIGNMENT_CENTER;
                            else if (row.cells[c].align == xm::CellAlign::Right) al = DWRITE_TEXT_ALIGNMENT_TRAILING;
                            lc.layout = BuildStyledTextLayout(
                                row.cells[c].text, row.cells[c].spans, L"Segoe UI", baseFont * 0.93f,
                                row.isHeader ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                                DWRITE_FONT_STYLE_NORMAL, std::max(24.0f, colW - 18.0f), pal, al);
                            DWRITE_TEXT_METRICS tm{};
                            if (lc.layout) lc.layout->GetMetrics(&tm);
                            maxCellH = std::max(maxCellH, tm.height + 14.0f);
                        }
                        rowCells.push_back(std::move(lc));
                    }
                    for (auto& lc : rowCells) {
                        lc.h = maxCellH;
                        lb.cells.push_back(std::move(lc));
                    }
                    curRY += maxCellH;
                }
                lb.h = curRY - y;
            }
            y += lb.h + 14.0f;
        } else if (b.kind == xm::BlockKind::Image) {
            lb.y = y;
            if (HasSvgExtension(b.imageSrc)) {
                lb.svg = LoadSvgForTab(tab, b.imageSrc);
            } else {
                lb.bitmap = LoadBitmapForTab(tab, b.imageSrc);
            }
            if (lb.svg) {
                float scale = (lb.svg->width > docMaxW) ? (docMaxW / lb.svg->width) : 1.0f;
                lb.w = lb.svg->width * scale;
                lb.h = lb.svg->height * scale;
            } else if (lb.bitmap) {
                D2D1_SIZE_F sz = lb.bitmap->GetSize();
                float scale = (sz.width > docMaxW) ? (docMaxW / sz.width) : 1.0f;
                lb.w = sz.width * scale;
                lb.h = sz.height * scale;
            } else {
                lb.w = std::min(docMaxW, 480.0f);
                lb.h = 54.0f;
            }
            y += lb.h + 12.0f;
        } else if (b.kind == xm::BlockKind::Hr) {
            lb.y = y;
            lb.h = 16.0f;
            y += lb.h + 8.0f;
        }

        tab.laidBlocks.push_back(std::move(lb));
    }

    tab.contentHeight = y + 36.0f;
    float viewH = std::max(100.0f, g_app.winH - PreviewTopY(&tab) - kStatusBarH);
    tab.scrollY = std::clamp(tab.scrollY, 0.0f, std::max(0.0f, tab.contentHeight - viewH));

    if (g_app.searchVisible && !g_app.searchQuery.empty()) {
        RunSearch();
    }
}

void RunSearch() {
    g_app.searchHits.clear();
    g_app.activeSearchHit = -1;
    TabData* tab = ActiveTab();
    if (!tab || g_app.searchQuery.empty()) return;

    std::wstring qLow = xm::ToLowerAscii(g_app.searchQuery);
    // Case-insensitive search acrosslaidBlocks
    auto toLowerFull = [](const std::wstring& s) {
        std::wstring out = s;
        for (wchar_t& c : out) c = static_cast<wchar_t>(std::towlower(c));
        return out;
    };
    qLow = toLowerFull(g_app.searchQuery);

    for (size_t li = 0; li < tab->laidBlocks.size(); ++li) {
        const auto& lb = tab->laidBlocks[li];
        if (!lb.layout) continue;
        const std::wstring& txt = lb.isRawLine ? lb.rawText : tab->doc.blocks[lb.blockIdx].text;
        std::wstring low = toLowerFull(txt);
        size_t pos = 0;
        while ((pos = low.find(qLow, pos)) != std::wstring::npos) {
            g_app.searchHits.push_back({li, static_cast<uint32_t>(pos), static_cast<uint32_t>(qLow.size()), std::max(0.0f, lb.y - 60.0f)});
            pos += qLow.size();
        }
    }
    if (!g_app.searchHits.empty()) {
        g_app.activeSearchHit = 0;
        tab->scrollY = g_app.searchHits[0].scrollY;
    }
}

void JumpSearch(int delta) {
    TabData* tab = ActiveTab();
    if (!tab || g_app.searchHits.empty() || !IsPreviewPaneVisible(tab)) return;
    int total = static_cast<int>(g_app.searchHits.size());
    g_app.activeSearchHit = (g_app.activeSearchHit + delta + total) % total;
    float viewH = std::max(100.0f, g_app.winH - PreviewTopY(tab) - kStatusBarH);
    tab->scrollY = std::clamp(g_app.searchHits[g_app.activeSearchHit].scrollY,
                              0.0f, std::max(0.0f, tab->contentHeight - viewH));
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

// --- Editor Lifecycle, Sync, Search & Mode Switching ---

LRESULT CALLBACK VisualEditorProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

HWND ActiveEditorHwnd() {
    return (g_app.editorMode == EditorMode::Visual) ? g_app.hwndVisualEditor : g_app.hwndEditor;
}

void UpdateEditorFonts() {
    float scale = g_app.dpi / 96.0f;
    if (g_app.hwndEditor) {
        int hPx = -std::max(11, static_cast<int>(std::lround(14.5f * g_app.zoom * scale)));
        HFONT nf = CreateFontW(hPx, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
        if (nf) {
            SendMessageW(g_app.hwndEditor, WM_SETFONT, reinterpret_cast<WPARAM>(nf), TRUE);
            if (g_app.uiEditFont) DeleteObject(g_app.uiEditFont);
            g_app.uiEditFont = nf;
        }
    }
}

bool EnsureVisualEditorCreated() {
    if (g_app.hwndVisualEditor) return true;
    if (!g_app.hwnd) return false;
    if (!g_app.hMsftedit) {
        g_app.hMsftedit = LoadLibraryW(L"Msftedit.dll");
    }
    if (!g_app.hMsftedit) return false;

    g_app.hwndVisualEditor = CreateWindowExW(
        0, MSFTEDIT_CLASS, L"",
        WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_WANTRETURN | ES_NOHIDESEL,
        0, 0, 100, 100, g_app.hwnd,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlVisualEditId)),
        GetModuleHandleW(nullptr), nullptr);
    if (!g_app.hwndVisualEditor) return false;

    SendMessageW(g_app.hwndVisualEditor, EM_EXLIMITTEXT, 0, 0x7FFFFFFE);
    SendMessageW(g_app.hwndVisualEditor, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SCROLL | ENM_SELCHANGE);
    g_app.origVisualProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(g_app.hwndVisualEditor, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(VisualEditorProc)));
    return true;
}

std::string ReadPlainEditorUtf8() {
    if (!g_app.hwndEditor) return {};
    int len = GetWindowTextLengthW(g_app.hwndEditor);
    std::wstring buf(static_cast<size_t>(std::max(0, len)), L'\0');
    if (len > 0) GetWindowTextW(g_app.hwndEditor, buf.data(), len + 1);
    std::wstring lf;
    lf.reserve(buf.size());
    for (size_t i = 0; i < buf.size(); ++i) {
        if (buf[i] == L'\r' && i + 1 < buf.size() && buf[i + 1] == L'\n') continue;
        lf.push_back(buf[i]);
    }
    return WideToUtf8(lf);
}

int GetEditorLineCount(HWND ed) {
    if (!ed) return 1;
    int cnt = static_cast<int>(SendMessageW(ed, EM_GETLINECOUNT, 0, 0));
    return std::max(1, cnt);
}

int GetEditorTopLine(HWND ed) {
    if (!ed) return 0;
    return std::max(0, static_cast<int>(SendMessageW(ed, EM_GETFIRSTVISIBLELINE, 0, 0)));
}

int GetEditorCaretLine(HWND ed) {
    if (!ed) return 0;
    if (ed == g_app.hwndVisualEditor) {
        CHARRANGE cr{};
        SendMessageW(ed, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&cr));
        return std::max(0, static_cast<int>(SendMessageW(ed, EM_EXLINEFROMCHAR, 0, static_cast<LPARAM>(cr.cpMin))));
    }
    DWORD selStart = 0;
    SendMessageW(ed, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), 0);
    return std::max(0, static_cast<int>(SendMessageW(ed, EM_LINEFROMCHAR, static_cast<WPARAM>(selStart), 0)));
}

void ScrollEditorToLine(HWND ed, int targetLine) {
    if (!ed) return;
    int maxLine = std::max(0, GetEditorLineCount(ed) - 1);
    int clamped = std::clamp(targetLine, 0, maxLine);
    int curTop = GetEditorTopLine(ed);
    int delta = clamped - curTop;
    if (delta != 0) {
        g_app.suppressScrollSync = true;
        SendMessageW(ed, EM_LINESCROLL, 0, delta);
        g_app.suppressScrollSync = false;
    }
}

float SourceLineToPreviewY(const TabData& tab, int line) {
    if (tab.laidBlocks.empty()) return 0.0f;
    for (size_t i = 0; i < tab.laidBlocks.size(); ++i) {
        const auto& lb = tab.laidBlocks[i];
        if (lb.isRawLine) {
            if (line <= lb.rawLineNum - 1) return lb.y;
            continue;
        }
        const auto& blk = tab.doc.blocks[lb.blockIdx];
        if (blk.sourceLineStart < 0) continue;
        if (line <= blk.sourceLineEnd) {
            if (line <= blk.sourceLineStart || blk.sourceLineEnd <= blk.sourceLineStart) {
                return lb.y;
            }
            float t = static_cast<float>(line - blk.sourceLineStart) /
                      static_cast<float>(blk.sourceLineEnd - blk.sourceLineStart);
            return lb.y + std::clamp(t, 0.0f, 1.0f) * lb.h;
        }
    }
    return tab.laidBlocks.back().y;
}

int PreviewYToSourceLine(const TabData& tab, float scrollY) {
    if (tab.laidBlocks.empty()) return 0;
    for (size_t i = 0; i < tab.laidBlocks.size(); ++i) {
        const auto& lb = tab.laidBlocks[i];
        if (lb.isRawLine) {
            if (scrollY <= lb.y + lb.h) return std::max(0, lb.rawLineNum - 1);
            continue;
        }
        const auto& blk = tab.doc.blocks[lb.blockIdx];
        if (blk.sourceLineStart < 0) continue;
        if (scrollY <= lb.y + lb.h) {
            if (scrollY <= lb.y || lb.h <= 1.0f || blk.sourceLineEnd <= blk.sourceLineStart) {
                return blk.sourceLineStart;
            }
            float t = (scrollY - lb.y) / lb.h;
            return blk.sourceLineStart +
                   static_cast<int>(std::lround(std::clamp(t, 0.0f, 1.0f) * (blk.sourceLineEnd - blk.sourceLineStart)));
        }
    }
    const auto& lastLb = tab.laidBlocks.back();
    if (lastLb.isRawLine) return std::max(0, lastLb.rawLineNum - 1);
    return tab.doc.blocks[lastLb.blockIdx].sourceLineStart;
}

void SyncPreviewScrollFromEditor(bool useCaretAnchor) {
    if (g_app.suppressScrollSync) return;
    TabData* tab = ActiveTab();
    if (!tab || !tab->editMode || !g_app.editorLiveSync || !IsPreviewPaneVisible(tab)) return;
    HWND ed = ActiveEditorHwnd();
    if (!ed) return;

    float viewH = std::max(100.0f, g_app.winH - PreviewTopY(tab) - kStatusBarH);
    float maxScroll = std::max(0.0f, tab->contentHeight - viewH);
    if (maxScroll <= 0.0f) return;

    int anchorLine = useCaretAnchor ? GetEditorCaretLine(ed) : GetEditorTopLine(ed);
    float targetY = 0.0f;

    if (g_app.editorMode == EditorMode::Code) {
        targetY = SourceLineToPreviewY(*tab, anchorLine);
        if (useCaretAnchor) targetY -= viewH * 0.32f;
        else targetY -= 16.0f;
    } else {
        int totalLines = std::max(1, GetEditorLineCount(ed) - 1);
        float ratio = static_cast<float>(anchorLine) / static_cast<float>(totalLines);
        targetY = ratio * maxScroll;
        if (useCaretAnchor) targetY -= viewH * 0.25f;
    }

    float clamped = std::clamp(targetY, 0.0f, maxScroll);
    if (std::fabs(clamped - tab->scrollY) >= 1.5f) {
        g_app.suppressScrollSync = true;
        tab->scrollY = clamped;
        g_app.suppressScrollSync = false;
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
    }
}

void SyncEditorScrollFromPreview() {
    if (g_app.suppressScrollSync) return;
    TabData* tab = ActiveTab();
    if (!tab || !tab->editMode || !g_app.editorLiveSync || !IsPreviewPaneVisible(tab)) return;
    HWND ed = ActiveEditorHwnd();
    if (!ed) return;

    int targetLine = 0;
    if (g_app.editorMode == EditorMode::Code) {
        targetLine = PreviewYToSourceLine(*tab, tab->scrollY + 16.0f);
    } else {
        float viewH = std::max(100.0f, g_app.winH - PreviewTopY(tab) - kStatusBarH);
        float maxScroll = std::max(1.0f, tab->contentHeight - viewH);
        float ratio = std::clamp(tab->scrollY / maxScroll, 0.0f, 1.0f);
        targetLine = static_cast<int>(std::lround(ratio * std::max(0, GetEditorLineCount(ed) - 1)));
    }
    ScrollEditorToLine(ed, targetLine);
}

void FlushPendingEditorChanges(TabData& tab, bool forceReparse) {
    if (g_app.hwnd) KillTimer(g_app.hwnd, kEditDebounceTimerId);
    if (tab.pendingEditorFlush) {
        if (g_app.editorMode == EditorMode::Visual && g_app.hwndVisualEditor) {
            std::string rtf = xm::StreamRtfOut(g_app.hwndVisualEditor);
            tab.rawUtf8 = xm::RtfToMarkdown(rtf, tab.visualLinkMap, g_app.zoom);
        } else if (g_app.hwndEditor) {
            tab.rawUtf8 = ReadPlainEditorUtf8();
        }
        tab.dirty = (tab.rawUtf8 != tab.savedUtf8);
        tab.pendingEditorFlush = false;
    }

    if (forceReparse || IsPreviewPaneVisible(&tab)) {
        tab.doc = xm::ParseMarkdownUtf8(tab.rawUtf8);
        RelayoutTab(tab);
        SyncPreviewScrollFromEditor(true);
        SyncPreviewCaretFromEditor();
    }
    UpdateWindowTitle();
    if (g_app.hwnd) InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

// --- Bidirectional Preview <-> Editor Caret & Selection Sync ---

void InvalidatePreviewArea() {
    if (!g_app.hwnd) return;
    TabData* tab = ActiveTab();
    if (!tab || !IsPreviewPaneVisible(tab)) return;
    float scale = g_app.dpi / 96.0f;
    float viewLeft = ViewportLeftX(tab);
    float wsTop = PreviewTopY(tab);
    float wsBot = g_app.winH - kStatusBarH;
    RECT rc{
        static_cast<LONG>(std::floor(viewLeft * scale)),
        static_cast<LONG>(std::floor(wsTop * scale)),
        static_cast<LONG>(std::ceil(g_app.winW * scale)),
        static_cast<LONG>(std::ceil(wsBot * scale))
    };
    InvalidateRect(g_app.hwnd, &rc, FALSE);
}

void UpdateCaretBlinkTimer() {
    if (!g_app.hwnd) return;
    TabData* tab = ActiveTab();
    bool needBlink = (tab && tab->editMode && IsPreviewPaneVisible(tab) && IsWindowVisible(g_app.hwnd));
    if (needBlink) {
        SetTimer(g_app.hwnd, kCaretBlinkTimerId, kCaretBlinkIntervalMs, nullptr);
    } else {
        KillTimer(g_app.hwnd, kCaretBlinkTimerId);
        g_app.previewCaretBlock = -1;
        g_app.previewSelStart = 0;
        g_app.previewSelEnd = 0;
        g_app.hoverPreviewText = false;
    }
}

std::wstring GetPlainEditLineText(HWND ed, int lineIdx) {
    if (!ed || lineIdx < 0) return {};
    LRESULT charIdx = SendMessageW(ed, EM_LINEINDEX, static_cast<WPARAM>(lineIdx), 0);
    if (charIdx < 0) return {};
    LRESULT len = SendMessageW(ed, EM_LINELENGTH, static_cast<WPARAM>(charIdx), 0);
    if (len <= 0) return {};
    std::wstring buf(static_cast<size_t>(std::max<LRESULT>(4, len + 2)), L'\0');
    buf[0] = static_cast<wchar_t>(std::min<LRESULT>(len + 1, 32760));
    LRESULT copied = SendMessageW(ed, EM_GETLINE, static_cast<WPARAM>(lineIdx), reinterpret_cast<LPARAM>(buf.data()));
    buf.resize(static_cast<size_t>(std::max<LRESULT>(0, copied)));
    while (!buf.empty() && (buf.back() == L'\r' || buf.back() == L'\n')) buf.pop_back();
    return buf;
}

void BuildRenderedColumnMap(
    const std::wstring& rawLine,
    bool isCodeBlock,
    std::vector<int>& rawToRendered,
    std::vector<int>& renderedToRaw) {

    const int n = static_cast<int>(rawLine.size());
    rawToRendered.assign(static_cast<size_t>(n + 1), 0);
    renderedToRaw.clear();

    if (isCodeBlock) {
        renderedToRaw.resize(static_cast<size_t>(n + 1), 0);
        for (int i = 0; i <= n; ++i) {
            rawToRendered[i] = i;
            renderedToRaw[i] = i;
        }
        return;
    }

    int pos = 0;
    int rpos = 0;
    auto skipRange = [&](int from, int to) {
        for (int k = from; k < to; ++k) rawToRendered[k] = rpos;
        pos = to;
    };
    auto emitChar = [&](int rawIdx) {
        rawToRendered[rawIdx] = rpos;
        renderedToRaw.push_back(rawIdx);
        ++rpos;
    };

    // Strip leading block-level Markdown prefix
    int ws = 0;
    while (ws < n && (rawLine[ws] == L' ' || rawLine[ws] == L'\t')) ++ws;

    bool prefixHandled = false;
    if (ws < n && rawLine[ws] == L'#') {
        int h = ws;
        while (h < n && h - ws < 6 && rawLine[h] == L'#') ++h;
        if (h == n || rawLine[h] == L' ' || rawLine[h] == L'\t') {
            int pEnd = h;
            while (pEnd < n && (rawLine[pEnd] == L' ' || rawLine[pEnd] == L'\t')) ++pEnd;
            skipRange(0, pEnd);
            prefixHandled = true;
        }
    }
    if (!prefixHandled && ws < n && rawLine[ws] == L'>') {
        int pEnd = ws + 1;
        if (pEnd < n && rawLine[pEnd] == L' ') ++pEnd;
        skipRange(0, pEnd);
        prefixHandled = true;
    }
    if (!prefixHandled && ws + 5 <= n &&
        (rawLine[ws] == L'-' || rawLine[ws] == L'*' || rawLine[ws] == L'+') &&
        rawLine[ws + 1] == L' ' && rawLine[ws + 2] == L'[' &&
        (rawLine[ws + 3] == L' ' || rawLine[ws + 3] == L'x' || rawLine[ws + 3] == L'X') &&
        rawLine[ws + 4] == L']') {
        int pEnd = ws + 5;
        if (pEnd < n && rawLine[pEnd] == L' ') ++pEnd;
        skipRange(0, pEnd);
        prefixHandled = true;
    }
    if (!prefixHandled && ws + 1 < n &&
        (rawLine[ws] == L'-' || rawLine[ws] == L'*' || rawLine[ws] == L'+') &&
        (rawLine[ws + 1] == L' ' || rawLine[ws + 1] == L'\t')) {
        skipRange(0, ws + 2);
        prefixHandled = true;
    }
    if (!prefixHandled) {
        int d = ws;
        while (d < n && std::iswdigit(rawLine[d])) ++d;
        if (d > ws && d + 1 < n && (rawLine[d] == L'.' || rawLine[d] == L')') &&
            (rawLine[d + 1] == L' ' || rawLine[d + 1] == L'\t')) {
            skipRange(0, d + 2);
            prefixHandled = true;
        }
    }
    if (!prefixHandled && ws > 0) {
        skipRange(0, ws);
    }

    // Inline mapping
    while (pos < n) {
        wchar_t c = rawLine[pos];
        if (c == L'\\' && pos + 1 < n && std::iswpunct(rawLine[pos + 1])) {
            rawToRendered[pos] = rpos;
            emitChar(pos + 1);
            pos += 2;
            continue;
        }
        if (c == L'[') {
            size_t closeBr = rawLine.find(L']', static_cast<size_t>(pos + 1));
            if (closeBr != std::wstring::npos && closeBr + 1 < static_cast<size_t>(n) && rawLine[closeBr + 1] == L'(') {
                size_t closePar = rawLine.find(L')', closeBr + 2);
                if (closePar != std::wstring::npos) {
                    rawToRendered[pos] = rpos;
                    ++pos;
                    while (pos < static_cast<int>(closeBr)) {
                        emitChar(pos++);
                    }
                    skipRange(pos, static_cast<int>(closePar + 1));
                    continue;
                }
            }
        }
        if (c == L'`') {
            rawToRendered[pos++] = rpos;
            continue;
        }
        if (pos + 1 < n && c == L'~' && rawLine[pos + 1] == L'~') {
            skipRange(pos, pos + 2);
            continue;
        }
        if (c == L'*' || c == L'_') {
            int run = 1;
            while (pos + run < n && rawLine[pos + run] == c && run < 3) ++run;
            if (run >= 2) {
                skipRange(pos, pos + run);
                continue;
            }
            // Single * or _ used as emphasis delimiter
            bool prevAlnum = (pos > 0 && std::iswalnum(rawLine[pos - 1]));
            bool nextAlnum = (pos + 1 < n && std::iswalnum(rawLine[pos + 1]));
            if (c == L'*' || !(prevAlnum && nextAlnum)) {
                rawToRendered[pos++] = rpos;
                continue;
            }
        }
        emitChar(pos++);
    }
    rawToRendered[n] = rpos;
    renderedToRaw.push_back(n);
}

uint32_t FindLineBaseOffsetInBlock(const xm::Block& blk, HWND ed, int lineIdx, bool isVisualMode) {
    if (isVisualMode) return 0;
    if (blk.sourceLineStart < 0 || lineIdx <= blk.sourceLineStart) return 0;

    if (blk.kind == xm::BlockKind::CodeBlock || blk.kind == xm::BlockKind::MermaidBlock) {
        std::wstring firstLine = GetPlainEditLineText(ed, blk.sourceLineStart);
        int codeStartLine = blk.sourceLineStart;
        if (firstLine.rfind(L"```", 0) == 0 || firstLine.rfind(L"~~~", 0) == 0) {
            ++codeStartLine;
        }
        if (lineIdx <= codeStartLine) return 0;
        int needNl = lineIdx - codeStartLine;
        uint32_t pos = 0;
        while (pos < blk.text.size() && needNl > 0) {
            if (blk.text[pos] == L'\n') --needNl;
            ++pos;
        }
        return pos;
    }

    uint32_t acc = 0;
    std::vector<int> r2ren, ren2r;
    for (int ln = blk.sourceLineStart; ln < lineIdx; ++ln) {
        std::wstring lineTxt = GetPlainEditLineText(ed, ln);
        BuildRenderedColumnMap(lineTxt, false, r2ren, ren2r);
        int renLen = r2ren.empty() ? 0 : r2ren.back();
        if (renLen > 0) {
            acc += static_cast<uint32_t>(renLen);
            if (acc < blk.text.size()) ++acc; // soft break becomes single space
        }
    }
    return std::min<uint32_t>(acc, static_cast<uint32_t>(blk.text.size()));
}

int FindLaidBlockForEditorLine(const TabData& tab, int lineIdx, bool isVisualMode, HWND ed) {
    if (tab.laidBlocks.empty()) return -1;
    if (isVisualMode) {
        int totalEdLines = std::max(1, GetEditorLineCount(ed) - 1);
        float ratio = std::clamp(static_cast<float>(lineIdx) / static_cast<float>(totalEdLines), 0.0f, 1.0f);
        float targetY = ratio * std::max(0.0f, tab.contentHeight - 40.0f);
        int best = 0;
        for (int i = 0; i < static_cast<int>(tab.laidBlocks.size()); ++i) {
            if (tab.laidBlocks[i].y <= targetY + 12.0f) best = i;
            else break;
        }
        return best;
    }

    int best = 0;
    for (int i = 0; i < static_cast<int>(tab.laidBlocks.size()); ++i) {
        const auto& blk = tab.doc.blocks[tab.laidBlocks[i].blockIdx];
        if (blk.sourceLineStart < 0) continue;
        if (lineIdx >= blk.sourceLineStart && lineIdx <= blk.sourceLineEnd) return i;
        if (blk.sourceLineStart <= lineIdx) best = i;
    }
    return best;
}

void SyncPreviewCaretFromEditor() {
    TabData* tab = ActiveTab();
    if (!tab || !tab->editMode || !IsPreviewPaneVisible(tab)) {
        g_app.previewCaretBlock = -1;
        g_app.previewSelStart = 0;
        g_app.previewSelEnd = 0;
        return;
    }
    HWND ed = ActiveEditorHwnd();
    if (!ed || tab->laidBlocks.empty()) return;

    bool isVisual = (g_app.editorMode == EditorMode::Visual);
    LONG selA = 0, selB = 0;
    if (isVisual) {
        CHARRANGE cr{};
        SendMessageW(ed, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&cr));
        selA = cr.cpMin;
        selB = cr.cpMax;
    } else {
        DWORD sa = 0, sb = 0;
        SendMessageW(ed, EM_GETSEL, reinterpret_cast<WPARAM>(&sa), reinterpret_cast<LPARAM>(&sb));
        selA = static_cast<LONG>(sa);
        selB = static_cast<LONG>(sb);
    }

    auto charToLineAndCol = [&](LONG chPos, int& outLine, int& outCol) {
        if (isVisual) {
            outLine = std::max(0, static_cast<int>(SendMessageW(ed, EM_EXLINEFROMCHAR, 0, static_cast<LPARAM>(chPos))));
        } else {
            outLine = std::max(0, static_cast<int>(SendMessageW(ed, EM_LINEFROMCHAR, static_cast<WPARAM>(chPos), 0)));
        }
        LONG lineStart = static_cast<LONG>(SendMessageW(ed, EM_LINEINDEX, static_cast<WPARAM>(outLine), 0));
        outCol = std::max<int>(0, static_cast<int>(chPos - lineStart));
    };

    int caretLine = 0, caretRawCol = 0;
    charToLineAndCol(selB, caretLine, caretRawCol);

    int laidIdx = FindLaidBlockForEditorLine(*tab, caretLine, isVisual, ed);
    if (laidIdx < 0 || laidIdx >= static_cast<int>(tab->laidBlocks.size())) return;

    const auto& blk = tab->doc.blocks[tab->laidBlocks[laidIdx].blockIdx];
    bool isCode = (blk.kind == xm::BlockKind::CodeBlock || blk.kind == xm::BlockKind::MermaidBlock);

    auto mapPosInBlock = [&](int line, int rawCol) -> uint32_t {
        if (isVisual) {
            std::wstring vLine = GetPlainEditLineText(ed, line);
            // Strip visual bullet/task/quote symbol prefix if present
            int col = rawCol;
            if (vLine.rfind(L"\u2022 ", 0) == 0 || vLine.rfind(L"\u2610 ", 0) == 0 ||
                vLine.rfind(L"\u2611 ", 0) == 0 || vLine.rfind(L"\u2503 ", 0) == 0) {
                col = std::max(0, col - 2);
            }
            return std::min<uint32_t>(static_cast<uint32_t>(col), static_cast<uint32_t>(blk.text.size()));
        }
        std::wstring rawLine = GetPlainEditLineText(ed, line);
        std::vector<int> r2ren, ren2r;
        BuildRenderedColumnMap(rawLine, isCode, r2ren, ren2r);
        int clampedCol = std::clamp(rawCol, 0, static_cast<int>(rawLine.size()));
        uint32_t baseOff = FindLineBaseOffsetInBlock(blk, ed, line, false);
        uint32_t colOff = static_cast<uint32_t>(r2ren[static_cast<size_t>(clampedCol)]);
        return std::min<uint32_t>(baseOff + colOff, static_cast<uint32_t>(blk.text.size()));
    };

    uint32_t posB = mapPosInBlock(caretLine, caretRawCol);
    uint32_t sStart = posB, sEnd = posB;
    if (selA != selB) {
        int lineA = 0, colA = 0;
        charToLineAndCol(std::min(selA, selB), lineA, colA);
        int laidA = FindLaidBlockForEditorLine(*tab, lineA, isVisual, ed);
        if (laidA == laidIdx) {
            uint32_t posA = mapPosInBlock(lineA, colA);
            sStart = std::min(posA, posB);
            sEnd = std::max(posA, posB);
        } else if (selA < selB) {
            sStart = 0;
            sEnd = posB;
        }
    }

    g_app.previewCaretBlock = laidIdx;
    g_app.previewCaretPos = posB;
    g_app.previewSelStart = sStart;
    g_app.previewSelEnd = sEnd;
    g_app.previewCaretBlinkOn = true;
    UpdateCaretBlinkTimer();
    InvalidatePreviewArea();
}

bool HitTestPreviewText(float mx, float my, int& outLaidIdx, uint32_t& outTextPos) {
    outLaidIdx = -1;
    outTextPos = 0;
    TabData* tab = ActiveTab();
    if (!tab || !IsPreviewPaneVisible(tab) || tab->laidBlocks.empty()) return false;

    float wsTop = PreviewTopY(tab);
    float wsBot = g_app.winH - kStatusBarH;
    float viewLeft = ViewportLeftX(tab);
    if (mx < viewLeft || mx >= g_app.winW - 12.0f || my < wsTop || my > wsBot) return false;

    int bestIdx = -1;
    float bestDist = 1e9f;
    for (int i = 0; i < static_cast<int>(tab->laidBlocks.size()); ++i) {
        const auto& lb = tab->laidBlocks[i];
        float topY = wsTop + lb.y - tab->scrollY;
        float botY = topY + lb.h;
        if (my >= topY && my <= botY) {
            bestIdx = i;
            bestDist = 0.0f;
            break;
        }
        float d = (my < topY) ? (topY - my) : (my - botY);
        if (d < bestDist) {
            bestDist = d;
            bestIdx = i;
        }
    }
    if (bestIdx < 0) return false;

    const auto& lb = tab->laidBlocks[bestIdx];
    outLaidIdx = bestIdx;
    if (lb.layout) {
        float lx = mx - lb.textX;
        float ly = my - (wsTop + lb.textY - tab->scrollY);
        BOOL isTrailing = FALSE, isInside = FALSE;
        DWRITE_HIT_TEST_METRICS htm{};
        if (SUCCEEDED(lb.layout->HitTestPoint(lx, ly, &isTrailing, &isInside, &htm))) {
            outTextPos = htm.textPosition + (isTrailing ? htm.length : 0);
            uint32_t maxPos = static_cast<uint32_t>(tab->doc.blocks[lb.blockIdx].text.size());
            outTextPos = std::min(outTextPos, maxPos);
        }
    }
    return true;
}

LONG PreviewPosToEditorCharIndex(const TabData& tab, int laidIdx, uint32_t textPos) {
    HWND ed = ActiveEditorHwnd();
    if (!ed || laidIdx < 0 || laidIdx >= static_cast<int>(tab.laidBlocks.size())) return 0;

    const auto& blk = tab.doc.blocks[tab.laidBlocks[laidIdx].blockIdx];
    if (g_app.editorMode == EditorMode::Visual) {
        int totalEdLines = std::max(1, GetEditorLineCount(ed) - 1);
        float ratio = (tab.contentHeight > 40.0f)
            ? std::clamp(tab.laidBlocks[laidIdx].y / std::max(1.0f, tab.contentHeight - 40.0f), 0.0f, 1.0f)
            : 0.0f;
        int approxLine = std::clamp(static_cast<int>(std::lround(ratio * totalEdLines)), 0, totalEdLines);

        // Try matching a short snippet near approxLine for precision
        int foundLine = approxLine;
        if (!blk.text.empty()) {
            std::wstring snippet = blk.text.substr(0, std::min<size_t>(24, blk.text.size()));
            size_t nl = snippet.find(L'\n');
            if (nl != std::wstring::npos) snippet = snippet.substr(0, nl);
            if (snippet.size() >= 3) {
                int searchFrom = std::max(0, approxLine - 15);
                LONG fromChar = static_cast<LONG>(SendMessageW(ed, EM_LINEINDEX, static_cast<WPARAM>(searchFrom), 0));
                FINDTEXTEXW ft{};
                ft.chrg.cpMin = std::max<LONG>(0, fromChar);
                ft.chrg.cpMax = -1;
                ft.lpstrText = snippet.c_str();
                if (SendMessageW(ed, EM_FINDTEXTEXW, FR_DOWN, reinterpret_cast<LPARAM>(&ft)) >= 0) {
                    foundLine = std::max(0, static_cast<int>(SendMessageW(ed, EM_EXLINEFROMCHAR, 0, static_cast<LPARAM>(ft.chrgText.cpMin))));
                }
            }
        }

        LONG lineStart = static_cast<LONG>(SendMessageW(ed, EM_LINEINDEX, static_cast<WPARAM>(foundLine), 0));
        LONG lineLen = static_cast<LONG>(SendMessageW(ed, EM_LINELENGTH, static_cast<WPARAM>(lineStart), 0));
        std::wstring vLine = GetPlainEditLineText(ed, foundLine);
        int extraPrefix = 0;
        if (vLine.rfind(L"\u2022 ", 0) == 0 || vLine.rfind(L"\u2610 ", 0) == 0 ||
            vLine.rfind(L"\u2611 ", 0) == 0 || vLine.rfind(L"\u2503 ", 0) == 0) {
            extraPrefix = 2;
        }
        LONG col = std::min<LONG>(lineLen, static_cast<LONG>(textPos) + extraPrefix);
        return std::max<LONG>(0, lineStart + col);
    }

    int startLine = std::max(0, blk.sourceLineStart);
    int endLine = std::max(startLine, blk.sourceLineEnd);
    bool isCode = (blk.kind == xm::BlockKind::CodeBlock || blk.kind == xm::BlockKind::MermaidBlock);

    if (isCode) {
        std::wstring firstLine = GetPlainEditLineText(ed, startLine);
        if ((firstLine.rfind(L"```", 0) == 0 || firstLine.rfind(L"~~~", 0) == 0) && startLine < endLine) {
            ++startLine;
        }
        int targetLine = startLine;
        uint32_t col = textPos;
        uint32_t scanned = 0;
        for (int ln = startLine; ln <= endLine; ++ln) {
            std::wstring lt = GetPlainEditLineText(ed, ln);
            if (lt.rfind(L"```", 0) == 0 || lt.rfind(L"~~~", 0) == 0) break;
            uint32_t lineLen = static_cast<uint32_t>(lt.size());
            if (textPos <= scanned + lineLen || ln == endLine) {
                targetLine = ln;
                col = (textPos > scanned) ? std::min(lineLen, textPos - scanned) : 0;
                break;
            }
            scanned += lineLen + 1;
        }
        LONG lineStart = static_cast<LONG>(SendMessageW(ed, EM_LINEINDEX, static_cast<WPARAM>(targetLine), 0));
        return std::max<LONG>(0, lineStart + static_cast<LONG>(col));
    }

    std::vector<int> r2ren, ren2r;
    uint32_t acc = 0;
    int targetLine = startLine;
    int targetRawCol = 0;
    for (int ln = startLine; ln <= endLine; ++ln) {
        std::wstring lt = GetPlainEditLineText(ed, ln);
        BuildRenderedColumnMap(lt, false, r2ren, ren2r);
        int renLen = r2ren.empty() ? 0 : r2ren.back();
        if (textPos <= acc + static_cast<uint32_t>(renLen) || ln == endLine) {
            targetLine = ln;
            int localRen = std::clamp(static_cast<int>(textPos) - static_cast<int>(acc), 0, renLen);
            targetRawCol = (!ren2r.empty() && localRen < static_cast<int>(ren2r.size()))
                ? ren2r[static_cast<size_t>(localRen)]
                : static_cast<int>(lt.size());
            break;
        }
        acc += static_cast<uint32_t>(renLen);
        if (renLen > 0) ++acc;
    }

    LONG lineStart = static_cast<LONG>(SendMessageW(ed, EM_LINEINDEX, static_cast<WPARAM>(targetLine), 0));
    return std::max<LONG>(0, lineStart + static_cast<LONG>(targetRawCol));
}

void SyncEditorCaretFromPreview(
    int anchorBlock,
    uint32_t anchorPos,
    int activeBlock,
    uint32_t activePos,
    bool focusEditor) {

    TabData* tab = ActiveTab();
    if (!tab || !tab->editMode || activeBlock < 0) return;
    HWND ed = ActiveEditorHwnd();
    if (!ed) return;

    LONG charA = PreviewPosToEditorCharIndex(*tab, anchorBlock, anchorPos);
    LONG charB = PreviewPosToEditorCharIndex(*tab, activeBlock, activePos);

    g_app.suppressScrollSync = true;
    if (ed == g_app.hwndVisualEditor) {
        CHARRANGE cr{charA, charB};
        SendMessageW(ed, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&cr));
        SendMessageW(ed, EM_SCROLLCARET, 0, 0);
    } else {
        SendMessageW(ed, EM_SETSEL, static_cast<WPARAM>(charA), static_cast<LPARAM>(charB));
        SendMessageW(ed, EM_SCROLLCARET, 0, 0);
    }
    g_app.suppressScrollSync = false;

    g_app.previewCaretBlock = activeBlock;
    g_app.previewCaretPos = activePos;
    if (anchorBlock == activeBlock) {
        g_app.previewSelStart = std::min(anchorPos, activePos);
        g_app.previewSelEnd = std::max(anchorPos, activePos);
    } else {
        g_app.previewSelStart = 0;
        g_app.previewSelEnd = activePos;
    }
    g_app.previewCaretBlinkOn = true;
    UpdateCaretBlinkTimer();
    InvalidatePreviewArea();

    if (focusEditor) {
        SetFocus(ed);
    }
}

void RefreshVisualEditorAppearance(bool reloadContent) {
    if (!g_app.hwndVisualEditor) return;
    TabData* tab = ActiveTab();
    int topLine = GetEditorTopLine(g_app.hwndVisualEditor);
    CHARRANGE origSel{};
    SendMessageW(g_app.hwndVisualEditor, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&origSel));

    xm::VisualPalette vpal = GetVisualPalette(g_app.theme);
    RECT rc{};
    GetClientRect(g_app.hwndVisualEditor, &rc);
    bool centered = (tab && tab->editMode && !IsPreviewPaneVisible(tab));
    xm::ApplyVisualThemeAndMargins(
        g_app.hwndVisualEditor, vpal,
        std::max<int>(100, rc.right - rc.left),
        std::max<int>(80, rc.bottom - rc.top),
        g_app.dpi, g_app.zoom, centered);

    if (reloadContent && tab && tab->editMode) {
        std::string rtf = xm::MarkdownToRtf(tab->rawUtf8, vpal, g_app.zoom, tab->visualLinkMap);
        g_app.suppressEditChange = true;
        xm::StreamRtfIn(g_app.hwndVisualEditor, rtf);
        g_app.suppressEditChange = false;
        SendMessageW(g_app.hwndVisualEditor, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&origSel));
        ScrollEditorToLine(g_app.hwndVisualEditor, topLine);
    }
}

void RunEditorSearch(bool jumpToNearest) {
    g_app.editorSearchHits.clear();
    g_app.activeEditorSearchHit = -1;
    TabData* tab = ActiveTab();
    if (!tab || !tab->editMode || g_app.editorSearchQuery.empty()) return;

    if (g_app.editorMode == EditorMode::Visual && g_app.hwndVisualEditor) {
        g_app.editorSearchHits = xm::FindAllInRichEdit(
            g_app.hwndVisualEditor, g_app.editorSearchQuery, g_app.editorSearchCase);
    } else if (g_app.hwndEditor) {
        int len = GetWindowTextLengthW(g_app.hwndEditor);
        std::wstring text(static_cast<size_t>(std::max(0, len)), L'\0');
        if (len > 0) GetWindowTextW(g_app.hwndEditor, text.data(), len + 1);

        auto toLow = [](const std::wstring& s) {
            std::wstring out = s;
            for (wchar_t& c : out) c = static_cast<wchar_t>(std::towlower(c));
            return out;
        };
        const std::wstring& hay = g_app.editorSearchCase ? text : toLow(text);
        const std::wstring needle = g_app.editorSearchCase ? g_app.editorSearchQuery : toLow(g_app.editorSearchQuery);
        if (!needle.empty()) {
            size_t pos = 0;
            while ((pos = hay.find(needle, pos)) != std::wstring::npos) {
                g_app.editorSearchHits.emplace_back(
                    static_cast<LONG>(pos),
                    static_cast<LONG>(pos + needle.size()));
                pos += needle.size();
            }
        }
    }

    if (!g_app.editorSearchHits.empty() && jumpToNearest) {
        HWND ed = ActiveEditorHwnd();
        LONG caretPos = 0;
        if (ed == g_app.hwndVisualEditor) {
            CHARRANGE cr{};
            SendMessageW(ed, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&cr));
            caretPos = cr.cpMin;
        } else if (ed) {
            DWORD s = 0;
            SendMessageW(ed, EM_GETSEL, reinterpret_cast<WPARAM>(&s), 0);
            caretPos = static_cast<LONG>(s);
        }
        int best = 0;
        for (int i = 0; i < static_cast<int>(g_app.editorSearchHits.size()); ++i) {
            if (g_app.editorSearchHits[i].first >= caretPos) {
                best = i;
                break;
            }
        }
        g_app.activeEditorSearchHit = best;
        auto [a, b] = g_app.editorSearchHits[best];
        if (ed == g_app.hwndVisualEditor) {
            CHARRANGE r{a, b};
            SendMessageW(ed, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&r));
            SendMessageW(ed, EM_SCROLLCARET, 0, 0);
        } else if (ed) {
            SendMessageW(ed, EM_SETSEL, static_cast<WPARAM>(a), static_cast<LPARAM>(b));
            SendMessageW(ed, EM_SCROLLCARET, 0, 0);
        }
        SyncPreviewScrollFromEditor(true);
        SyncPreviewCaretFromEditor();
    }
}

void JumpEditorSearch(int delta) {
    TabData* tab = ActiveTab();
    if (!tab || !tab->editMode || g_app.editorSearchHits.empty()) return;
    int total = static_cast<int>(g_app.editorSearchHits.size());
    if (g_app.activeEditorSearchHit < 0) g_app.activeEditorSearchHit = 0;
    else g_app.activeEditorSearchHit = (g_app.activeEditorSearchHit + delta + total) % total;

    auto [a, b] = g_app.editorSearchHits[g_app.activeEditorSearchHit];
    HWND ed = ActiveEditorHwnd();
    if (ed == g_app.hwndVisualEditor) {
        CHARRANGE r{a, b};
        SendMessageW(ed, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&r));
        SendMessageW(ed, EM_SCROLLCARET, 0, 0);
    } else if (ed) {
        SendMessageW(ed, EM_SETSEL, static_cast<WPARAM>(a), static_cast<LPARAM>(b));
        SendMessageW(ed, EM_SCROLLCARET, 0, 0);
    }
    SyncPreviewScrollFromEditor(true);
    SyncPreviewCaretFromEditor();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void OpenEditorSearch() {
    TabData* tab = ActiveTab();
    if (!tab || !tab->editMode) return;
    g_app.editorSearchVisible = true;
    g_app.searchVisible = false;
    g_app.searchHits.clear();

    // Pre-fill from current single-line selection if small
    HWND ed = ActiveEditorHwnd();
    if (ed && g_app.hwndEditorSearch) {
        std::wstring selText;
        if (ed == g_app.hwndVisualEditor) {
            CHARRANGE cr{};
            SendMessageW(ed, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&cr));
            if (cr.cpMax > cr.cpMin && cr.cpMax - cr.cpMin <= 120) {
                std::wstring buf(static_cast<size_t>(cr.cpMax - cr.cpMin + 1), L'\0');
                TEXTRANGEW tr{cr, buf.data()};
                LRESULT got = SendMessageW(ed, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&tr));
                if (got > 0) {
                    buf.resize(static_cast<size_t>(got));
                    selText = std::move(buf);
                }
            }
        } else {
            DWORD s = 0, e = 0;
            SendMessageW(ed, EM_GETSEL, reinterpret_cast<WPARAM>(&s), reinterpret_cast<LPARAM>(&e));
            if (e > s && e - s <= 120) {
                int len = GetWindowTextLengthW(ed);
                std::wstring all(static_cast<size_t>(std::max(0, len)), L'\0');
                if (len > 0) {
                    GetWindowTextW(ed, all.data(), len + 1);
                    if (e <= all.size()) selText = all.substr(s, e - s);
                }
            }
        }
        if (!selText.empty() && selText.find(L'\n') == std::wstring::npos && selText.find(L'\r') == std::wstring::npos) {
            g_app.editorSearchQuery = selText;
            g_app.suppressEditChange = true;
            SetWindowTextW(g_app.hwndEditorSearch, selText.c_str());
            g_app.suppressEditChange = false;
        }
    }

    RefreshControlsGeometry();
    if (g_app.hwndEditorSearch) {
        SetFocus(g_app.hwndEditorSearch);
        SendMessageW(g_app.hwndEditorSearch, EM_SETSEL, 0, -1);
    }
    RunEditorSearch(false);
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

// --- Tab & File Management ---

void OpenFileInTab(const std::wstring& rawPath, bool isReload) {
    std::wstring fullPath = ResolveFullPath(rawPath);
    if (fullPath.empty() || IsDirectoryPath(fullPath)) return;

    int existingIdx = -1;
    for (int i = 0; i < static_cast<int>(g_app.tabs.size()); ++i) {
        if (_wcsicmp(g_app.tabs[i]->path.c_str(), fullPath.c_str()) == 0) {
            existingIdx = i;
            break;
        }
    }

    if (isReload && existingIdx == -1) return;

    std::string utf8;
    if (!ReadUtf8File(fullPath, utf8)) return;

    if (existingIdx >= 0) {
        TabData* tab = g_app.tabs[existingIdx].get();
        if (isReload && tab->dirty) return;
        tab->rawUtf8 = std::move(utf8);
        tab->savedUtf8 = tab->rawUtf8;
        tab->dirty = false;
        tab->stamp = QueryFileStamp(fullPath);
        tab->doc = xm::ParseMarkdownUtf8(tab->rawUtf8);
        tab->ClearBitmaps();
        tab->svgCache.clear();
        tab->laidWidth = -1.0f;
        g_app.activeTabIdx = existingIdx;
        if (tab->editMode) {
            SyncEditorTextFromTab(*tab);
        }
        RelayoutTab(*tab);
        UpdateWindowTitle();
        RefreshControlsGeometry();
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
        return;
    }

    auto tab = std::make_unique<TabData>();
    tab->id = g_app.nextTabId++;
    tab->path = fullPath;
    tab->name = GetFileNameOnly(fullPath);
    tab->dir = GetParentDir(fullPath);
    tab->rawUtf8 = std::move(utf8);
    tab->savedUtf8 = tab->rawUtf8;
    tab->stamp = QueryFileStamp(fullPath);
    tab->doc = xm::ParseMarkdownUtf8(tab->rawUtf8);

    g_app.tabs.push_back(std::move(tab));
    g_app.activeTabIdx = static_cast<int>(g_app.tabs.size()) - 1;
    RelayoutTab(*ActiveTab());
    UpdateWindowTitle();
    RefreshControlsGeometry();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void ActivateTab(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g_app.tabs.size())) return;
    if (TabData* prev = ActiveTab()) {
        if (prev->editMode) FlushPendingEditorChanges(*prev, false);
    }
    g_app.activeTabIdx = idx;
    g_app.popoverVisible = false;
    g_app.editorSearchHits.clear();
    g_app.activeEditorSearchHit = -1;
    TabData* tab = ActiveTab();
    if (tab) {
        if (tab->editMode) {
            SyncEditorTextFromTab(*tab);
        }
        RelayoutTab(*tab);
    }
    UpdateWindowTitle();
    RefreshControlsGeometry();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void CloseTab(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g_app.tabs.size())) return;
    if (idx == g_app.activeTabIdx && g_app.tabs[idx]->editMode) {
        FlushPendingEditorChanges(*g_app.tabs[idx], false);
    }
    if (g_app.tabs[idx]->dirty) {
        int ans = MessageBoxW(
            g_app.hwnd,
            (L"\"" + g_app.tabs[idx]->name + L"\" có thay đổi chưa lưu. Bạn có chắc muốn đóng thẻ này?").c_str(),
            kAppTitle,
            MB_YESNO | MB_ICONQUESTION);
        if (ans != IDYES) return;
    }
    g_app.tabs.erase(g_app.tabs.begin() + idx);
    if (g_app.tabs.empty()) {
        g_app.activeTabIdx = -1;
    } else if (g_app.activeTabIdx >= static_cast<int>(g_app.tabs.size())) {
        g_app.activeTabIdx = static_cast<int>(g_app.tabs.size()) - 1;
    }
    if (TabData* tab = ActiveTab()) {
        if (tab->editMode) SyncEditorTextFromTab(*tab);
        RelayoutTab(*tab);
    }
    UpdateWindowTitle();
    RefreshControlsGeometry();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void SaveActiveTab() {
    TabData* tab = ActiveTab();
    if (!tab) return;
    if (tab->editMode) {
        FlushPendingEditorChanges(*tab, false);
    }
    if (WriteUtf8File(tab->path, tab->rawUtf8)) {
        tab->savedUtf8 = tab->rawUtf8;
        tab->dirty = false;
        tab->stamp = QueryFileStamp(tab->path);
        UpdateWindowTitle();
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
    } else {
        MessageBoxW(g_app.hwnd, L"Không thể lưu tệp xuống đĩa.", kAppTitle, MB_ICONERROR | MB_OK);
    }
}

void SyncEditorTextFromTab(TabData& tab) {
    if (g_app.editorMode == EditorMode::Visual) {
        if (!EnsureVisualEditorCreated()) return;
        xm::VisualPalette vpal = GetVisualPalette(g_app.theme);
        std::string rtf = xm::MarkdownToRtf(tab.rawUtf8, vpal, g_app.zoom, tab.visualLinkMap);
        g_app.suppressEditChange = true;
        xm::StreamRtfIn(g_app.hwndVisualEditor, rtf);
        g_app.suppressEditChange = false;
        RefreshVisualEditorAppearance(false);
        return;
    }
    if (!g_app.hwndEditor) return;
    std::wstring w = xm::Utf8ToWide(tab.rawUtf8.data(), tab.rawUtf8.size());
    std::wstring crlf;
    crlf.reserve(w.size() + 64);
    for (size_t i = 0; i < w.size(); ++i) {
        if (w[i] == L'\n' && (i == 0 || w[i - 1] != L'\r')) crlf.push_back(L'\r');
        crlf.push_back(w[i]);
    }
    g_app.suppressEditChange = true;
    SetWindowTextW(g_app.hwndEditor, crlf.c_str());
    g_app.suppressEditChange = false;
}

void ToggleEditMode() {
    TabData* tab = ActiveTab();
    if (!tab) return;
    if (tab->editMode) {
        FlushPendingEditorChanges(*tab, true);
        tab->editMode = false;
        g_app.editorSearchVisible = false;
    } else {
        int targetLine = PreviewYToSourceLine(*tab, tab->scrollY + 16.0f);
        tab->rawMode = false;
        tab->editMode = true;
        SyncEditorTextFromTab(*tab);
        RefreshControlsGeometry();
        if (g_app.editorMode == EditorMode::Code && g_app.hwndEditor) {
            ScrollEditorToLine(g_app.hwndEditor, targetLine);
        } else if (g_app.editorMode == EditorMode::Visual && g_app.hwndVisualEditor) {
            float viewH = std::max(100.0f, g_app.winH - PreviewTopY(tab) - kStatusBarH);
            float maxS = std::max(1.0f, tab->contentHeight - viewH);
            float ratio = std::clamp(tab->scrollY / maxS, 0.0f, 1.0f);
            int vLine = static_cast<int>(std::lround(ratio * std::max(0, GetEditorLineCount(g_app.hwndVisualEditor) - 1)));
            ScrollEditorToLine(g_app.hwndVisualEditor, vLine);
        }
    }
    RelayoutTab(*tab);
    RefreshControlsGeometry();
    if (tab->editMode) {
        HWND ed = ActiveEditorHwnd();
        if (ed) SetFocus(ed);
        SyncPreviewCaretFromEditor();
    } else {
        SetFocus(g_app.hwnd);
    }
    UpdateCaretBlinkTimer();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void ToggleRawMode() {
    TabData* tab = ActiveTab();
    if (!tab) return;
    int targetLine = 0;
    if (tab->editMode) {
        if (HWND ed = ActiveEditorHwnd()) {
            targetLine = GetEditorTopLine(ed);
        }
        FlushPendingEditorChanges(*tab, true);
        tab->editMode = false;
        g_app.editorSearchVisible = false;
        tab->rawMode = true;
    } else {
        targetLine = PreviewYToSourceLine(*tab, tab->scrollY + 16.0f);
        tab->rawMode = !tab->rawMode;
    }
    RelayoutTab(*tab);
    RefreshControlsGeometry();
    float viewH = std::max(100.0f, g_app.winH - PreviewTopY(tab) - kStatusBarH);
    float targetY = SourceLineToPreviewY(*tab, targetLine) - 12.0f;
    tab->scrollY = std::clamp(targetY, 0.0f, std::max(0.0f, tab->contentHeight - viewH));
    SetFocus(g_app.hwnd);
    UpdateCaretBlinkTimer();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void SwitchEditorMode(EditorMode newMode) {
    if (g_app.editorMode == newMode) return;
    TabData* tab = ActiveTab();
    float scrollRatio = 0.0f;
    if (tab && tab->editMode) {
        if (HWND curEd = ActiveEditorHwnd()) {
            int maxL = std::max(1, GetEditorLineCount(curEd) - 1);
            scrollRatio = std::clamp(static_cast<float>(GetEditorTopLine(curEd)) / static_cast<float>(maxL), 0.0f, 1.0f);
        }
        FlushPendingEditorChanges(*tab, false);
    }
    g_app.editorMode = newMode;
    RegWriteDword(kRegEditorModeValue, static_cast<DWORD>(newMode));
    if (tab && tab->editMode) {
        SyncEditorTextFromTab(*tab);
        RelayoutTab(*tab);
        RefreshControlsGeometry();
        if (HWND nextEd = ActiveEditorHwnd()) {
            int nextMax = std::max(0, GetEditorLineCount(nextEd) - 1);
            ScrollEditorToLine(nextEd, static_cast<int>(std::lround(scrollRatio * nextMax)));
            SetFocus(nextEd);
        }
        if (g_app.editorSearchVisible) RunEditorSearch(false);
        SyncPreviewCaretFromEditor();
    }
    UpdateCaretBlinkTimer();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void ToggleEditorPreview() {
    TabData* tab = ActiveTab();
    if (!tab || !tab->editMode) return;
    if (g_app.editorMode == EditorMode::Code) {
        g_app.editorShowPreview = !g_app.editorShowPreview;
        RegWriteDword(kRegEditorPreviewValue, g_app.editorShowPreview ? 1 : 0);
    } else {
        g_app.visualShowPreview = !g_app.visualShowPreview;
    }
    if (IsPreviewPaneVisible(tab)) {
        FlushPendingEditorChanges(*tab, true);
    } else {
        RefreshControlsGeometry();
        UpdateCaretBlinkTimer();
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
        return;
    }
    RefreshControlsGeometry();
    SyncPreviewScrollFromEditor(false);
    SyncPreviewCaretFromEditor();
    UpdateCaretBlinkTimer();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void ToggleEditorLiveSync() {
    g_app.editorLiveSync = !g_app.editorLiveSync;
    RegWriteDword(kRegEditorLiveSyncValue, g_app.editorLiveSync ? 1 : 0);
    if (g_app.editorLiveSync) {
        SyncPreviewScrollFromEditor(false);
    }
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void RevertActiveTabEdits() {
    TabData* tab = ActiveTab();
    if (!tab || !tab->dirty) return;
    int ans = MessageBoxW(
        g_app.hwnd,
        L"Hoàn tác toàn bộ thay đổi chưa lưu về phiên bản trên đĩa?",
        kAppTitle,
        MB_YESNO | MB_ICONQUESTION);
    if (ans != IDYES) return;

    KillTimer(g_app.hwnd, kEditDebounceTimerId);
    tab->pendingEditorFlush = false;
    tab->rawUtf8 = tab->savedUtf8;
    tab->dirty = false;
    tab->doc = xm::ParseMarkdownUtf8(tab->rawUtf8);
    if (tab->editMode) SyncEditorTextFromTab(*tab);
    RelayoutTab(*tab);
    UpdateWindowTitle();
    RefreshControlsGeometry();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void TriggerCopyFeedback(bool isDoc, int codeIdx) {
    g_app.copiedDocFeedback = isDoc;
    g_app.copiedCodeBlockIdx = codeIdx;
    if (g_app.hwnd) {
        SetTimer(g_app.hwnd, kCopyFeedbackTimerId, kCopyFeedbackMs, nullptr);
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
    }
}

void CopyActiveDocumentOrSelection() {
    TabData* tab = ActiveTab();
    if (!tab) return;
    if (tab->editMode) {
        HWND ed = ActiveEditorHwnd();
        if (ed == g_app.hwndVisualEditor) {
            CHARRANGE cr{};
            SendMessageW(ed, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&cr));
            if (cr.cpMax > cr.cpMin) {
                std::wstring buf(static_cast<size_t>(cr.cpMax - cr.cpMin + 1), L'\0');
                TEXTRANGEW tr{cr, buf.data()};
                LRESULT got = SendMessageW(ed, EM_GETTEXTRANGE, 0, reinterpret_cast<LPARAM>(&tr));
                if (got > 0) {
                    buf.resize(static_cast<size_t>(got));
                    CopyTextToClipboard(buf);
                    TriggerCopyFeedback(true, -1);
                    return;
                }
            }
        } else if (ed == g_app.hwndEditor) {
            DWORD s = 0, e = 0;
            SendMessageW(ed, EM_GETSEL, reinterpret_cast<WPARAM>(&s), reinterpret_cast<LPARAM>(&e));
            if (e > s) {
                int len = GetWindowTextLengthW(ed);
                std::wstring all(static_cast<size_t>(std::max(0, len)), L'\0');
                if (len > 0) {
                    GetWindowTextW(ed, all.data(), len + 1);
                    if (e <= all.size()) {
                        CopyTextToClipboard(all.substr(s, e - s));
                        TriggerCopyFeedback(true, -1);
                        return;
                    }
                }
            }
        }
        FlushPendingEditorChanges(*tab, false);
    }
    CopyTextToClipboard(xm::Utf8ToWide(tab->rawUtf8.data(), tab->rawUtf8.size()));
    TriggerCopyFeedback(true, -1);
}

void ToggleTaskCheckboxInTab(TabData& tab, int laidIdx) {
    if (laidIdx < 0 || laidIdx >= static_cast<int>(tab.laidBlocks.size())) return;
    if (tab.editMode && tab.pendingEditorFlush) {
        FlushPendingEditorChanges(tab, false);
    }
    if (laidIdx >= static_cast<int>(tab.laidBlocks.size())) return;
    const auto& blk = tab.doc.blocks[tab.laidBlocks[laidIdx].blockIdx];
    if (blk.kind != xm::BlockKind::ListItem || !blk.isTask || blk.sourceLineStart < 0) return;

    int targetLine = blk.sourceLineStart;
    size_t lineStart = 0;
    int curLine = 0;
    while (curLine < targetLine && lineStart < tab.rawUtf8.size()) {
        if (tab.rawUtf8[lineStart] == '\n') ++curLine;
        ++lineStart;
    }
    if (curLine != targetLine || lineStart >= tab.rawUtf8.size()) return;

    size_t lineEnd = tab.rawUtf8.find('\n', lineStart);
    if (lineEnd == std::string::npos) lineEnd = tab.rawUtf8.size();

    size_t p = lineStart;
    while (p < lineEnd && (tab.rawUtf8[p] == ' ' || tab.rawUtf8[p] == '\t')) ++p;
    if (p + 5 < lineEnd &&
        (tab.rawUtf8[p] == '-' || tab.rawUtf8[p] == '*' || tab.rawUtf8[p] == '+') &&
        tab.rawUtf8[p + 1] == ' ' && tab.rawUtf8[p + 2] == '[' &&
        (tab.rawUtf8[p + 3] == ' ' || tab.rawUtf8[p + 3] == 'x' || tab.rawUtf8[p + 3] == 'X') &&
        tab.rawUtf8[p + 4] == ']') {
        tab.rawUtf8[p + 3] = (tab.rawUtf8[p + 3] == ' ') ? 'x' : ' ';
    } else {
        return;
    }

    tab.dirty = (tab.rawUtf8 != tab.savedUtf8);
    tab.doc = xm::ParseMarkdownUtf8(tab.rawUtf8);
    RelayoutTab(tab);
    if (tab.editMode) {
        HWND ed = ActiveEditorHwnd();
        int topLine = GetEditorTopLine(ed);
        SyncEditorTextFromTab(tab);
        ScrollEditorToLine(ed, topLine);
    }
    UpdateWindowTitle();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

void OpenFileDialogMulti() {
    std::vector<wchar_t> buf(32768, L'\0');
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter = L"Markdown Files (*.md;*.markdown;*.mdown;*.mkd)\0*.md;*.markdown;*.mdown;*.mkd\0Text Files (*.txt)\0*.txt\0All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = static_cast<DWORD>(buf.size());
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;

    const wchar_t* p = buf.data();
    std::wstring first = p;
    p += first.size() + 1;
    if (*p == L'\0') {
        OpenFileInTab(first, false);
    } else {
        while (*p != L'\0') {
            std::wstring fn = p;
            p += fn.size() + 1;
            OpenFileInTab(first + L"\\" + fn, false);
        }
    }
}

void RefreshControlsGeometry() {
    float scale = g_app.dpi / 96.0f;
    TabData* tab = ActiveTab();
    bool inEdit = (tab && tab->editMode);

    float left = g_app.tocVisible ? kTocW : 0.0f;
    float edW = EditorPaneWidth(tab);
    float edTop = PreviewTopY(tab) + ((inEdit && g_app.editorSearchVisible) ? kEditorFindH : 0.0f);
    float edH = std::max(80.0f, g_app.winH - edTop - kStatusBarH);

    if (g_app.hwndEditor) {
        if (inEdit && g_app.editorMode == EditorMode::Code) {
            SetWindowPos(g_app.hwndEditor, nullptr,
                         static_cast<int>(left * scale),
                         static_cast<int>(edTop * scale),
                         static_cast<int>(edW * scale),
                         static_cast<int>(edH * scale),
                         SWP_NOZORDER | SWP_SHOWWINDOW);
        } else {
            ShowWindow(g_app.hwndEditor, SW_HIDE);
        }
    }

    if (g_app.hwndVisualEditor) {
        if (inEdit && g_app.editorMode == EditorMode::Visual) {
            int pxW = static_cast<int>(edW * scale);
            int pxH = static_cast<int>(edH * scale);
            SetWindowPos(g_app.hwndVisualEditor, nullptr,
                         static_cast<int>(left * scale),
                         static_cast<int>(edTop * scale),
                         pxW, pxH,
                         SWP_NOZORDER | SWP_SHOWWINDOW);
            xm::ApplyVisualThemeAndMargins(
                g_app.hwndVisualEditor, GetVisualPalette(g_app.theme),
                std::max(100, pxW), std::max(80, pxH),
                g_app.dpi, g_app.zoom, !IsPreviewPaneVisible(tab));
        } else {
            ShowWindow(g_app.hwndVisualEditor, SW_HIDE);
        }
    }

    if (g_app.hwndEditorSearch) {
        if (inEdit && g_app.editorSearchVisible) {
            float barY = PreviewTopY(tab);
            float inpX = left + 8.0f;
            float inpW = std::max(90.0f, edW - 144.0f);
            SetWindowPos(g_app.hwndEditorSearch, nullptr,
                         static_cast<int>(inpX * scale),
                         static_cast<int>((barY + 4.0f) * scale),
                         static_cast<int>(inpW * scale),
                         static_cast<int>(24.0f * scale),
                         SWP_NOZORDER | SWP_SHOWWINDOW);
        } else {
            ShowWindow(g_app.hwndEditorSearch, SW_HIDE);
        }
    }

    if (g_app.hwndSearch) {
        if (g_app.searchVisible && tab && IsPreviewPaneVisible(tab)) {
            float sw = 210.0f;
            float sx = g_app.winW - 315.0f;
            float sy = PreviewTopY(tab) + 12.0f;
            SetWindowPos(g_app.hwndSearch, nullptr,
                         static_cast<int>(sx * scale),
                         static_cast<int>(sy * scale),
                         static_cast<int>(sw * scale),
                         static_cast<int>(24.0f * scale),
                         SWP_NOZORDER | SWP_SHOWWINDOW);
        } else {
            ShowWindow(g_app.hwndSearch, SW_HIDE);
        }
    }
}

// --- Tray & Resource Monitor ---

void AddTrayIcon() {
    if (g_app.trayAdded || !g_app.hwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_app.hwnd;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = kTrayCallbackMsg;
    nid.hIcon = static_cast<HICON>(LoadImageW(
        GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    if (!nid.hIcon) nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcsncpy(nid.szTip, kAppTitle, sizeof(nid.szTip) / sizeof(wchar_t) - 1);
    if (Shell_NotifyIconW(NIM_ADD, &nid)) g_app.trayAdded = true;
}

void RemoveTrayIcon() {
    if (!g_app.trayAdded || !g_app.hwnd) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_app.hwnd;
    nid.uID = kTrayIconId;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g_app.trayAdded = false;
}

void HandleLiveReloadTick() {
    TabData* tab = ActiveTab();
    if (!tab || tab->path.empty() || !IsWindowVisible(g_app.hwnd)) return;
    FileStamp cur = QueryFileStamp(tab->path);
    if (cur.valid && !StampsEqual(cur, tab->stamp)) {
        OpenFileInTab(tab->path, true);
    }
}

void ShowAndFocusWindow() {
    ShowWindow(g_app.hwnd, SW_SHOW);
    if (IsIconic(g_app.hwnd)) ShowWindow(g_app.hwnd, SW_RESTORE);
    SetForegroundWindow(g_app.hwnd);
    RemoveTrayIcon();
    HandleLiveReloadTick();
    InvalidateRect(g_app.hwnd, nullptr, FALSE);
}

uint64_t FtToU64(const FILETIME& ft) {
    ULARGE_INTEGER ui{};
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    return ui.QuadPart;
}

void UpdateSelfStats() {
    if (!g_app.hwnd || !IsWindowVisible(g_app.hwnd)) {
        g_app.prevWall100ns = 0;
        g_app.prevProcTime100ns = 0;
        return;
    }

    static auto ntQueryInfo = []() -> NtQueryInformationProcessFn {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll) return nullptr;
        return reinterpret_cast<NtQueryInformationProcessFn>(
            reinterpret_cast<void*>(GetProcAddress(ntdll, "NtQueryInformationProcess")));
    }();

    HANDLE self = GetCurrentProcess();
    if (ntQueryInfo) {
        VmCountersEx2 vmc2{};
        ULONG retLen = 0;
        if (ntQueryInfo(self, 3, &vmc2, sizeof(vmc2), &retLen) >= 0) {
            SIZE_T bytes = vmc2.PrivateWorkingSetSize > 0 ? vmc2.PrivateWorkingSetSize : vmc2.WorkingSetSize;
            g_app.ramMb = static_cast<double>(bytes) / (1024.0 * 1024.0);
        }
    }

    FILETIME wallFt{}, c{}, e{}, k{}, u{};
    GetSystemTimeAsFileTime(&wallFt);
    uint64_t nowWall = FtToU64(wallFt);
    if (GetProcessTimes(self, &c, &e, &k, &u)) {
        uint64_t nowProc = FtToU64(k) + FtToU64(u);
        if (g_app.prevWall100ns != 0 && nowWall > g_app.prevWall100ns && nowProc >= g_app.prevProcTime100ns) {
            uint64_t dw = nowWall - g_app.prevWall100ns;
            uint64_t dp = nowProc - g_app.prevProcTime100ns;
            g_app.cpuPercent = std::clamp(
                (100.0 * static_cast<double>(dp)) / (static_cast<double>(dw) * g_app.cpuCount),
                0.0, 100.0);
        }
        g_app.prevProcTime100ns = nowProc;
    }
    g_app.prevWall100ns = nowWall;

    // Redraw only status bar strip cleanly
    float scale = g_app.dpi / 96.0f;
    RECT sb{0, static_cast<LONG>((g_app.winH - kStatusBarH) * scale),
            static_cast<LONG>(g_app.winW * scale), static_cast<LONG>(g_app.winH * scale)};
    InvalidateRect(g_app.hwnd, &sb, FALSE);
}

// --- Drawing Helpers ---

enum class BtnIcon {
    None,
    Search,
    Copy,
    Settings,
    Raw
};

void DrawButtonIcon(BtnIcon icon, float cx, float cy, float sz, D2D1_COLOR_F color) {
    if (!g_app.rt || !g_app.brush || icon == BtnIcon::None) return;
    g_app.brush->SetColor(color);

    if (icon == BtnIcon::Search) {
        // Hollow circular magnifying glass + 45 deg diagonal handle
        float r = sz * 0.31f;
        float lx = cx - sz * 0.12f;
        float ly = cy - sz * 0.12f;
        g_app.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(lx, ly), r, r), g_app.brush, 1.5f);
        float k = 0.70710678f;
        float hx1 = lx + r * k;
        float hy1 = ly + r * k;
        float hx2 = cx + sz * 0.43f;
        float hy2 = cy + sz * 0.43f;
        g_app.rt->DrawLine(D2D1::Point2F(hx1, hy1), D2D1::Point2F(hx2, hy2), g_app.brush, 1.75f);
        return;
    }

    if (icon == BtnIcon::Copy) {
        // Two simple offset overlapping parallel squares
        float sq = sz * 0.56f;
        float d = sz * 0.24f;
        float fx1 = cx - sq * 0.5f + d * 0.5f;
        float fy1 = cy - sq * 0.5f + d * 0.5f;
        float fx2 = fx1 + sq;
        float fy2 = fy1 + sq;
        float bx1 = fx1 - d;
        float by1 = fy1 - d;
        float bx2 = bx1 + sq;
        float by2 = by1 + sq;

        // Visible L-silhouette of the back square (top-left offset) so it stays crisp on any background
        if (g_app.d2dFactory) {
            ID2D1PathGeometry* pg = nullptr;
            if (SUCCEEDED(g_app.d2dFactory->CreatePathGeometry(&pg)) && pg) {
                ID2D1GeometrySink* sink = nullptr;
                if (SUCCEEDED(pg->Open(&sink)) && sink) {
                    sink->BeginFigure(D2D1::Point2F(bx2, fy1), D2D1_FIGURE_BEGIN_HOLLOW);
                    sink->AddLine(D2D1::Point2F(bx2, by1));
                    sink->AddLine(D2D1::Point2F(bx1, by1));
                    sink->AddLine(D2D1::Point2F(bx1, by2));
                    sink->AddLine(D2D1::Point2F(fx1, by2));
                    sink->EndFigure(D2D1_FIGURE_END_OPEN);
                    sink->Close();
                    sink->Release();
                }
                g_app.rt->DrawGeometry(pg, g_app.brush, 1.35f);
                pg->Release();
            }
        }
        g_app.rt->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(fx1, fy1, fx2, fy2), 1.2f, 1.2f), g_app.brush, 1.35f);
        return;
    }

    if (icon == BtnIcon::Settings) {
        // Airy gear: crisp hollow ring + 6 outward radial teeth so it never muddies at 100% DPI
        float rRing = sz * 0.25f;
        float rToothIn = sz * 0.29f;
        float rToothOut = sz * 0.45f;
        g_app.rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rRing, rRing), g_app.brush, 1.55f);
        const int nTeeth = 6;
        const float twoPi = 6.2831853f;
        for (int i = 0; i < nTeeth; ++i) {
            float a = i * (twoPi / static_cast<float>(nTeeth)) - 1.5707963f;
            float cs = std::cos(a);
            float sn = std::sin(a);
            g_app.rt->DrawLine(
                D2D1::Point2F(cx + rToothIn * cs, cy + rToothIn * sn),
                D2D1::Point2F(cx + rToothOut * cs, cy + rToothOut * sn),
                g_app.brush, 1.65f);
        }
        return;
    }

    if (icon == BtnIcon::Raw) {
        // Crisp </> vector icon for Raw source toggle
        float mid = sz * 0.16f;
        float wing = sz * 0.43f;
        float hh = sz * 0.27f;
        // Left chevron <
        g_app.rt->DrawLine(D2D1::Point2F(cx - wing, cy), D2D1::Point2F(cx - mid, cy - hh), g_app.brush, 1.45f);
        g_app.rt->DrawLine(D2D1::Point2F(cx - wing, cy), D2D1::Point2F(cx - mid, cy + hh), g_app.brush, 1.45f);
        // Right chevron >
        g_app.rt->DrawLine(D2D1::Point2F(cx + wing, cy), D2D1::Point2F(cx + mid, cy - hh), g_app.brush, 1.45f);
        g_app.rt->DrawLine(D2D1::Point2F(cx + wing, cy), D2D1::Point2F(cx + mid, cy + hh), g_app.brush, 1.45f);
        // Center slash /
        g_app.rt->DrawLine(D2D1::Point2F(cx + sz * 0.09f, cy - sz * 0.36f),
                           D2D1::Point2F(cx - sz * 0.09f, cy + sz * 0.36f), g_app.brush, 1.45f);
        return;
    }
}

void DrawTextSimple(
    const std::wstring& txt,
    D2D1_RECT_F rect,
    float fontSize,
    D2D1_COLOR_F color,
    DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL,
    DWRITE_TEXT_ALIGNMENT hAlign = DWRITE_TEXT_ALIGNMENT_LEADING,
    DWRITE_PARAGRAPH_ALIGNMENT vAlign = DWRITE_PARAGRAPH_ALIGNMENT_CENTER,
    const wchar_t* font = L"Segoe UI") {

    if (!g_app.dwFactory || !g_app.rt || !g_app.brush || txt.empty()) return;
    IDWriteTextFormat* fmt = nullptr;
    g_app.dwFactory->CreateTextFormat(font, nullptr, weight, DWRITE_FONT_STYLE_NORMAL,
                                      DWRITE_FONT_STRETCH_NORMAL, fontSize, L"vi-VN", &fmt);
    if (!fmt) return;
    fmt->SetTextAlignment(hAlign);
    fmt->SetParagraphAlignment(vAlign);
    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    fmt->SetTrimming(&trim, nullptr);

    g_app.brush->SetColor(color);
    g_app.rt->DrawText(txt.c_str(), static_cast<UINT32>(txt.size()), fmt, rect, g_app.brush);
    fmt->Release();
}

void RenderFrame(HDC paintDc, const RECT& paintRect) {
    if (!EnsureDeviceResources() || !paintDc) return;
    RECT clientRc{};
    GetClientRect(g_app.hwnd, &clientRc);
    UINT pxW = static_cast<UINT>(std::max<LONG>(1, clientRc.right - clientRc.left));
    UINT pxH = static_cast<UINT>(std::max<LONG>(1, clientRc.bottom - clientRc.top));
    if (!EnsureBackBuffer(paintDc, pxW, pxH)) return;

    RECT bindRc{0, 0, static_cast<LONG>(pxW), static_cast<LONG>(pxH)};
    if (FAILED(g_app.rt->BindDC(g_app.memDc, &bindRc))) {
        DiscardDeviceResources();
        return;
    }

    const Palette pal = GetPalette(g_app.theme);
    g_app.hitRects.clear();

    g_app.rt->BeginDraw();
    g_app.rt->Clear(pal.bg);

    auto addButton = [&](D2D1_RECT_F r, HitKind kind, const std::wstring& label,
                         bool active = false, int param = 0, float fontSize = 12.0f,
                         BtnIcon icon = BtnIcon::None) {
        int idx = static_cast<int>(g_app.hitRects.size());
        g_app.hitRects.push_back({r, kind, param});
        bool hovered = (g_app.hoverHitIdx == idx);
        if (active) {
            g_app.brush->SetColor(pal.accentSoft);
            g_app.rt->FillRoundedRectangle(D2D1::RoundedRect(r, 5.0f, 5.0f), g_app.brush);
        } else if (hovered) {
            g_app.brush->SetColor(pal.bgHover);
            g_app.rt->FillRoundedRectangle(D2D1::RoundedRect(r, 5.0f, 5.0f), g_app.brush);
        }
        D2D1_COLOR_F fg = active ? pal.accent : pal.text;
        DWRITE_FONT_WEIGHT wt = active ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL;
        if (icon == BtnIcon::None) {
            DrawTextSimple(label, r, fontSize, fg, wt,
                           DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        } else {
            float iconSz = (fontSize <= 11.0f) ? 11.0f : 12.5f;
            float gap = 5.0f;
            float textW = 0.0f;
            if (!label.empty() && g_app.dwFactory) {
                IDWriteTextFormat* fmt = nullptr;
                if (SUCCEEDED(g_app.dwFactory->CreateTextFormat(L"Segoe UI", nullptr, wt,
                        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, fontSize, L"vi-VN", &fmt)) && fmt) {
                    fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                    IDWriteTextLayout* lay = nullptr;
                    if (SUCCEEDED(g_app.dwFactory->CreateTextLayout(label.c_str(), static_cast<UINT32>(label.size()),
                            fmt, 400.0f, r.bottom - r.top, &lay)) && lay) {
                        DWRITE_TEXT_METRICS tm{};
                        if (SUCCEEDED(lay->GetMetrics(&tm))) {
                            textW = tm.widthIncludingTrailingWhitespace;
                        }
                        lay->Release();
                    }
                    fmt->Release();
                }
            }
            float totalW = iconSz + (label.empty() ? 0.0f : (gap + textW));
            float startX = r.left + std::max(4.0f, ((r.right - r.left) - totalW) * 0.5f);
            float cx = startX + iconSz * 0.5f;
            float cy = (r.top + r.bottom) * 0.5f;
            DrawButtonIcon(icon, cx, cy, iconSz, fg);
            if (!label.empty()) {
                DrawTextSimple(label, D2D1::RectF(startX + iconSz + gap, r.top, r.right - 2.0f, r.bottom),
                               fontSize, fg, wt, DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            }
        }
    };

    // 1. Tab Bar
    g_app.brush->SetColor(pal.bgChrome);
    g_app.rt->FillRectangle(D2D1::RectF(0, 0, g_app.winW, kTabBarH), g_app.brush);
    g_app.brush->SetColor(pal.border);
    g_app.rt->DrawLine(D2D1::Point2F(0, kTabBarH), D2D1::Point2F(g_app.winW, kTabBarH), g_app.brush, 1.0f);

    float tx = 6.0f;
    for (int i = 0; i < static_cast<int>(g_app.tabs.size()); ++i) {
        const auto& t = g_app.tabs[i];
        float tw = std::min(190.0f, std::max(105.0f, (g_app.winW - 50.0f) / std::max<size_t>(1, g_app.tabs.size())));
        D2D1_RECT_F tr = D2D1::RectF(tx, 4.0f, tx + tw, kTabBarH);
        bool isAct = (i == g_app.activeTabIdx);

        int selIdx = static_cast<int>(g_app.hitRects.size());
        g_app.hitRects.push_back({tr, HitKind::TabSelect, i});

        g_app.brush->SetColor(isAct ? pal.bg : (g_app.hoverHitIdx == selIdx ? pal.bgHover : pal.bgElevated));
        g_app.rt->FillRoundedRectangle(D2D1::RoundedRect(tr, 5.0f, 5.0f), g_app.brush);
        if (isAct) {
            g_app.brush->SetColor(pal.border);
            g_app.rt->DrawRoundedRectangle(D2D1::RoundedRect(tr, 5.0f, 5.0f), g_app.brush, 1.0f);
            g_app.brush->SetColor(pal.bg);
            g_app.rt->DrawLine(D2D1::Point2F(tr.left + 1.0f, kTabBarH), D2D1::Point2F(tr.right - 1.0f, kTabBarH), g_app.brush, 2.0f);
        }

        std::wstring title = (t->dirty ? L"\u25CF " : L"") + t->name;
        DrawTextSimple(title, D2D1::RectF(tr.left + 9.0f, tr.top, tr.right - 24.0f, tr.bottom),
                       12.0f, isAct ? pal.text : pal.textMuted,
                       isAct ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL);

        D2D1_RECT_F cr = D2D1::RectF(tr.right - 22.0f, tr.top + 5.0f, tr.right - 4.0f, tr.bottom - 5.0f);
        addButton(cr, HitKind::TabClose, L"\u00D7", false, i, 13.0f);

        tx += tw + 4.0f;
        if (tx + 36.0f > g_app.winW) break;
    }
    addButton(D2D1::RectF(tx + 2.0f, 4.0f, tx + 28.0f, kTabBarH - 3.0f), HitKind::TabNew, L"+", false, 0, 15.0f);

    // 2. Toolbar
    float tbY = kTabBarH;
    g_app.brush->SetColor(pal.bg);
    g_app.rt->FillRectangle(D2D1::RectF(0, tbY, g_app.winW, tbY + kToolbarH), g_app.brush);
    g_app.brush->SetColor(pal.border);
    g_app.rt->DrawLine(D2D1::Point2F(0, tbY + kToolbarH), D2D1::Point2F(g_app.winW, tbY + kToolbarH), g_app.brush, 1.0f);

    TabData* tab = ActiveTab();
    float bx = 8.0f;
    float by1 = tbY + 4.0f;
    float by2 = tbY + kToolbarH - 4.0f;

    addButton(D2D1::RectF(bx, by1, bx + 68.0f, by2), HitKind::BtnOpen, L"\U0001F4C2 Mở"); bx += 72.0f;
    addButton(D2D1::RectF(bx, by1, bx + 76.0f, by2), HitKind::BtnToc, L"\u2630 Mục lục", g_app.tocVisible); bx += 80.0f;
    addButton(D2D1::RectF(bx, by1, bx + 56.0f, by2), HitKind::BtnSearch, L"Tìm", g_app.searchVisible, 0, 12.0f, BtnIcon::Search); bx += 60.0f;
    addButton(D2D1::RectF(bx, by1, bx + 64.0f, by2), HitKind::BtnEdit, L"\u270E Sửa", tab && tab->editMode); bx += 68.0f;
    addButton(D2D1::RectF(bx, by1, bx + 98.0f, by2), HitKind::BtnRaw, L"Dữ liệu thô", tab && tab->rawMode && !tab->editMode, 0, 12.0f, BtnIcon::Raw); bx += 102.0f;
    if (tab && tab->dirty) {
        addButton(D2D1::RectF(bx, by1, bx + 60.0f, by2), HitKind::BtnSave, L"\U0001F4BE Lưu", true);
    }

    // Right toolbar group
    float rx = g_app.winW - 8.0f;
    addButton(D2D1::RectF(rx - 76.0f, by1, rx, by2), HitKind::BtnSettings, L"Cài đặt", false, 0, 12.0f, BtnIcon::Settings); rx -= 82.0f;

    if (tab) {
        const wchar_t* copyLbl = g_app.copiedDocFeedback ? L"\u2713 Đã chép" : L"Copy";
        float copyW = g_app.copiedDocFeedback ? 78.0f : 64.0f;
        BtnIcon copyIco = g_app.copiedDocFeedback ? BtnIcon::None : BtnIcon::Copy;
        addButton(D2D1::RectF(rx - copyW, by1, rx, by2), HitKind::BtnCopyDoc, copyLbl, g_app.copiedDocFeedback, 0, 12.0f, copyIco);
        rx -= (copyW + 6.0f);
    }

    const wchar_t* themeName = (g_app.theme == ThemeKind::Dark) ? L"\U0001F319 Tối" :
                               (g_app.theme == ThemeKind::Sepia ? L"\U0001F4DC Sepia" : L"\u2600 Sáng");
    addButton(D2D1::RectF(rx - 72.0f, by1, rx, by2), HitKind::BtnTheme, themeName); rx -= 78.0f;

    wchar_t zoomBuf[16];
    swprintf(zoomBuf, 16, L"%d%%", static_cast<int>(std::round(g_app.zoom * 100.0f)));
    addButton(D2D1::RectF(rx - 26.0f, by1, rx, by2), HitKind::BtnZoomIn, L"+"); rx -= 28.0f;
    addButton(D2D1::RectF(rx - 46.0f, by1, rx, by2), HitKind::BtnZoomReset, zoomBuf); rx -= 48.0f;
    addButton(D2D1::RectF(rx - 26.0f, by1, rx, by2), HitKind::BtnZoomOut, L"\u2212");

    // 3. Workspace Area
    float wsBaseTop = kTabBarH + kToolbarH;
    float wsTop = PreviewTopY(tab);
    float wsBot = g_app.winH - kStatusBarH;
    float wsH = std::max(10.0f, wsBot - wsTop);
    bool inEdit = (tab && tab->editMode);
    bool previewVis = IsPreviewPaneVisible(tab);

    // 3a. Editor Sub-Toolbar
    if (inEdit) {
        g_app.brush->SetColor(pal.bgElevated);
        g_app.rt->FillRectangle(D2D1::RectF(0, wsBaseTop, g_app.winW, wsTop), g_app.brush);
        g_app.brush->SetColor(pal.border);
        g_app.rt->DrawLine(D2D1::Point2F(0, wsTop), D2D1::Point2F(g_app.winW, wsTop), g_app.brush, 1.0f);

        float ex = (g_app.tocVisible ? kTocW : 0.0f) + 8.0f;
        float ey1 = wsBaseTop + 3.0f;
        float ey2 = wsTop - 3.0f;

        // Mode toggle pills: Trực tiếp (Notepad-like) / Mã nguồn
        bool isVisual = (g_app.editorMode == EditorMode::Visual);
        addButton(D2D1::RectF(ex, ey1, ex + 72.0f, ey2), HitKind::EditorModeVisual, L"\U0001F4DD Trực tiếp", isVisual, 0, 11.5f);
        ex += 74.0f;
        addButton(D2D1::RectF(ex, ey1, ex + 72.0f, ey2), HitKind::EditorModeCode, L"\u2328 Mã nguồn", !isVisual, 0, 11.5f);
        ex += 78.0f;

        // Editor Search button
        addButton(D2D1::RectF(ex, ey1, ex + 58.0f, ey2), HitKind::EditorBtnFind, L"Tìm", g_app.editorSearchVisible, 0, 11.5f, BtnIcon::Search);
        ex += 62.0f;

        if (!isVisual) {
            addButton(D2D1::RectF(ex, ey1, ex + 74.0f, ey2), HitKind::EditorBtnPreview, L"\U0001F441 Preview", g_app.editorShowPreview, 0, 11.5f);
            ex += 78.0f;
            if (g_app.editorShowPreview) {
                addButton(D2D1::RectF(ex, ey1, ex + 78.0f, ey2), HitKind::EditorBtnLiveSync, L"\u21C5 Live Sync", g_app.editorLiveSync, 0, 11.5f);
                ex += 82.0f;
            }
        } else {
            // Notepad-like formatting toolbar buttons
            float rightReserve = (tab->dirty ? 186.0f : 120.0f);
            auto fmtBtn = [&](float w, HitKind k, const wchar_t* lbl) {
                if (ex + w < g_app.winW - rightReserve) {
                    addButton(D2D1::RectF(ex, ey1, ex + w, ey2), k, lbl, false, 0, 11.5f);
                    ex += w + 2.0f;
                }
            };
            fmtBtn(26.0f, HitKind::EditorFmtH1, L"H1");
            fmtBtn(26.0f, HitKind::EditorFmtH2, L"H2");
            fmtBtn(26.0f, HitKind::EditorFmtH3, L"H3");
            fmtBtn(22.0f, HitKind::EditorFmtP, L"P");
            ex += 4.0f;
            fmtBtn(22.0f, HitKind::EditorFmtBold, L"B");
            fmtBtn(22.0f, HitKind::EditorFmtItalic, L"I");
            fmtBtn(22.0f, HitKind::EditorFmtStrike, L"S");
            fmtBtn(26.0f, HitKind::EditorFmtCode, L"<>");
            ex += 4.0f;
            fmtBtn(22.0f, HitKind::EditorFmtBullet, L"\u2022");
            fmtBtn(24.0f, HitKind::EditorFmtTask, L"\u2611");
            fmtBtn(22.0f, HitKind::EditorFmtQuote, L"\u275D");
            fmtBtn(26.0f, HitKind::EditorFmtLink, L"\U0001F517");
            ex += 4.0f;
            if (ex + 60.0f < g_app.winW - rightReserve) {
                addButton(D2D1::RectF(ex, ey1, ex + 58.0f, ey2), HitKind::EditorBtnPreview, L"\U0001F441 D2D", g_app.visualShowPreview, 0, 11.5f);
                ex += 62.0f;
                if (g_app.visualShowPreview && ex + 78.0f < g_app.winW - rightReserve) {
                    addButton(D2D1::RectF(ex, ey1, ex + 76.0f, ey2), HitKind::EditorBtnLiveSync, L"\u21C5 Sync", g_app.editorLiveSync, 0, 11.5f);
                }
            }
        }

        // Right-aligned editor actions
        float erx = g_app.winW - 8.0f;
        addButton(D2D1::RectF(erx - 54.0f, ey1, erx, ey2), HitKind::EditorBtnDone, L"\u2713 Xong", false, 0, 11.5f);
        erx -= 58.0f;
        addButton(D2D1::RectF(erx - 54.0f, ey1, erx, ey2), HitKind::EditorBtnSave, L"\U0001F4BE Lưu", tab->dirty, 0, 11.5f);
        erx -= 58.0f;
        if (tab->dirty) {
            addButton(D2D1::RectF(erx - 68.0f, ey1, erx, ey2), HitKind::EditorBtnRevert, L"\u21A9 Hoàn tác", false, 0, 11.5f);
        }
    }

    // 3b. Inline Editor Search Bar Chrome
    if (inEdit && g_app.editorSearchVisible) {
        float edLeft = g_app.tocVisible ? kTocW : 0.0f;
        float edW = EditorPaneWidth(tab);
        D2D1_RECT_F fb = D2D1::RectF(edLeft, wsTop, edLeft + edW, wsTop + kEditorFindH);
        g_app.brush->SetColor(pal.bgChrome);
        g_app.rt->FillRectangle(fb, g_app.brush);
        g_app.brush->SetColor(pal.border);
        g_app.rt->DrawLine(D2D1::Point2F(fb.left, fb.bottom), D2D1::Point2F(fb.right, fb.bottom), g_app.brush, 1.0f);

        float fx = fb.right - 134.0f;
        wchar_t cntBuf[32];
        if (g_app.editorSearchHits.empty()) wcscpy(cntBuf, L"0/0");
        else swprintf(cntBuf, 32, L"%d/%d", g_app.activeEditorSearchHit + 1, static_cast<int>(g_app.editorSearchHits.size()));
        DrawTextSimple(cntBuf, D2D1::RectF(fx, wsTop, fx + 46.0f, wsTop + kEditorFindH),
                       11.0f, pal.textMuted, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER);
        addButton(D2D1::RectF(fx + 46.0f, wsTop + 4.0f, fx + 70.0f, wsTop + kEditorFindH - 4.0f),
                  HitKind::EditorSearchCase, L"Aa", g_app.editorSearchCase, 0, 11.0f);
        addButton(D2D1::RectF(fx + 72.0f, wsTop + 4.0f, fx + 91.0f, wsTop + kEditorFindH - 4.0f),
                  HitKind::EditorSearchPrev, L"\u2191", false, 0, 12.0f);
        addButton(D2D1::RectF(fx + 92.0f, wsTop + 4.0f, fx + 111.0f, wsTop + kEditorFindH - 4.0f),
                  HitKind::EditorSearchNext, L"\u2193", false, 0, 12.0f);
        addButton(D2D1::RectF(fx + 112.0f, wsTop + 4.0f, fx + 130.0f, wsTop + kEditorFindH - 4.0f),
                  HitKind::EditorSearchClose, L"\u00D7", false, 0, 12.0f);
    }

    // 3c. Draggable Splitter between Editor & Preview
    if (inEdit && previewVis) {
        float edLeft = g_app.tocVisible ? kTocW : 0.0f;
        float sx = edLeft + EditorPaneWidth(tab);
        g_app.splitterRect = D2D1::RectF(sx, wsTop, sx + kSplitterW, wsBot);
        int sIdx = static_cast<int>(g_app.hitRects.size());
        g_app.hitRects.push_back({g_app.splitterRect, HitKind::EditorSplitter, 0});
        bool sHot = (g_app.draggingSplitter || g_app.hoverHitIdx == sIdx);
        g_app.brush->SetColor(sHot ? pal.accent : pal.bgChrome);
        g_app.rt->FillRectangle(g_app.splitterRect, g_app.brush);
        g_app.brush->SetColor(pal.border);
        g_app.rt->DrawLine(D2D1::Point2F(sx, wsTop), D2D1::Point2F(sx, wsBot), g_app.brush, 1.0f);
        g_app.rt->DrawLine(D2D1::Point2F(sx + kSplitterW, wsTop), D2D1::Point2F(sx + kSplitterW, wsBot), g_app.brush, 1.0f);
    } else {
        g_app.splitterRect = D2D1::RectF(0, 0, 0, 0);
    }

    // TOC Sidebar
    if (g_app.tocVisible && tab) {
        D2D1_RECT_F tocBg = D2D1::RectF(0, wsTop, kTocW, wsBot);
        g_app.brush->SetColor(pal.bgElevated);
        g_app.rt->FillRectangle(tocBg, g_app.brush);
        g_app.brush->SetColor(pal.border);
        g_app.rt->DrawLine(D2D1::Point2F(kTocW, wsTop), D2D1::Point2F(kTocW, wsBot), g_app.brush, 1.0f);

        DrawTextSimple(L"MỤC LỤC", D2D1::RectF(12.0f, wsTop + 6.0f, kTocW - 12.0f, wsTop + 26.0f),
                       11.0f, pal.textMuted, DWRITE_FONT_WEIGHT_BOLD);

        g_app.rt->PushAxisAlignedClip(D2D1::RectF(0, wsTop + 30.0f, kTocW - 1.0f, wsBot), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        float ty = wsTop + 32.0f;
        for (size_t laidIdx : tab->tocBlockIndices) {
            if (laidIdx >= tab->laidBlocks.size()) continue;
            const auto& lb = tab->laidBlocks[laidIdx];
            const auto& blk = tab->doc.blocks[lb.blockIdx];
            float ind = static_cast<float>(std::max(0, blk.level - 1)) * 12.0f;
            D2D1_RECT_F ir = D2D1::RectF(8.0f + ind, ty, kTocW - 8.0f, ty + 24.0f);
            bool activeHeading = (tab->scrollY + 40.0f >= lb.y);
            int idx = static_cast<int>(g_app.hitRects.size());
            g_app.hitRects.push_back({ir, HitKind::TocItem, static_cast<int>(laidIdx)});
            if (g_app.hoverHitIdx == idx) {
                g_app.brush->SetColor(pal.bgHover);
                g_app.rt->FillRoundedRectangle(D2D1::RoundedRect(ir, 4.0f, 4.0f), g_app.brush);
            }
            DrawTextSimple(blk.text, D2D1::RectF(ir.left + 6.0f, ir.top, ir.right - 4.0f, ir.bottom),
                           12.5f, activeHeading ? pal.text : pal.textMuted,
                           blk.level == 1 ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL);
            ty += 25.0f;
            if (ty > wsBot) break;
        }
        g_app.rt->PopAxisAlignedClip();
    }

    // Document Viewport (skipped cleanly when Preview is OFF)
    float viewLeft = ViewportLeftX(tab);
    if (previewVis && viewLeft < g_app.winW) {
    D2D1_RECT_F viewRect = D2D1::RectF(viewLeft, wsTop, g_app.winW, wsBot);
    g_app.rt->PushAxisAlignedClip(viewRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    if (!tab) {
        float cw = std::min(560.0f, g_app.winW - 40.0f);
        float ch = 260.0f;
        float cx = viewLeft + (g_app.winW - viewLeft - cw) * 0.5f;
        float cy = wsTop + (wsH - ch) * 0.42f;
        D2D1_ROUNDED_RECT card = D2D1::RoundedRect(D2D1::RectF(cx, cy, cx + cw, cy + ch), 12.0f, 12.0f);
        g_app.brush->SetColor(pal.bgElevated);
        g_app.rt->FillRoundedRectangle(card, g_app.brush);
        g_app.brush->SetColor(pal.border);
        g_app.rt->DrawRoundedRectangle(card, g_app.brush, 1.0f);

        DrawTextSimple(L"XM Native Markdown Viewer", D2D1::RectF(cx + 24.0f, cy + 36.0f, cx + cw - 24.0f, cy + 76.0f),
                       22.0f, pal.text, DWRITE_FONT_WEIGHT_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextSimple(L"100% C++ thuần (Direct2D + DirectWrite + md4c) · 1 PID duy nhất · Siêu tiết kiệm RAM",
                       D2D1::RectF(cx + 24.0f, cy + 82.0f, cx + cw - 24.0f, cy + 110.0f),
                       13.0f, pal.textMuted, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextSimple(L"Bấm Ctrl+O hoặc kéo thả tệp .md vào cửa sổ để mở",
                       D2D1::RectF(cx + 24.0f, cy + 126.0f, cx + cw - 24.0f, cy + 154.0f),
                       13.5f, pal.accent, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_TEXT_ALIGNMENT_CENTER);
        DrawTextSimple(L"Phím tắt: Ctrl+B Mục lục · Ctrl+F Tìm · Ctrl+E Sửa · Ctrl+S Lưu · F5 Tải lại · F11 Toàn màn hình",
                       D2D1::RectF(cx + 24.0f, cy + 178.0f, cx + cw - 24.0f, cy + 206.0f),
                       11.5f, pal.textMuted, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else {
        const float scrollY = tab->scrollY;
        const float baseFont = 15.5f * g_app.zoom;

        IDWriteTextFormat* rawNumFmt = nullptr;
        if (!inEdit && tab->rawMode) {
            float viewLeft = ViewportLeftX(tab);
            float gRight = viewLeft + tab->rawGutterW;
            g_app.brush->SetColor(pal.bgElevated);
            g_app.rt->FillRectangle(D2D1::RectF(viewLeft, wsTop, gRight, wsBot), g_app.brush);
            g_app.brush->SetColor(pal.border);
            g_app.rt->DrawLine(D2D1::Point2F(gRight, wsTop), D2D1::Point2F(gRight, wsBot), g_app.brush, 1.0f);
            if (g_app.dwFactory) {
                g_app.dwFactory->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                                  DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                                                  12.0f * g_app.zoom, L"en-US", &rawNumFmt);
                if (rawNumFmt) {
                    rawNumFmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                    rawNumFmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
                }
            }
        }
        xm::MermaidTheme mTheme{
            pal.bgElevated, pal.border, pal.bg, pal.accent,
            pal.bgCode, pal.text, pal.textMuted, pal.textMuted, pal.bgChrome, pal.accent
        };

        auto drawInlineCodePills = [&](IDWriteTextLayout* layout, const std::vector<xm::InlineSpan>& spans, float ox, float oy) {
            if (!layout || spans.empty()) return;
            for (const auto& sp : spans) {
                if (!(sp.style & xm::StyleCode) || sp.length == 0) continue;
                UINT32 actual = 0;
                DWRITE_HIT_TEST_METRICS htm[8]{};
                if (SUCCEEDED(layout->HitTestTextRange(sp.start, sp.length, 0.0f, 0.0f, htm, 8, &actual))) {
                    g_app.brush->SetColor(pal.bgCode);
                    for (UINT32 k = 0; k < actual; ++k) {
                        D2D1_ROUNDED_RECT pr = D2D1::RoundedRect(
                            D2D1::RectF(ox + htm[k].left - 2.0f, oy + htm[k].top + 0.5f,
                                        ox + htm[k].left + htm[k].width + 2.0f, oy + htm[k].top + htm[k].height - 0.5f),
                            3.0f, 3.0f);
                        g_app.rt->FillRoundedRectangle(pr, g_app.brush);
                    }
                }
            }
        };

        for (size_t li = 0; li < tab->laidBlocks.size(); ++li) {
            const LaidOutBlock& lb = tab->laidBlocks[li];
            float screenY = wsTop + lb.y - scrollY;
            if (screenY + lb.h < wsTop - 40.0f) continue;
            if (screenY > wsBot + 40.0f) break;

            if (lb.isRawLine) {
                if (rawNumFmt) {
                    wchar_t numBuf[16];
                    swprintf(numBuf, 16, L"%d", lb.rawLineNum);
                    g_app.brush->SetColor(pal.textMuted);
                    g_app.rt->DrawText(numBuf, static_cast<UINT32>(wcslen(numBuf)), rawNumFmt,
                                       D2D1::RectF(lb.x + 4.0f, screenY + 1.0f,
                                                   lb.x + tab->rawGutterW - 10.0f, screenY + lb.h + 4.0f),
                                       g_app.brush);
                }
                if (lb.layout) {
                    g_app.brush->SetColor(pal.text);
                    g_app.rt->DrawTextLayout(D2D1::Point2F(lb.textX, wsTop + lb.textY - scrollY), lb.layout, g_app.brush);
                }
                if (g_app.searchVisible && lb.layout && !g_app.searchHits.empty()) {
                    for (size_t hi = 0; hi < g_app.searchHits.size(); ++hi) {
                        const auto& hit = g_app.searchHits[hi];
                        if (hit.laidIdx != li) continue;
                        UINT32 actual = 0;
                        DWRITE_HIT_TEST_METRICS htm[16]{};
                        if (SUCCEEDED(lb.layout->HitTestTextRange(hit.start, hit.len, 0.0f, 0.0f, htm, 16, &actual))) {
                            g_app.brush->SetColor(static_cast<int>(hi) == g_app.activeSearchHit ? pal.markActive : pal.markBg);
                            for (UINT32 k = 0; k < actual; ++k) {
                                g_app.rt->FillRectangle(D2D1::RectF(
                                    lb.textX + htm[k].left, wsTop + lb.textY - scrollY + htm[k].top,
                                    lb.textX + htm[k].left + htm[k].width, wsTop + lb.textY - scrollY + htm[k].top + htm[k].height),
                                    g_app.brush);
                            }
                        }
                    }
                }
                continue;
            }

            const xm::Block& blk = tab->doc.blocks[lb.blockIdx];

            if (blk.kind == xm::BlockKind::Heading) {
                if (lb.layout) {
                    drawInlineCodePills(lb.layout, blk.spans, lb.textX, wsTop + lb.textY - scrollY);
                    g_app.brush->SetColor(pal.text);
                    g_app.rt->DrawTextLayout(D2D1::Point2F(lb.textX, wsTop + lb.textY - scrollY), lb.layout, g_app.brush);
                }
                if (blk.level <= 2) {
                    g_app.brush->SetColor(pal.border);
                    float lineY = screenY + lb.h - 2.0f;
                    g_app.rt->DrawLine(D2D1::Point2F(lb.x, lineY), D2D1::Point2F(lb.x + lb.w, lineY), g_app.brush, 1.0f);
                }
            } else if (blk.kind == xm::BlockKind::Paragraph) {
                if (lb.layout) {
                    drawInlineCodePills(lb.layout, blk.spans, lb.textX, wsTop + lb.textY - scrollY);
                    g_app.brush->SetColor(pal.text);
                    g_app.rt->DrawTextLayout(D2D1::Point2F(lb.textX, wsTop + lb.textY - scrollY), lb.layout, g_app.brush);
                }
            } else if (blk.kind == xm::BlockKind::ListItem) {
                float mx = lb.textX - 18.0f;
                float lineH = baseFont * 1.35f;
                if (blk.isTask) {
                    float cbSize = std::clamp(13.0f * g_app.zoom, 11.0f, 18.0f);
                    float cbX = lb.textX - cbSize - 7.0f;
                    float cbY = screenY + std::max(1.0f, (lineH - cbSize) * 0.5f);
                    D2D1_RECT_F hitCb = D2D1::RectF(cbX - 3.0f, cbY - 3.0f, cbX + cbSize + 3.0f, cbY + cbSize + 3.0f);
                    int cbHitIdx = static_cast<int>(g_app.hitRects.size());
                    g_app.hitRects.push_back({hitCb, HitKind::TaskCheckbox, static_cast<int>(li)});
                    bool cbHovered = (g_app.hoverHitIdx == cbHitIdx);
                    if (cbHovered) {
                        g_app.brush->SetColor(pal.accentSoft);
                        g_app.rt->FillRoundedRectangle(D2D1::RoundedRect(hitCb, 4.0f, 4.0f), g_app.brush);
                    }
                    D2D1_ROUNDED_RECT cb = D2D1::RoundedRect(D2D1::RectF(cbX, cbY, cbX + cbSize, cbY + cbSize), 3.0f, 3.0f);
                    if (blk.taskChecked) {
                        g_app.brush->SetColor(pal.accent);
                        g_app.rt->FillRoundedRectangle(cb, g_app.brush);
                        g_app.brush->SetColor(D2D1::ColorF(1, 1, 1, 1));
                        g_app.rt->DrawLine(D2D1::Point2F(cbX + cbSize * 0.23f, cbY + cbSize * 0.50f),
                                           D2D1::Point2F(cbX + cbSize * 0.42f, cbY + cbSize * 0.73f), g_app.brush, 1.6f);
                        g_app.rt->DrawLine(D2D1::Point2F(cbX + cbSize * 0.42f, cbY + cbSize * 0.73f),
                                           D2D1::Point2F(cbX + cbSize * 0.77f, cbY + cbSize * 0.27f), g_app.brush, 1.6f);
                    } else {
                        g_app.brush->SetColor(cbHovered ? pal.accent : pal.border);
                        g_app.rt->DrawRoundedRectangle(cb, g_app.brush, 1.4f);
                    }
                } else if (blk.ordered) {
                    std::wstring num = std::to_wstring(blk.orderIndex) + L".";
                    DrawTextSimple(num, D2D1::RectF(lb.textX - 40.0f, screenY, lb.textX - 6.0f, screenY + lineH),
                                   baseFont * 0.94f, pal.textMuted, DWRITE_FONT_WEIGHT_NORMAL,
                                   DWRITE_TEXT_ALIGNMENT_TRAILING, DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
                } else {
                    float r = std::clamp(2.8f * g_app.zoom, 2.2f, 4.0f);
                    g_app.brush->SetColor(pal.textMuted);
                    g_app.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(mx + 6.0f, screenY + lineH * 0.5f), r, r), g_app.brush);
                }
                if (lb.layout) {
                    drawInlineCodePills(lb.layout, blk.spans, lb.textX, wsTop + lb.textY - scrollY);
                    g_app.brush->SetColor(pal.text);
                    g_app.rt->DrawTextLayout(D2D1::Point2F(lb.textX, wsTop + lb.textY - scrollY), lb.layout, g_app.brush);
                }
            } else if (blk.kind == xm::BlockKind::Blockquote) {
                g_app.brush->SetColor(pal.border);
                g_app.rt->FillRectangle(D2D1::RectF(lb.x, screenY, lb.x + 4.0f, screenY + lb.h), g_app.brush);
                if (lb.layout) {
                    drawInlineCodePills(lb.layout, blk.spans, lb.textX, wsTop + lb.textY - scrollY);
                    g_app.brush->SetColor(pal.textMuted);
                    g_app.rt->DrawTextLayout(D2D1::Point2F(lb.textX, wsTop + lb.textY - scrollY), lb.layout, g_app.brush);
                }
            } else if (blk.kind == xm::BlockKind::Alert) {
                D2D1_COLOR_F ac = pal.alertNote;
                const wchar_t* label = L"Ghi chú (Note)";
                if (blk.alertKind == xm::AlertKind::Tip) { ac = pal.alertTip; label = L"Mẹo (Tip)"; }
                else if (blk.alertKind == xm::AlertKind::Important) { ac = pal.alertImportant; label = L"Quan trọng (Important)"; }
                else if (blk.alertKind == xm::AlertKind::Warning) { ac = pal.alertWarning; label = L"Cảnh báo (Warning)"; }
                else if (blk.alertKind == xm::AlertKind::Caution) { ac = pal.alertCaution; label = L"Nguy hiểm (Caution)"; }

                g_app.brush->SetColor(pal.bgElevated);
                g_app.rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lb.x, screenY, lb.x + lb.w, screenY + lb.h), 6.0f, 6.0f), g_app.brush);
                g_app.brush->SetColor(ac);
                g_app.rt->FillRectangle(D2D1::RectF(lb.x, screenY, lb.x + 4.5f, screenY + lb.h), g_app.brush);
                DrawTextSimple(label, D2D1::RectF(lb.x + 16.0f, screenY + 6.0f, lb.x + lb.w - 12.0f, screenY + 26.0f),
                               13.5f * g_app.zoom, ac, DWRITE_FONT_WEIGHT_SEMI_BOLD);
                if (lb.layout) {
                    drawInlineCodePills(lb.layout, blk.spans, lb.textX, wsTop + lb.textY - scrollY);
                    g_app.brush->SetColor(pal.text);
                    g_app.rt->DrawTextLayout(D2D1::Point2F(lb.textX, wsTop + lb.textY - scrollY), lb.layout, g_app.brush);
                }
            } else if (blk.kind == xm::BlockKind::CodeBlock) {
                D2D1_ROUNDED_RECT box = D2D1::RoundedRect(D2D1::RectF(lb.x, screenY, lb.x + lb.w, screenY + lb.h), 8.0f, 8.0f);
                g_app.brush->SetColor(pal.bgCode);
                g_app.rt->FillRoundedRectangle(box, g_app.brush);
                g_app.brush->SetColor(pal.bgChrome);
                g_app.rt->FillRectangle(D2D1::RectF(lb.x + 1.0f, screenY + 1.0f, lb.x + lb.w - 1.0f, screenY + 25.0f), g_app.brush);
                g_app.brush->SetColor(pal.border);
                g_app.rt->DrawRoundedRectangle(box, g_app.brush, 1.0f);
                g_app.rt->DrawLine(D2D1::Point2F(lb.x, screenY + 25.0f), D2D1::Point2F(lb.x + lb.w, screenY + 25.0f), g_app.brush, 1.0f);

                DrawTextSimple(blk.codeLang.empty() ? L"text" : blk.codeLang,
                               D2D1::RectF(lb.x + 12.0f, screenY + 2.0f, lb.x + lb.w - 82.0f, screenY + 24.0f),
                               11.5f, pal.textMuted, DWRITE_FONT_WEIGHT_SEMI_BOLD,
                               DWRITE_TEXT_ALIGNMENT_LEADING, DWRITE_PARAGRAPH_ALIGNMENT_CENTER, L"Consolas");
                bool isCopiedCode = (g_app.copiedCodeBlockIdx == static_cast<int>(li));
                float cbw = isCopiedCode ? 72.0f : 60.0f;
                addButton(D2D1::RectF(lb.x + lb.w - cbw - 6.0f, screenY + 3.0f, lb.x + lb.w - 6.0f, screenY + 23.0f),
                          HitKind::CodeBlockCopy, isCopiedCode ? L"\u2713 Đã chép" : L"Copy",
                          isCopiedCode, static_cast<int>(li), 10.5f,
                          isCopiedCode ? BtnIcon::None : BtnIcon::Copy);
                if (lb.layout) {
                    g_app.brush->SetColor(pal.text);
                    g_app.rt->DrawTextLayout(D2D1::Point2F(lb.textX, wsTop + lb.textY - scrollY), lb.layout, g_app.brush);
                }
            } else if (blk.kind == xm::BlockKind::MathBlock && lb.math) {
                D2D1_ROUNDED_RECT box = D2D1::RoundedRect(D2D1::RectF(lb.x, screenY, lb.x + lb.w, screenY + lb.h), 6.0f, 6.0f);
                g_app.brush->SetColor(pal.bgElevated);
                g_app.rt->FillRoundedRectangle(box, g_app.brush);
                g_app.brush->SetColor(pal.text);
                xm::DrawMathBlock(g_app.rt, g_app.brush, *lb.math, lb.x, screenY, lb.w);
            } else if (blk.kind == xm::BlockKind::MermaidBlock && lb.mermaid) {
                xm::DrawMermaidDiagram(g_app.d2dFactory, g_app.dwFactory, g_app.rt, g_app.brush,
                                       g_app.dashedStroke, *lb.mermaid, mTheme, lb.x, screenY, lb.w);
            } else if (blk.kind == xm::BlockKind::Table) {
                for (const auto& cell : lb.cells) {
                    float cy = wsTop + cell.y - scrollY;
                    D2D1_RECT_F cr = D2D1::RectF(cell.x, cy, cell.x + cell.w, cy + cell.h);
                    if (cell.isHeader) {
                        g_app.brush->SetColor(pal.bgElevated);
                        g_app.rt->FillRectangle(cr, g_app.brush);
                    }
                    g_app.brush->SetColor(pal.border);
                    g_app.rt->DrawRectangle(cr, g_app.brush, 1.0f);
                    if (cell.layout) {
                        if (cell.rowIdx < blk.rows.size() && cell.colIdx < blk.rows[cell.rowIdx].cells.size()) {
                            drawInlineCodePills(cell.layout, blk.rows[cell.rowIdx].cells[cell.colIdx].spans,
                                                cell.x + 9.0f, cy + 7.0f);
                        }
                        g_app.brush->SetColor(pal.text);
                        g_app.rt->DrawTextLayout(D2D1::Point2F(cell.x + 9.0f, cy + 7.0f), cell.layout, g_app.brush);
                    }
                }
            } else if (blk.kind == xm::BlockKind::Image) {
                D2D1_RECT_F ir = D2D1::RectF(lb.x, screenY, lb.x + lb.w, screenY + lb.h);
                if (lb.svg) {
                    xm::DrawSvgDocument(g_app.d2dFactory, g_app.dwFactory, g_app.rt, g_app.brush, *lb.svg, ir);
                } else if (lb.bitmap) {
                    g_app.rt->DrawBitmap(lb.bitmap, ir);
                } else {
                    D2D1_ROUNDED_RECT ph = D2D1::RoundedRect(ir, 6.0f, 6.0f);
                    g_app.brush->SetColor(pal.bgElevated);
                    g_app.rt->FillRoundedRectangle(ph, g_app.brush);
                    g_app.brush->SetColor(pal.border);
                    g_app.rt->DrawRoundedRectangle(ph, g_app.brush, 1.0f);

                    // Crisp large vector landscape placeholder icon (rectangle frame + 2 mountains + sun)
                    float iw = 28.0f;
                    float ih = 22.0f;
                    float ix = ir.left + 14.0f;
                    float iy = (ir.top + ir.bottom - ih) * 0.5f;
                    D2D1_COLOR_F icoCol = blk.linkHref.empty() ? pal.textMuted : pal.link;
                    g_app.brush->SetColor(icoCol);
                    g_app.rt->DrawRoundedRectangle(
                        D2D1::RoundedRect(D2D1::RectF(ix, iy, ix + iw, iy + ih), 3.0f, 3.0f), g_app.brush, 1.55f);
                    // Sun circle top-left inside frame
                    g_app.rt->FillEllipse(
                        D2D1::Ellipse(D2D1::Point2F(ix + 8.5f, iy + 7.2f), 2.3f, 2.3f), g_app.brush);
                    // Two simple mountain peaks along the bottom
                    if (g_app.d2dFactory) {
                        ID2D1PathGeometry* mtn = nullptr;
                        if (SUCCEEDED(g_app.d2dFactory->CreatePathGeometry(&mtn)) && mtn) {
                            ID2D1GeometrySink* sink = nullptr;
                            if (SUCCEEDED(mtn->Open(&sink)) && sink) {
                                sink->BeginFigure(D2D1::Point2F(ix + 3.2f, iy + ih - 3.2f), D2D1_FIGURE_BEGIN_FILLED);
                                sink->AddLine(D2D1::Point2F(ix + 10.5f, iy + 11.2f));
                                sink->AddLine(D2D1::Point2F(ix + 15.6f, iy + 16.4f));
                                sink->AddLine(D2D1::Point2F(ix + 20.2f, iy + 12.6f));
                                sink->AddLine(D2D1::Point2F(ix + iw - 3.2f, iy + ih - 3.2f));
                                sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                                sink->Close();
                                sink->Release();
                            }
                            D2D1_COLOR_F mtnFill = icoCol;
                            mtnFill.a = 0.72f;
                            g_app.brush->SetColor(mtnFill);
                            g_app.rt->FillGeometry(mtn, g_app.brush);
                            mtn->Release();
                        }
                    }

                    std::wstring msg = blk.imageAlt.empty() ? blk.imageSrc : blk.imageAlt;
                    DrawTextSimple(msg, D2D1::RectF(ix + iw + 12.0f, ir.top, ir.right - 14.0f, ir.bottom),
                                   13.0f, icoCol);
                }
            } else if (blk.kind == xm::BlockKind::Hr) {
                g_app.brush->SetColor(pal.border);
                g_app.rt->DrawLine(D2D1::Point2F(lb.x, screenY + 8.0f), D2D1::Point2F(lb.x + lb.w, screenY + 8.0f), g_app.brush, 1.5f);
            }

            // Editor <-> Preview Synced Selection & Caret inside this block
            if (inEdit && static_cast<int>(li) == g_app.previewCaretBlock) {
                D2D1_COLOR_F barCol = pal.accent;
                barCol.a = 0.45f;
                g_app.brush->SetColor(barCol);
                g_app.rt->FillRectangle(D2D1::RectF(lb.x - 10.0f, screenY, lb.x - 7.0f, screenY + lb.h), g_app.brush);

                if (lb.layout && g_app.previewSelEnd > g_app.previewSelStart) {
                    UINT32 actual = 0;
                    DWRITE_HIT_TEST_METRICS htm[16]{};
                    if (SUCCEEDED(lb.layout->HitTestTextRange(
                            g_app.previewSelStart, g_app.previewSelEnd - g_app.previewSelStart,
                            0.0f, 0.0f, htm, 16, &actual))) {
                        g_app.brush->SetColor(pal.accentSoft);
                        for (UINT32 k = 0; k < actual; ++k) {
                            g_app.rt->FillRectangle(D2D1::RectF(
                                lb.textX + htm[k].left, wsTop + lb.textY - scrollY + htm[k].top,
                                lb.textX + htm[k].left + htm[k].width, wsTop + lb.textY - scrollY + htm[k].top + htm[k].height),
                                g_app.brush);
                        }
                    }
                }
                if (lb.layout && g_app.previewCaretBlinkOn) {
                    FLOAT ptX = 0.0f, ptY = 0.0f;
                    DWRITE_HIT_TEST_METRICS htm{};
                    if (SUCCEEDED(lb.layout->HitTestTextPosition(g_app.previewCaretPos, FALSE, &ptX, &ptY, &htm))) {
                        g_app.brush->SetColor(pal.accent);
                        float cx = lb.textX + ptX;
                        float cy = wsTop + lb.textY - scrollY + ptY;
                        float ch = std::max(14.0f, htm.height);
                        g_app.rt->FillRectangle(D2D1::RectF(cx, cy, cx + 2.0f, cy + ch), g_app.brush);
                    }
                }
            }

            // Search highlights inside this block
            if (g_app.searchVisible && lb.layout && !g_app.searchHits.empty()) {
                for (size_t hi = 0; hi < g_app.searchHits.size(); ++hi) {
                    const auto& hit = g_app.searchHits[hi];
                    if (hit.laidIdx != li) continue;
                    UINT32 actual = 0;
                    DWRITE_HIT_TEST_METRICS htm[16]{};
                    if (SUCCEEDED(lb.layout->HitTestTextRange(hit.start, hit.len, 0.0f, 0.0f, htm, 16, &actual))) {
                        g_app.brush->SetColor(static_cast<int>(hi) == g_app.activeSearchHit ? pal.markActive : pal.markBg);
                        for (UINT32 k = 0; k < actual; ++k) {
                            g_app.rt->FillRectangle(D2D1::RectF(
                                lb.textX + htm[k].left, wsTop + lb.textY - scrollY + htm[k].top,
                                lb.textX + htm[k].left + htm[k].width, wsTop + lb.textY - scrollY + htm[k].top + htm[k].height),
                                g_app.brush);
                        }
                    }
                }
            }
        }
        if (rawNumFmt) rawNumFmt->Release();

        // Scrollbar
        if (tab->contentHeight > wsH) {
            g_app.scrollTrackRect = D2D1::RectF(g_app.winW - 10.0f, wsTop + 2.0f, g_app.winW - 2.0f, wsBot - 2.0f);
            float thumbH = std::max(28.0f, wsH * (wsH / tab->contentHeight));
            float maxScroll = tab->contentHeight - wsH;
            float thumbY = wsTop + 2.0f + (wsH - 4.0f - thumbH) * (tab->scrollY / maxScroll);
            g_app.scrollThumbRect = D2D1::RectF(g_app.winW - 9.0f, thumbY, g_app.winW - 3.0f, thumbY + thumbH);
            g_app.hitRects.push_back({g_app.scrollThumbRect, HitKind::ScrollThumb, 0});
            g_app.brush->SetColor(pal.border);
            g_app.rt->FillRoundedRectangle(D2D1::RoundedRect(g_app.scrollThumbRect, 3.0f, 3.0f), g_app.brush);
        } else {
            g_app.scrollThumbRect = D2D1::RectF(0, 0, 0, 0);
        }
    }

    // Floating Search Bar Chrome (around hwndSearch)
    if (g_app.searchVisible && tab) {
        float sx = g_app.winW - 323.0f;
        float sy = wsTop + 7.0f;
        D2D1_ROUNDED_RECT sr = D2D1::RoundedRect(D2D1::RectF(sx, sy, sx + 313.0f, sy + 34.0f), 8.0f, 8.0f);
        g_app.brush->SetColor(pal.bgElevated);
        g_app.rt->FillRoundedRectangle(sr, g_app.brush);
        g_app.brush->SetColor(pal.border);
        g_app.rt->DrawRoundedRectangle(sr, g_app.brush, 1.0f);

        wchar_t cntBuf[32];
        if (g_app.searchHits.empty()) wcscpy(cntBuf, L"0/0");
        else swprintf(cntBuf, 32, L"%d/%d", g_app.activeSearchHit + 1, static_cast<int>(g_app.searchHits.size()));
        DrawTextSimple(cntBuf, D2D1::RectF(sx + 216.0f, sy, sx + 252.0f, sy + 34.0f),
                       11.5f, pal.textMuted, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_CENTER);
        addButton(D2D1::RectF(sx + 252.0f, sy + 5.0f, sx + 271.0f, sy + 29.0f), HitKind::SearchPrev, L"\u2191");
        addButton(D2D1::RectF(sx + 272.0f, sy + 5.0f, sx + 291.0f, sy + 29.0f), HitKind::SearchNext, L"\u2193");
        addButton(D2D1::RectF(sx + 292.0f, sy + 5.0f, sx + 310.0f, sy + 29.0f), HitKind::SearchClose, L"\u00D7");
    }

    // Hover URL Preview Pill
    if (!g_app.hoverUrl.empty()) {
        float pillW = std::min(680.0f, g_app.winW * 0.72f);
        D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(
            D2D1::RectF(viewLeft + 10.0f, wsBot - 28.0f, viewLeft + 10.0f + pillW, wsBot - 4.0f), 5.0f, 5.0f);
        g_app.brush->SetColor(pal.bgElevated);
        g_app.rt->FillRoundedRectangle(pill, g_app.brush);
        g_app.brush->SetColor(pal.border);
        g_app.rt->DrawRoundedRectangle(pill, g_app.brush, 1.0f);
        DrawTextSimple(g_app.hoverUrl, D2D1::RectF(pill.rect.left + 8.0f, pill.rect.top, pill.rect.right - 8.0f, pill.rect.bottom),
                       11.5f, pal.textMuted, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_LEADING,
                       DWRITE_PARAGRAPH_ALIGNMENT_CENTER, L"Consolas");
    }

    // Safe Link Popover
    if (g_app.popoverVisible) {
        D2D1_ROUNDED_RECT pr = D2D1::RoundedRect(g_app.popoverRect, 8.0f, 8.0f);
        g_app.brush->SetColor(pal.bgElevated);
        g_app.rt->FillRoundedRectangle(pr, g_app.brush);
        g_app.brush->SetColor(pal.border);
        g_app.rt->DrawRoundedRectangle(pr, g_app.brush, 1.2f);

        D2D1_RECT_F urlBox = D2D1::RectF(pr.rect.left + 12.0f, pr.rect.top + 10.0f, pr.rect.right - 12.0f, pr.rect.top + 38.0f);
        g_app.brush->SetColor(pal.bg);
        g_app.rt->FillRoundedRectangle(D2D1::RoundedRect(urlBox, 5.0f, 5.0f), g_app.brush);
        DrawTextSimple(g_app.popoverUrl, D2D1::RectF(urlBox.left + 8.0f, urlBox.top, urlBox.right - 8.0f, urlBox.bottom),
                       11.5f, pal.link, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_LEADING,
                       DWRITE_PARAGRAPH_ALIGNMENT_CENTER, L"Consolas");

        float by = pr.rect.top + 46.0f;
        addButton(D2D1::RectF(pr.rect.left + 12.0f, by, pr.rect.left + 116.0f, by + 28.0f), HitKind::PopoverOpen, L"Mở trình duyệt", true);
        addButton(D2D1::RectF(pr.rect.left + 124.0f, by, pr.rect.left + 226.0f, by + 28.0f), HitKind::PopoverCopy, L"Sao chép link");
        addButton(D2D1::RectF(pr.rect.right - 72.0f, by, pr.rect.right - 12.0f, by + 28.0f), HitKind::PopoverClose, L"Đóng");
        DrawTextSimple(L"Mẹo: giữ Ctrl + Click vào link để mở nhanh",
                       D2D1::RectF(pr.rect.left + 12.0f, by + 32.0f, pr.rect.right - 12.0f, pr.rect.bottom - 4.0f),
                       10.5f, pal.textMuted);
    }

    g_app.rt->PopAxisAlignedClip();
    } // end if (previewVis && viewLeft < g_app.winW)

    // 4. Status Bar
    g_app.brush->SetColor(pal.bgChrome);
    g_app.rt->FillRectangle(D2D1::RectF(0, wsBot, g_app.winW, g_app.winH), g_app.brush);
    g_app.brush->SetColor(pal.border);
    g_app.rt->DrawLine(D2D1::Point2F(0, wsBot), D2D1::Point2F(g_app.winW, wsBot), g_app.brush, 1.0f);

    std::wstring leftStatus = tab ? (tab->path + (tab->dirty ? L" (Chưa lưu)" : L"")) : L"Sẵn sàng";
    DrawTextSimple(leftStatus, D2D1::RectF(12.0f, wsBot, g_app.winW * 0.55f, g_app.winH), 11.5f, pal.textMuted);

    wchar_t rightBuf[256];
    if (tab) {
        size_t mins = std::max<size_t>(1, (tab->doc.wordCount + 219) / 220);
        swprintf(rightBuf, 256, L"%zu từ · %zu dòng · ~%zu phút đọc   |   CPU %.1f%% · RAM %.1f MB",
                 tab->doc.wordCount, tab->doc.lineCount, mins, g_app.cpuPercent, g_app.ramMb);
    } else {
        swprintf(rightBuf, 256, L"CPU %.1f%% · RAM %.1f MB", g_app.cpuPercent, g_app.ramMb);
    }
    DrawTextSimple(rightBuf, D2D1::RectF(g_app.winW * 0.42f, wsBot, g_app.winW - 12.0f, g_app.winH),
                   11.5f, pal.text, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_TEXT_ALIGNMENT_TRAILING);

    HRESULT hr = g_app.rt->EndDraw();
    if (hr == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) {
        DiscardDeviceResources();
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
        return;
    }

    int bw = std::max<int>(1, static_cast<int>(paintRect.right - paintRect.left));
    int bh = std::max<int>(1, static_cast<int>(paintRect.bottom - paintRect.top));
    BitBlt(paintDc, paintRect.left, paintRect.top, bw, bh,
           g_app.memDc, paintRect.left, paintRect.top, SRCCOPY);
}

// --- Hit-Testing Document Links ---

bool HitTestDocumentLink(float mx, float my, std::wstring& outHref) {
    TabData* tab = ActiveTab();
    if (!tab || !IsPreviewPaneVisible(tab)) return false;
    float wsTop = PreviewTopY(tab);
    float wsBot = g_app.winH - kStatusBarH;
    float viewLeft = ViewportLeftX(tab);
    if (mx < viewLeft || my < wsTop || my > wsBot) return false;

    for (const auto& lb : tab->laidBlocks) {
        if (lb.isRawLine || lb.blockIdx >= tab->doc.blocks.size()) continue;
        float screenY = wsTop + lb.y - tab->scrollY;
        if (my < screenY || my > screenY + lb.h) continue;
        const auto& blk = tab->doc.blocks[lb.blockIdx];

        if (blk.kind == xm::BlockKind::Image && !blk.linkHref.empty()) {
            if (mx >= lb.x && mx <= lb.x + lb.w) {
                outHref = blk.linkHref;
                return true;
            }
        }
        if (blk.kind == xm::BlockKind::Table) {
            for (const auto& cell : lb.cells) {
                float cy = wsTop + cell.y - tab->scrollY;
                if (mx < cell.x || mx > cell.x + cell.w || my < cy || my > cy + cell.h) continue;
                if (!cell.layout) continue;
                if (cell.rowIdx >= blk.rows.size() || cell.colIdx >= blk.rows[cell.rowIdx].cells.size()) continue;
                BOOL isTrailing = FALSE, isInside = FALSE;
                DWRITE_HIT_TEST_METRICS htm{};
                if (SUCCEEDED(cell.layout->HitTestPoint(mx - (cell.x + 9.0f), my - (cy + 7.0f), &isTrailing, &isInside, &htm)) && isInside) {
                    for (const auto& sp : blk.rows[cell.rowIdx].cells[cell.colIdx].spans) {
                        if ((sp.style & xm::StyleLink) &&
                            htm.textPosition >= sp.start && htm.textPosition < sp.start + sp.length) {
                            outHref = sp.href;
                            return true;
                        }
                    }
                }
            }
        }
        if (lb.layout) {
            float lx = mx - lb.textX;
            float ly = my - (wsTop + lb.textY - tab->scrollY);
            BOOL isTrailing = FALSE, isInside = FALSE;
            DWRITE_HIT_TEST_METRICS htm{};
            if (SUCCEEDED(lb.layout->HitTestPoint(lx, ly, &isTrailing, &isInside, &htm)) && isInside) {
                for (const auto& sp : blk.spans) {
                    if ((sp.style & xm::StyleLink) &&
                        htm.textPosition >= sp.start && htm.textPosition < sp.start + sp.length) {
                        outHref = sp.href;
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

void ShowSettingsMenu() {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING | (g_app.editorMode == EditorMode::Visual ? MF_CHECKED : 0),
                kCmdSetEditorVisual, L"Trình sửa Trực tiếp trên Preview (kiểu Notepad)");
    AppendMenuW(menu, MF_STRING | (g_app.editorMode == EditorMode::Code ? MF_CHECKED : 0),
                kCmdSetEditorCode, L"Trình sửa Mã nguồn Markdown (Code)");
    AppendMenuW(menu, MF_STRING | (g_app.editorShowPreview ? MF_CHECKED : 0),
                kCmdSetEditorPreview, L"Hiện Preview song song khi sửa mã nguồn");
    AppendMenuW(menu, MF_STRING | (g_app.editorLiveSync ? MF_CHECKED : 0),
                kCmdSetEditorLiveSync, L"Live Sync (tự động kéo Preview theo Editor)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (GetStartWithWindows() ? MF_CHECKED : 0), kCmdSetStartup, L"Khởi động cùng Windows");
    AppendMenuW(menu, MF_STRING | (g_app.minimizeToTray ? MF_CHECKED : 0), kCmdSetTray, L"Ẩn xuống khay hệ thống (Tray) khi ấn thoát");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (GetDefaultMdRegistered() ? MF_CHECKED : 0), kCmdSetDefaultMd, L"Đặt làm trình xem .md mặc định (HKCU)");
    AppendMenuW(menu, MF_STRING, kCmdUnsetDefaultMd, L"Gỡ đăng ký mặc định .md");
    AppendMenuW(menu, MF_STRING, kCmdOpenDefaultApps, L"Mở Cài đặt Default Apps của Windows...");

    POINT pt{static_cast<LONG>((g_app.winW - 80.0f) * g_app.dpi / 96.0f),
             static_cast<LONG>((kTabBarH + kToolbarH) * g_app.dpi / 96.0f)};
    ClientToScreen(g_app.hwnd, &pt);
    SetForegroundWindow(g_app.hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, g_app.hwnd, nullptr);
    DestroyMenu(menu);
}

void ShowTrayContextMenu(HWND hwnd) {
    POINT pt{};
    GetCursorPos(&pt);
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, kCmdTrayRestore, L"Mở XM Native");
    AppendMenuW(menu, MF_STRING, kCmdTrayOpen, L"Mở tệp...");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kCmdTrayExit, L"Thoát hẳn");
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

void ToggleFullscreen() {
    HWND hwnd = g_app.hwnd;
    if (!g_app.isFullscreen) {
        g_app.savedStyle = static_cast<DWORD>(GetWindowLongW(hwnd, GWL_STYLE));
        GetWindowRect(hwnd, &g_app.savedRect);
        HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(mon, &mi)) {
            SetWindowLongW(hwnd, GWL_STYLE, static_cast<LONG>(g_app.savedStyle & ~WS_OVERLAPPEDWINDOW));
            SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            g_app.isFullscreen = true;
        }
    } else {
        SetWindowLongW(hwnd, GWL_STYLE, static_cast<LONG>(g_app.savedStyle));
        SetWindowPos(hwnd, nullptr, g_app.savedRect.left, g_app.savedRect.top,
                     g_app.savedRect.right - g_app.savedRect.left,
                     g_app.savedRect.bottom - g_app.savedRect.top,
                     SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_app.isFullscreen = false;
    }
}

void HandleLinkActivation(const std::wstring& href, float mx, float my, bool ctrlHeld) {
    if (href.empty()) return;
    TabData* tab = ActiveTab();
    if (!tab) return;

    if (href[0] == L'#') {
        std::wstring slug = href.substr(1);
        for (const auto& lb : tab->laidBlocks) {
            if (lb.blockIdx < tab->doc.blocks.size() && tab->doc.blocks[lb.blockIdx].slug == slug) {
                float viewH = std::max(100.0f, g_app.winH - PreviewTopY(tab) - kStatusBarH);
                tab->scrollY = std::clamp(lb.y - 16.0f, 0.0f, std::max(0.0f, tab->contentHeight - viewH));
                InvalidateRect(g_app.hwnd, nullptr, FALSE);
                return;
            }
        }
        return;
    }

    if (_wcsnicmp(href.c_str(), L"http://", 7) == 0 ||
        _wcsnicmp(href.c_str(), L"https://", 8) == 0 ||
        _wcsnicmp(href.c_str(), L"mailto:", 7) == 0) {
        if (ctrlHeld) {
            ShellExecuteW(g_app.hwnd, L"open", href.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            g_app.popoverVisible = false;
        } else {
            g_app.popoverUrl = href;
            g_app.popoverVisible = true;
            float pw = std::min(430.0f, g_app.winW - 24.0f);
            float ph = 104.0f;
            float px = std::clamp(mx + 8.0f, 12.0f, std::max(12.0f, g_app.winW - pw - 12.0f));
            float py = mx > 0 ? (my + 12.0f) : 120.0f;
            if (py + ph > g_app.winH - kStatusBarH - 8.0f) py = std::max(80.0f, my - ph - 10.0f);
            g_app.popoverRect = D2D1::RectF(px, py, px + pw, py + ph);
        }
        InvalidateRect(g_app.hwnd, nullptr, FALSE);
        return;
    }

    OpenFileInTab(CombineAndResolvePath(tab->dir, href), false);
}

// --- Subclassed Child Controls ---

LRESULT CALLBACK SearchEditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) {
            JumpSearch((GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1);
            return 0;
        }
        if (wParam == VK_ESCAPE) {
            g_app.searchVisible = false;
            g_app.searchHits.clear();
            RefreshControlsGeometry();
            SetFocus(g_app.hwnd);
            InvalidateRect(g_app.hwnd, nullptr, FALSE);
            return 0;
        }
    }
    return CallWindowProcW(g_app.origSearchProc, hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK EditorSearchEditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_RETURN) {
            JumpEditorSearch((GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1);
            return 0;
        }
        if (wParam == VK_ESCAPE) {
            g_app.editorSearchVisible = false;
            g_app.editorSearchHits.clear();
            g_app.activeEditorSearchHit = -1;
            RefreshControlsGeometry();
            if (HWND ed = ActiveEditorHwnd()) SetFocus(ed);
            else SetFocus(g_app.hwnd);
            InvalidateRect(g_app.hwnd, nullptr, FALSE);
            return 0;
        }
    }
    if (msg == WM_CHAR && (wParam == L'\r' || wParam == 0x1B)) return 0;
    return CallWindowProcW(g_app.origEditorSearchProc, hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK EditorEditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN) {
        if (wParam == VK_TAB) {
            SendMessageW(hwnd, EM_REPLACESEL, TRUE, reinterpret_cast<LPARAM>(L"  "));
            return 0;
        }
        if (GetKeyState(VK_CONTROL) & 0x8000) {
            if (wParam == 'A') {
                SendMessageW(hwnd, EM_SETSEL, 0, -1);
                return 0;
            }
            if (wParam == 'S') {
                SaveActiveTab();
                return 0;
            }
            if (wParam == 'E') {
                ToggleEditMode();
                return 0;
            }
            if (wParam == 'F') {
                OpenEditorSearch();
                return 0;
            }
        }
    }
    if (msg == WM_MOUSEMOVE) {
        if (g_app.hoverHitIdx != -1 || g_app.hoverPreviewText || !g_app.hoverUrl.empty()) {
            g_app.hoverHitIdx = -1;
            g_app.hoverPreviewText = false;
            g_app.hoverIsLink = false;
            g_app.hoverUrl.clear();
            InvalidateRect(g_app.hwnd, nullptr, FALSE);
        }
        if ((wParam & MK_LBUTTON) != 0) {
            LRESULT res = CallWindowProcW(g_app.origEditorProc, hwnd, msg, wParam, lParam);
            SyncPreviewCaretFromEditor();
            return res;
        }
    }
    if (msg == WM_CHAR && (GetKeyState(VK_CONTROL) & 0x8000)) {
        if (wParam == 6 || wParam == 5 || wParam == 19) return 0; // Ctrl+F/E/S beep suppression
    }
    LRESULT res = CallWindowProcW(g_app.origEditorProc, hwnd, msg, wParam, lParam);
    if (msg == WM_VSCROLL || msg == WM_MOUSEWHEEL) {
        SyncPreviewScrollFromEditor(false);
    } else if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_KEYUP) {
        SyncPreviewScrollFromEditor(true);
        SyncPreviewCaretFromEditor();
    }
    return res;
}

LRESULT CALLBACK VisualEditorProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_LBUTTONDOWN) {
        POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        xm::VisualPalette vpal = GetVisualPalette(g_app.theme);
        if (xm::VisualHandleClickTaskToggle(hwnd, pt, vpal)) {
            if (TabData* tab = ActiveTab()) {
                tab->pendingEditorFlush = true;
                SetTimer(g_app.hwnd, kEditDebounceTimerId, kEditDebounceMs, nullptr);
            }
            return 0;
        }
    }
    if (msg == WM_KEYDOWN) {
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (ctrl) {
            xm::VisualPalette vpal = GetVisualPalette(g_app.theme);
            if (wParam == 'S') { SaveActiveTab(); return 0; }
            if (wParam == 'E') { ToggleEditMode(); return 0; }
            if (wParam == 'F') { OpenEditorSearch(); return 0; }
            if (wParam == 'B') {
                xm::VisualToggleCharFormat(hwnd, CFM_BOLD, CFE_BOLD);
                return 0;
            }
            if (wParam == 'I') {
                xm::VisualToggleCharFormat(hwnd, CFM_ITALIC, CFE_ITALIC);
                return 0;
            }
            if (wParam == 'K') {
                if (TabData* tab = ActiveTab()) {
                    xm::VisualInsertLink(hwnd, vpal, tab->visualLinkMap);
                }
                return 0;
            }
        } else if (wParam == VK_RETURN) {
            xm::VisualPalette vpal = GetVisualPalette(g_app.theme);
            if (xm::VisualHandleSmartEnter(hwnd, vpal, g_app.zoom)) {
                return 0;
            }
        } else if (wParam == VK_SPACE) {
            xm::VisualPalette vpal = GetVisualPalette(g_app.theme);
            if (xm::VisualHandleAutoMarkdownSpace(hwnd, vpal, g_app.zoom)) {
                return 0;
            }
        }
    }
    if (msg == WM_MOUSEMOVE) {
        if (g_app.hoverHitIdx != -1 || g_app.hoverPreviewText || !g_app.hoverUrl.empty()) {
            g_app.hoverHitIdx = -1;
            g_app.hoverPreviewText = false;
            g_app.hoverIsLink = false;
            g_app.hoverUrl.clear();
            InvalidateRect(g_app.hwnd, nullptr, FALSE);
        }
        if ((wParam & MK_LBUTTON) != 0) {
            LRESULT res = CallWindowProcW(g_app.origVisualProc, hwnd, msg, wParam, lParam);
            SyncPreviewCaretFromEditor();
            return res;
        }
    }
    if (msg == WM_CHAR && (GetKeyState(VK_CONTROL) & 0x8000)) {
        if (wParam == 6 || wParam == 5 || wParam == 19 || wParam == 2 || wParam == 9 || wParam == 11) {
            return 0;
        }
    }
    LRESULT res = CallWindowProcW(g_app.origVisualProc, hwnd, msg, wParam, lParam);
    if (msg == WM_VSCROLL || msg == WM_MOUSEWHEEL) {
        SyncPreviewScrollFromEditor(false);
    } else if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_KEYUP) {
        SyncPreviewScrollFromEditor(true);
        SyncPreviewCaretFromEditor();
    }
    return res;
}

// --- Window Procedure ---

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            DragAcceptFiles(hwnd, TRUE);
            SetTimer(hwnd, kReloadTimerId, kReloadIntervalMs, nullptr);
            SetTimer(hwnd, kStatsTimerId, kStatsIntervalMs, nullptr);

            g_app.hwndEditor = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | ES_WANTRETURN | ES_NOHIDESEL,
                0, 0, 100, 100, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlEditId)),
                GetModuleHandleW(nullptr), nullptr);
            SendMessageW(g_app.hwndEditor, EM_SETLIMITTEXT, 0x7FFFFFFE, 0);
            UpdateEditorFonts();
            g_app.origEditorProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(g_app.hwndEditor, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(EditorEditProc)));

            g_app.hwndSearch = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | ES_AUTOHSCROLL,
                0, 0, 100, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlSearchId)),
                GetModuleHandleW(nullptr), nullptr);
            g_app.uiSearchFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                             DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
            SendMessageW(g_app.hwndSearch, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiSearchFont), TRUE);
            g_app.origSearchProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(g_app.hwndSearch, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(SearchEditProc)));

            g_app.hwndEditorSearch = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | ES_AUTOHSCROLL,
                0, 0, 100, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlEditorSearchId)),
                GetModuleHandleW(nullptr), nullptr);
            SendMessageW(g_app.hwndEditorSearch, WM_SETFONT, reinterpret_cast<WPARAM>(g_app.uiSearchFont), TRUE);
            g_app.origEditorSearchProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(g_app.hwndEditorSearch, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(EditorSearchEditProc)));
            return 0;
        }

        case WM_SIZE: {
            UINT pxW = std::max<UINT>(1, LOWORD(lParam));
            UINT pxH = std::max<UINT>(1, HIWORD(lParam));
            g_app.winW = static_cast<float>(pxW) * 96.0f / g_app.dpi;
            g_app.winH = static_cast<float>(pxH) * 96.0f / g_app.dpi;
            if (TabData* tab = ActiveTab()) RelayoutTab(*tab);
            RefreshControlsGeometry();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        case WM_DPICHANGED: {
            g_app.dpi = static_cast<float>(HIWORD(wParam));
            if (g_app.rt) g_app.rt->SetDpi(g_app.dpi, g_app.dpi);
            UpdateEditorFonts();
            const RECT* r = reinterpret_cast<const RECT*>(lParam);
            if (r) {
                SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            return 0;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RenderFrame(hdc, ps.rcPaint);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_CTLCOLOREDIT: {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            const Palette pal = GetPalette(g_app.theme);
            auto toColorRef = [](D2D1_COLOR_F c) -> COLORREF {
                return RGB(static_cast<BYTE>(std::clamp(c.r * 255.0f, 0.0f, 255.0f)),
                           static_cast<BYTE>(std::clamp(c.g * 255.0f, 0.0f, 255.0f)),
                           static_cast<BYTE>(std::clamp(c.b * 255.0f, 0.0f, 255.0f)));
            };
            COLORREF bgRef = toColorRef(pal.bgElevated);
            COLORREF fgRef = toColorRef(pal.text);
            if (!g_app.editBgBrush || g_app.editBrushTheme != g_app.theme) {
                if (g_app.editBgBrush) DeleteObject(g_app.editBgBrush);
                g_app.editBgBrush = CreateSolidBrush(bgRef);
                g_app.editBrushTheme = g_app.theme;
            }
            SetTextColor(hdc, fgRef);
            SetBkColor(hdc, bgRef);
            return reinterpret_cast<LRESULT>(g_app.editBgBrush);
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_MOUSEMOVE: {
            float mx = static_cast<float>(GET_X_LPARAM(lParam)) * 96.0f / g_app.dpi;
            float my = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / g_app.dpi;

            if (g_app.draggingSplitter) {
                if (TabData* tab = ActiveTab()) {
                    float left = g_app.tocVisible ? kTocW : 0.0f;
                    float avail = std::max(260.0f, g_app.winW - left);
                    g_app.editorSplitRatio = std::clamp((mx - left) / avail, 0.22f, 0.78f);
                    RelayoutTab(*tab);
                    RefreshControlsGeometry();
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }

            if (g_app.draggingPreviewSel) {
                int li = -1;
                uint32_t pos = 0;
                if (HitTestPreviewText(mx, my, li, pos)) {
                    SyncEditorCaretFromPreview(g_app.previewDragAnchorBlock, g_app.previewDragAnchorPos, li, pos, false);
                }
                return 0;
            }

            if (g_app.draggingScroll) {
                if (TabData* tab = ActiveTab()) {
                    float wsTop = PreviewTopY(tab);
                    float wsBot = g_app.winH - kStatusBarH;
                    float wsH = wsBot - wsTop;
                    float thumbH = g_app.scrollThumbRect.bottom - g_app.scrollThumbRect.top;
                    float trackSpan = std::max(1.0f, wsH - 4.0f - thumbH);
                    float ratio = std::clamp((my - g_app.scrollDragOffsetY - (wsTop + 2.0f)) / trackSpan, 0.0f, 1.0f);
                    tab->scrollY = ratio * std::max(0.0f, tab->contentHeight - wsH);
                    SyncEditorScrollFromPreview();
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }

            int newHover = -1;
            for (int i = static_cast<int>(g_app.hitRects.size()) - 1; i >= 0; --i) {
                const auto& r = g_app.hitRects[i].rect;
                if (mx >= r.left && mx <= r.right && my >= r.top && my <= r.bottom) {
                    newHover = i;
                    break;
                }
            }

            std::wstring newHoverUrl;
            bool isLink = (newHover == -1) && HitTestDocumentLink(mx, my, newHoverUrl);

            TabData* activeT = ActiveTab();
            bool newHoverPreviewText = false;
            if (activeT && activeT->editMode && IsPreviewPaneVisible(activeT) && newHover == -1 && !isLink) {
                newHoverPreviewText = (mx >= ViewportLeftX(activeT) && mx < g_app.winW - 12.0f &&
                                       my >= PreviewTopY(activeT) && my <= g_app.winH - kStatusBarH);
            }

            if (newHover != g_app.hoverHitIdx || newHoverUrl != g_app.hoverUrl ||
                isLink != g_app.hoverIsLink || newHoverPreviewText != g_app.hoverPreviewText) {
                g_app.hoverHitIdx = newHover;
                g_app.hoverUrl = std::move(newHoverUrl);
                g_app.hoverIsLink = isLink;
                g_app.hoverPreviewText = newHoverPreviewText;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_SETCURSOR: {
            if (reinterpret_cast<HWND>(wParam) != hwnd) break;
            if (LOWORD(lParam) == HTCLIENT) {
                bool isSplit = g_app.draggingSplitter ||
                               (g_app.hoverHitIdx >= 0 &&
                                g_app.hoverHitIdx < static_cast<int>(g_app.hitRects.size()) &&
                                g_app.hitRects[g_app.hoverHitIdx].kind == HitKind::EditorSplitter);
                if (isSplit) {
                    SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                } else if (g_app.draggingPreviewSel || g_app.hoverPreviewText) {
                    SetCursor(LoadCursorW(nullptr, IDC_IBEAM));
                } else if (g_app.hoverIsLink) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                } else if (g_app.hoverHitIdx >= 0) {
                    HitKind hk = g_app.hitRects[g_app.hoverHitIdx].kind;
                    SetCursor(LoadCursorW(nullptr, hk == HitKind::ScrollThumb ? IDC_ARROW : IDC_HAND));
                } else {
                    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
                }
                return TRUE;
            }
            break;
        }

        case WM_LBUTTONDOWN: {
            SetFocus(hwnd);
            float mx = static_cast<float>(GET_X_LPARAM(lParam)) * 96.0f / g_app.dpi;
            float my = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / g_app.dpi;

            for (int i = static_cast<int>(g_app.hitRects.size()) - 1; i >= 0; --i) {
                const auto& hr = g_app.hitRects[i];
                if (mx < hr.rect.left || mx > hr.rect.right || my < hr.rect.top || my > hr.rect.bottom) continue;

                switch (hr.kind) {
                    case HitKind::TabSelect: ActivateTab(hr.param); return 0;
                    case HitKind::TabClose: CloseTab(hr.param); return 0;
                    case HitKind::TabNew:
                    case HitKind::BtnOpen: OpenFileDialogMulti(); return 0;
                    case HitKind::BtnToc:
                        g_app.tocVisible = !g_app.tocVisible;
                        if (TabData* t = ActiveTab()) RelayoutTab(*t);
                        RefreshControlsGeometry();
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::BtnSearch:
                        if (TabData* t = ActiveTab(); t && t->editMode && !IsPreviewPaneVisible(t)) {
                            OpenEditorSearch();
                        } else {
                            g_app.searchVisible = !g_app.searchVisible;
                            RefreshControlsGeometry();
                            if (g_app.searchVisible && g_app.hwndSearch) SetFocus(g_app.hwndSearch);
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                        return 0;
                    case HitKind::BtnEdit: ToggleEditMode(); return 0;
                    case HitKind::BtnRaw: ToggleRawMode(); return 0;
                    case HitKind::BtnSave: SaveActiveTab(); return 0;
                    case HitKind::BtnZoomOut:
                        g_app.zoom = std::max(0.7f, g_app.zoom - 0.1f);
                        UpdateEditorFonts();
                        if (TabData* t = ActiveTab()) {
                            if (t->editMode && g_app.editorMode == EditorMode::Visual) {
                                FlushPendingEditorChanges(*t, false);
                                RefreshVisualEditorAppearance(true);
                            }
                            RelayoutTab(*t);
                        }
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::BtnZoomReset:
                        g_app.zoom = 1.0f;
                        UpdateEditorFonts();
                        if (TabData* t = ActiveTab()) {
                            if (t->editMode && g_app.editorMode == EditorMode::Visual) {
                                FlushPendingEditorChanges(*t, false);
                                RefreshVisualEditorAppearance(true);
                            }
                            RelayoutTab(*t);
                        }
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::BtnZoomIn:
                        g_app.zoom = std::min(2.0f, g_app.zoom + 0.1f);
                        UpdateEditorFonts();
                        if (TabData* t = ActiveTab()) {
                            if (t->editMode && g_app.editorMode == EditorMode::Visual) {
                                FlushPendingEditorChanges(*t, false);
                                RefreshVisualEditorAppearance(true);
                            }
                            RelayoutTab(*t);
                        }
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::BtnTheme:
                        g_app.theme = static_cast<ThemeKind>((static_cast<int>(g_app.theme) + 1) % 3);
                        RegWriteDword(kRegThemeValue, static_cast<DWORD>(g_app.theme));
                        ApplyTitlebarTheme();
                        if (TabData* t = ActiveTab()) {
                            if (t->editMode && g_app.editorMode == EditorMode::Visual) {
                                FlushPendingEditorChanges(*t, false);
                                RefreshVisualEditorAppearance(true);
                            }
                            RelayoutTab(*t);
                        }
                        if (g_app.hwndEditor && IsWindowVisible(g_app.hwndEditor)) InvalidateRect(g_app.hwndEditor, nullptr, TRUE);
                        if (g_app.hwndSearch && IsWindowVisible(g_app.hwndSearch)) InvalidateRect(g_app.hwndSearch, nullptr, TRUE);
                        if (g_app.hwndEditorSearch && IsWindowVisible(g_app.hwndEditorSearch)) InvalidateRect(g_app.hwndEditorSearch, nullptr, TRUE);
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::BtnSettings: ShowSettingsMenu(); return 0;
                    case HitKind::BtnCopyDoc: CopyActiveDocumentOrSelection(); return 0;
                    case HitKind::TaskCheckbox:
                        if (TabData* t = ActiveTab()) ToggleTaskCheckboxInTab(*t, hr.param);
                        return 0;
                    case HitKind::CodeBlockCopy:
                        if (TabData* t = ActiveTab(); t && hr.param >= 0 && hr.param < static_cast<int>(t->laidBlocks.size())) {
                            const auto& b = t->doc.blocks[t->laidBlocks[hr.param].blockIdx];
                            CopyTextToClipboard(b.text);
                            TriggerCopyFeedback(false, hr.param);
                        }
                        return 0;
                    case HitKind::TocItem:
                        if (TabData* t = ActiveTab()) {
                            float viewH = std::max(100.0f, g_app.winH - PreviewTopY(t) - kStatusBarH);
                            float targetY = t->laidBlocks[hr.param].y - 16.0f;
                            t->scrollY = std::clamp(targetY, 0.0f, std::max(0.0f, t->contentHeight - viewH));
                            SyncEditorScrollFromPreview();
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                        return 0;
                    case HitKind::SearchPrev: JumpSearch(-1); return 0;
                    case HitKind::SearchNext: JumpSearch(1); return 0;
                    case HitKind::SearchClose:
                        g_app.searchVisible = false;
                        g_app.searchHits.clear();
                        RefreshControlsGeometry();
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::PopoverOpen:
                        if (!g_app.popoverUrl.empty()) {
                            ShellExecuteW(hwnd, L"open", g_app.popoverUrl.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                        }
                        g_app.popoverVisible = false;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::PopoverCopy:
                        CopyTextToClipboard(g_app.popoverUrl);
                        g_app.popoverVisible = false;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::PopoverClose:
                        g_app.popoverVisible = false;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::ScrollThumb:
                        g_app.draggingScroll = true;
                        g_app.scrollDragOffsetY = my - g_app.scrollThumbRect.top;
                        SetCapture(hwnd);
                        return 0;
                    case HitKind::EditorModeVisual: SwitchEditorMode(EditorMode::Visual); return 0;
                    case HitKind::EditorModeCode: SwitchEditorMode(EditorMode::Code); return 0;
                    case HitKind::EditorBtnFind:
                        if (g_app.editorSearchVisible) {
                            g_app.editorSearchVisible = false;
                            g_app.editorSearchHits.clear();
                            RefreshControlsGeometry();
                            if (HWND ed = ActiveEditorHwnd()) SetFocus(ed);
                            InvalidateRect(hwnd, nullptr, FALSE);
                        } else {
                            OpenEditorSearch();
                        }
                        return 0;
                    case HitKind::EditorBtnPreview: ToggleEditorPreview(); return 0;
                    case HitKind::EditorBtnLiveSync: ToggleEditorLiveSync(); return 0;
                    case HitKind::EditorBtnRevert: RevertActiveTabEdits(); return 0;
                    case HitKind::EditorBtnSave: SaveActiveTab(); return 0;
                    case HitKind::EditorBtnDone: ToggleEditMode(); return 0;
                    case HitKind::EditorFmtH1:
                    case HitKind::EditorFmtH2:
                    case HitKind::EditorFmtH3:
                    case HitKind::EditorFmtP:
                    case HitKind::EditorFmtBold:
                    case HitKind::EditorFmtItalic:
                    case HitKind::EditorFmtStrike:
                    case HitKind::EditorFmtCode:
                    case HitKind::EditorFmtBullet:
                    case HitKind::EditorFmtTask:
                    case HitKind::EditorFmtQuote:
                    case HitKind::EditorFmtLink: {
                        if (g_app.hwndVisualEditor) {
                            xm::VisualPalette vpal = GetVisualPalette(g_app.theme);
                            if (hr.kind == HitKind::EditorFmtH1) xm::VisualApplyHeading(g_app.hwndVisualEditor, 1, vpal, g_app.zoom);
                            else if (hr.kind == HitKind::EditorFmtH2) xm::VisualApplyHeading(g_app.hwndVisualEditor, 2, vpal, g_app.zoom);
                            else if (hr.kind == HitKind::EditorFmtH3) xm::VisualApplyHeading(g_app.hwndVisualEditor, 3, vpal, g_app.zoom);
                            else if (hr.kind == HitKind::EditorFmtP) xm::VisualApplyHeading(g_app.hwndVisualEditor, 0, vpal, g_app.zoom);
                            else if (hr.kind == HitKind::EditorFmtBold) xm::VisualToggleCharFormat(g_app.hwndVisualEditor, CFM_BOLD, CFE_BOLD);
                            else if (hr.kind == HitKind::EditorFmtItalic) xm::VisualToggleCharFormat(g_app.hwndVisualEditor, CFM_ITALIC, CFE_ITALIC);
                            else if (hr.kind == HitKind::EditorFmtStrike) xm::VisualToggleCharFormat(g_app.hwndVisualEditor, CFM_STRIKEOUT, CFE_STRIKEOUT);
                            else if (hr.kind == HitKind::EditorFmtCode) xm::VisualToggleInlineCode(g_app.hwndVisualEditor, vpal, g_app.zoom);
                            else if (hr.kind == HitKind::EditorFmtBullet) xm::VisualTogglePrefix(g_app.hwndVisualEditor, L"\u2022 ", 320, 220, vpal.textMuted, vpal.text);
                            else if (hr.kind == HitKind::EditorFmtTask) xm::VisualTogglePrefix(g_app.hwndVisualEditor, L"\u2610 ", 320, 220, vpal.textMuted, vpal.text);
                            else if (hr.kind == HitKind::EditorFmtQuote) xm::VisualTogglePrefix(g_app.hwndVisualEditor, L"\u2503 ", 300, 180, vpal.border, vpal.textMuted);
                            else if (hr.kind == HitKind::EditorFmtLink) {
                                if (TabData* t = ActiveTab()) xm::VisualInsertLink(g_app.hwndVisualEditor, vpal, t->visualLinkMap);
                            }
                            SetFocus(g_app.hwndVisualEditor);
                            if (TabData* t = ActiveTab()) {
                                t->pendingEditorFlush = true;
                                SetTimer(hwnd, kEditDebounceTimerId, kEditDebounceMs, nullptr);
                            }
                        }
                        return 0;
                    }
                    case HitKind::EditorSearchCase:
                        g_app.editorSearchCase = !g_app.editorSearchCase;
                        RunEditorSearch(true);
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::EditorSearchPrev: JumpEditorSearch(-1); return 0;
                    case HitKind::EditorSearchNext: JumpEditorSearch(1); return 0;
                    case HitKind::EditorSearchClose:
                        g_app.editorSearchVisible = false;
                        g_app.editorSearchHits.clear();
                        g_app.activeEditorSearchHit = -1;
                        RefreshControlsGeometry();
                        if (HWND ed = ActiveEditorHwnd()) SetFocus(ed);
                        InvalidateRect(hwnd, nullptr, FALSE);
                        return 0;
                    case HitKind::EditorSplitter:
                        g_app.draggingSplitter = true;
                        SetCapture(hwnd);
                        return 0;
                    default: break;
                }
            }

            if (g_app.popoverVisible) {
                g_app.popoverVisible = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }

            bool ctrlHeld = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            TabData* activeT = ActiveTab();
            if (activeT && activeT->editMode && IsPreviewPaneVisible(activeT)) {
                std::wstring href;
                if (ctrlHeld && HitTestDocumentLink(mx, my, href)) {
                    HandleLinkActivation(href, mx, my, true);
                    return 0;
                }
                int li = -1;
                uint32_t pos = 0;
                if (HitTestPreviewText(mx, my, li, pos)) {
                    g_app.draggingPreviewSel = true;
                    g_app.previewDragAnchorBlock = li;
                    g_app.previewDragAnchorPos = pos;
                    SetCapture(hwnd);
                    SyncEditorCaretFromPreview(li, pos, li, pos, false);
                    return 0;
                }
            }

            std::wstring href;
            if (HitTestDocumentLink(mx, my, href)) {
                HandleLinkActivation(href, mx, my, ctrlHeld);
            }
            return 0;
        }

        case WM_LBUTTONUP:
            if (g_app.draggingPreviewSel) {
                g_app.draggingPreviewSel = false;
                ReleaseCapture();
                if (HWND ed = ActiveEditorHwnd()) SetFocus(ed);
            }
            if (g_app.draggingSplitter) {
                g_app.draggingSplitter = false;
                ReleaseCapture();
            }
            if (g_app.draggingScroll) {
                g_app.draggingScroll = false;
                ReleaseCapture();
            }
            return 0;

        case WM_MBUTTONDOWN: {
            float mx = static_cast<float>(GET_X_LPARAM(lParam)) * 96.0f / g_app.dpi;
            float my = static_cast<float>(GET_Y_LPARAM(lParam)) * 96.0f / g_app.dpi;
            for (const auto& hr : g_app.hitRects) {
                if (hr.kind == HitKind::TabSelect &&
                    mx >= hr.rect.left && mx <= hr.rect.right && my >= hr.rect.top && my <= hr.rect.bottom) {
                    CloseTab(hr.param);
                    return 0;
                }
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            if (TabData* tab = ActiveTab()) {
                int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                if (GetKeyState(VK_CONTROL) & 0x8000) {
                    g_app.zoom = std::clamp(g_app.zoom + (delta > 0 ? 0.1f : -0.1f), 0.7f, 2.0f);
                    UpdateEditorFonts();
                    if (tab->editMode && g_app.editorMode == EditorMode::Visual) {
                        FlushPendingEditorChanges(*tab, false);
                        RefreshVisualEditorAppearance(true);
                    }
                    RelayoutTab(*tab);
                } else {
                    float viewH = std::max(100.0f, g_app.winH - PreviewTopY(tab) - kStatusBarH);
                    float maxS = std::max(0.0f, tab->contentHeight - viewH);
                    tab->scrollY = std::clamp(tab->scrollY - (static_cast<float>(delta) / 120.0f) * 56.0f, 0.0f, maxS);
                    SyncEditorScrollFromPreview();
                }
                g_app.popoverVisible = false;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_KEYDOWN: {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (wParam == VK_ESCAPE && g_app.popoverVisible) {
                g_app.popoverVisible = false;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wParam == VK_F5) {
                if (TabData* t = ActiveTab()) OpenFileInTab(t->path, true);
                return 0;
            }
            if (wParam == VK_F11) {
                ToggleFullscreen();
                return 0;
            }
            if (!ctrl) {
                if (TabData* t = ActiveTab()) {
                    float viewH = std::max(100.0f, g_app.winH - PreviewTopY(t) - kStatusBarH);
                    float maxS = std::max(0.0f, t->contentHeight - viewH);
                    if (wParam == VK_NEXT) { t->scrollY = std::min(maxS, t->scrollY + viewH * 0.85f); InvalidateRect(hwnd, nullptr, FALSE); }
                    else if (wParam == VK_PRIOR) { t->scrollY = std::max(0.0f, t->scrollY - viewH * 0.85f); InvalidateRect(hwnd, nullptr, FALSE); }
                    else if (wParam == VK_DOWN) { t->scrollY = std::min(maxS, t->scrollY + 48.0f); InvalidateRect(hwnd, nullptr, FALSE); }
                    else if (wParam == VK_UP) { t->scrollY = std::max(0.0f, t->scrollY - 48.0f); InvalidateRect(hwnd, nullptr, FALSE); }
                }
                break;
            }
            if (wParam == 'O') { OpenFileDialogMulti(); return 0; }
            if (wParam == 'W') { if (g_app.activeTabIdx >= 0) CloseTab(g_app.activeTabIdx); return 0; }
            if (wParam == 'B') {
                g_app.tocVisible = !g_app.tocVisible;
                if (TabData* t = ActiveTab()) RelayoutTab(*t);
                RefreshControlsGeometry();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wParam == 'F') {
                if (TabData* t = ActiveTab(); t && t->editMode) {
                    OpenEditorSearch();
                } else {
                    g_app.searchVisible = true;
                    RefreshControlsGeometry();
                    if (g_app.hwndSearch) SetFocus(g_app.hwndSearch);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (wParam == 'E') { ToggleEditMode(); return 0; }
            if (wParam == 'S') { SaveActiveTab(); return 0; }
            if (wParam == VK_TAB && g_app.tabs.size() > 1) {
                int n = static_cast<int>(g_app.tabs.size());
                ActivateTab((g_app.activeTabIdx + (shift ? -1 : 1) + n) % n);
                return 0;
            }
            if (wParam == VK_OEM_PLUS || wParam == VK_ADD) {
                g_app.zoom = std::min(2.0f, g_app.zoom + 0.1f);
                UpdateEditorFonts();
                if (TabData* t = ActiveTab()) {
                    if (t->editMode && g_app.editorMode == EditorMode::Visual) {
                        FlushPendingEditorChanges(*t, false);
                        RefreshVisualEditorAppearance(true);
                    }
                    RelayoutTab(*t);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wParam == VK_OEM_MINUS || wParam == VK_SUBTRACT) {
                g_app.zoom = std::max(0.7f, g_app.zoom - 0.1f);
                UpdateEditorFonts();
                if (TabData* t = ActiveTab()) {
                    if (t->editMode && g_app.editorMode == EditorMode::Visual) {
                        FlushPendingEditorChanges(*t, false);
                        RefreshVisualEditorAppearance(true);
                    }
                    RelayoutTab(*t);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (wParam == '0') {
                g_app.zoom = 1.0f;
                UpdateEditorFonts();
                if (TabData* t = ActiveTab()) {
                    if (t->editMode && g_app.editorMode == EditorMode::Visual) {
                        FlushPendingEditorChanges(*t, false);
                        RefreshVisualEditorAppearance(true);
                    }
                    RelayoutTab(*t);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            break;
        }

        case WM_NOTIFY: {
            const NMHDR* nm = reinterpret_cast<const NMHDR*>(lParam);
            if (nm && nm->hwndFrom == g_app.hwndVisualEditor && nm->code == EN_SELCHANGE) {
                SyncPreviewScrollFromEditor(true);
                SyncPreviewCaretFromEditor();
            }
            break;
        }

        case WM_COMMAND: {
            int cid = LOWORD(wParam);
            int code = HIWORD(wParam);
            if ((cid == kCtrlEditId || cid == kCtrlVisualEditId) && code == EN_CHANGE) {
                if (g_app.suppressEditChange) return 0;
                if (TabData* tab = ActiveTab()) {
                    if (tab->editMode) {
                        tab->pendingEditorFlush = true;
                        if (!tab->dirty) {
                            tab->dirty = true;
                            UpdateWindowTitle();
                            InvalidateRect(hwnd, nullptr, FALSE);
                        }
                        SetTimer(hwnd, kEditDebounceTimerId, kEditDebounceMs, nullptr);
                    }
                }
                return 0;
            }
            if ((cid == kCtrlEditId || cid == kCtrlVisualEditId) && code == EN_VSCROLL) {
                SyncPreviewScrollFromEditor(false);
                return 0;
            }
            if (cid == kCtrlEditorSearchId && code == EN_CHANGE) {
                if (g_app.suppressEditChange) return 0;
                int len = GetWindowTextLengthW(g_app.hwndEditorSearch);
                std::wstring buf(static_cast<size_t>(std::max(0, len)), L'\0');
                if (len > 0) GetWindowTextW(g_app.hwndEditorSearch, buf.data(), len + 1);
                g_app.editorSearchQuery = std::move(buf);
                RunEditorSearch(true);
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            if (cid == kCtrlSearchId && code == EN_CHANGE) {
                int len = GetWindowTextLengthW(g_app.hwndSearch);
                std::wstring buf(static_cast<size_t>(len), L'\0');
                GetWindowTextW(g_app.hwndSearch, buf.data(), len + 1);
                g_app.searchQuery = std::move(buf);
                RunSearch();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            switch (cid) {
                case kCmdSetEditorVisual: SwitchEditorMode(EditorMode::Visual); return 0;
                case kCmdSetEditorCode: SwitchEditorMode(EditorMode::Code); return 0;
                case kCmdSetEditorPreview:
                    g_app.editorShowPreview = !g_app.editorShowPreview;
                    RegWriteDword(kRegEditorPreviewValue, g_app.editorShowPreview ? 1 : 0);
                    if (TabData* t = ActiveTab(); t && t->editMode && g_app.editorMode == EditorMode::Code) {
                        if (g_app.editorShowPreview) FlushPendingEditorChanges(*t, true);
                        RefreshControlsGeometry();
                        SyncPreviewScrollFromEditor(false);
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                    return 0;
                case kCmdSetEditorLiveSync: ToggleEditorLiveSync(); return 0;
                case kCmdTrayRestore: ShowAndFocusWindow(); return 0;
                case kCmdTrayOpen: ShowAndFocusWindow(); OpenFileDialogMulti(); return 0;
                case kCmdTrayExit: g_app.forceExit = true; PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0;
                case kCmdSetStartup: SetStartWithWindows(!GetStartWithWindows()); return 0;
                case kCmdSetTray:
                    g_app.minimizeToTray = !g_app.minimizeToTray;
                    RegWriteDword(kRegMinimizeValue, g_app.minimizeToTray ? 1 : 0);
                    return 0;
                case kCmdSetDefaultMd:
                    RegisterDefaultMd(true);
                    MessageBoxW(hwnd, L"Đã đăng ký XM Native làm trình mở mặc định cho .md (HKCU).", kAppTitle, MB_ICONINFORMATION | MB_OK);
                    return 0;
                case kCmdUnsetDefaultMd:
                    UnregisterDefaultMd();
                    MessageBoxW(hwnd, L"Đã gỡ đăng ký mặc định cho .md.", kAppTitle, MB_ICONINFORMATION | MB_OK);
                    return 0;
                case kCmdOpenDefaultApps:
                    ShellExecuteW(hwnd, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOWNORMAL);
                    return 0;
            }
            break;
        }

        case WM_DROPFILES: {
            HDROP hDrop = reinterpret_cast<HDROP>(wParam);
            UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
            for (UINT i = 0; i < count; ++i) {
                UINT len = DragQueryFileW(hDrop, i, nullptr, 0);
                std::wstring path(len + 1, L'\0');
                DragQueryFileW(hDrop, i, path.data(), len + 1);
                path.resize(len);
                OpenFileInTab(path, false);
            }
            DragFinish(hDrop);
            return 0;
        }

        case WM_TIMER:
            if (wParam == kReloadTimerId) HandleLiveReloadTick();
            else if (wParam == kStatsTimerId) UpdateSelfStats();
            else if (wParam == kEditDebounceTimerId) {
                KillTimer(hwnd, kEditDebounceTimerId);
                if (TabData* tab = ActiveTab(); tab && tab->editMode) {
                    FlushPendingEditorChanges(*tab, false);
                }
            } else if (wParam == kCaretBlinkTimerId) {
                if (TabData* tab = ActiveTab(); tab && tab->editMode && IsPreviewPaneVisible(tab) && g_app.previewCaretBlock >= 0) {
                    g_app.previewCaretBlinkOn = !g_app.previewCaretBlinkOn;
                    InvalidatePreviewArea();
                }
            } else if (wParam == kCopyFeedbackTimerId) {
                KillTimer(hwnd, kCopyFeedbackTimerId);
                g_app.copiedDocFeedback = false;
                g_app.copiedCodeBlockIdx = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case kTrayCallbackMsg:
            if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) ShowAndFocusWindow();
            else if (lParam == WM_RBUTTONUP) ShowTrayContextMenu(hwnd);
            return 0;

        case WM_COPYDATA: {
            const COPYDATASTRUCT* cds = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
            if (cds && cds->dwData == kCopyDataMagic) {
                ShowAndFocusWindow();
                if (cds->lpData && cds->cbData >= sizeof(wchar_t)) {
                    std::wstring payload(reinterpret_cast<const wchar_t*>(cds->lpData), cds->cbData / sizeof(wchar_t));
                    while (!payload.empty() && payload.back() == L'\0') payload.pop_back();
                    size_t s = 0;
                    while (s < payload.size()) {
                        size_t nl = payload.find(L'\n', s);
                        std::wstring part = (nl == std::wstring::npos) ? payload.substr(s) : payload.substr(s, nl - s);
                        if (!part.empty()) OpenFileInTab(part, false);
                        if (nl == std::wstring::npos) break;
                        s = nl + 1;
                    }
                }
                return TRUE;
            }
            break;
        }

        case WM_CLOSE:
            if (TabData* t = ActiveTab(); t && t->editMode) {
                FlushPendingEditorChanges(*t, false);
            }
            if (g_app.minimizeToTray && !g_app.forceExit) {
                ShowWindow(hwnd, SW_HIDE);
                AddTrayIcon();
                return 0;
            }
            RemoveTrayIcon();
            KillTimer(hwnd, kReloadTimerId);
            KillTimer(hwnd, kStatsTimerId);
            KillTimer(hwnd, kEditDebounceTimerId);
            KillTimer(hwnd, kCaretBlinkTimerId);
            KillTimer(hwnd, kCopyFeedbackTimerId);
            g_app.tabs.clear();
            DiscardDeviceResources();
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            RemoveTrayIcon();
            if (g_app.editBgBrush) DeleteObject(g_app.editBgBrush);
            if (g_app.uiEditFont) DeleteObject(g_app.uiEditFont);
            if (g_app.uiSearchFont) DeleteObject(g_app.uiSearchFont);
            if (g_app.hMsftedit) { FreeLibrary(g_app.hMsftedit); g_app.hMsftedit = nullptr; }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

std::vector<std::wstring> ParseCliFiles(bool& outStartHidden) {
    outStartHidden = false;
    std::vector<std::wstring> files;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return files;
    for (int i = 1; i < argc; ++i) {
        if (!argv[i] || argv[i][0] == L'\0') continue;
        if (_wcsicmp(argv[i], L"--background") == 0) {
            outStartHidden = true;
            continue;
        }
        files.push_back(ResolveFullPath(argv[i]));
    }
    LocalFree(argv);
    return files;
}

bool ForwardToExistingInstance(const std::vector<std::wstring>& files) {
    HWND existing = nullptr;
    for (int attempt = 0; attempt < 20; ++attempt) {
        existing = FindWindowW(kWindowClass, nullptr);
        if (existing) break;
        Sleep(50);
    }
    if (!existing) return false;

    DWORD pid = 0;
    GetWindowThreadProcessId(existing, &pid);
    if (pid) AllowSetForegroundWindow(pid);

    std::wstring joined;
    for (size_t i = 0; i < files.size(); ++i) {
        if (i > 0) joined.push_back(L'\n');
        joined += files[i];
    }
    COPYDATASTRUCT cds{};
    cds.dwData = kCopyDataMagic;
    cds.cbData = static_cast<DWORD>((joined.size() + 1) * sizeof(wchar_t));
    cds.lpData = joined.empty() ? const_cast<wchar_t*>(L"") : const_cast<wchar_t*>(joined.c_str());
    SendMessageW(existing, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cds));
    return true;
}

void EnableDpiAwareness() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) return;
    using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
    auto fn = reinterpret_cast<SetDpiCtxFn>(
        reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
    if (fn) fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    EnableDpiAwareness();

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    g_app.cpuCount = std::max<DWORD>(1, si.dwNumberOfProcessors);

    bool startHidden = false;
    std::vector<std::wstring> cliFiles = ParseCliFiles(startHidden);
    g_app.startHidden = startHidden;

    HANDLE hMutex = CreateMutexW(nullptr, FALSE, kMutexName);
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (startHidden && cliFiles.empty()) {
            CloseHandle(hMutex);
            return 0;
        }
        if (ForwardToExistingInstance(cliFiles)) {
            CloseHandle(hMutex);
            return 0;
        }
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    g_app.exePath = GetExePath();
    g_app.exeDir = GetParentDir(g_app.exePath);
    g_app.minimizeToTray = RegReadDword(kRegMinimizeValue, 0) != 0;
    g_app.theme = static_cast<ThemeKind>(std::min<DWORD>(2, RegReadDword(kRegThemeValue, 0)));
    g_app.editorMode = (RegReadDword(kRegEditorModeValue, 0) != 0) ? EditorMode::Visual : EditorMode::Code;
    g_app.editorShowPreview = RegReadDword(kRegEditorPreviewValue, 1) != 0;
    g_app.editorLiveSync = RegReadDword(kRegEditorLiveSyncValue, 1) != 0;

    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_app.d2dFactory);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&g_app.dwFactory));
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&g_app.wicFactory));

    if (g_app.d2dFactory) {
        D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties();
        sp.dashStyle = D2D1_DASH_STYLE_DASH;
        g_app.d2dFactory->CreateStrokeStyle(sp, nullptr, 0, &g_app.dashedStroke);
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(101), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return 1;

    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int areaW = wa.right - wa.left;
    int areaH = wa.bottom - wa.top;
    int winW = std::min(1200, std::max(840, areaW - 120));
    int winH = std::min(820, std::max(600, areaH - 100));
    int winX = wa.left + (areaW - winW) / 2;
    int winY = wa.top + (areaH - winH) / 2;

    g_app.hwnd = CreateWindowExW(
        0, kWindowClass, kAppTitle, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        winX, winY, winW, winH, nullptr, nullptr, hInstance, nullptr);
    if (!g_app.hwnd) return 1;

    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using GetDpiForWinFn = UINT(WINAPI*)(HWND);
        auto fn = reinterpret_cast<GetDpiForWinFn>(reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForWindow")));
        if (fn) g_app.dpi = static_cast<float>(fn(g_app.hwnd));
    }

    ApplyTitlebarTheme();

    if (g_app.startHidden && g_app.minimizeToTray && cliFiles.empty()) {
        ShowWindow(g_app.hwnd, SW_HIDE);
        AddTrayIcon();
    } else {
        ShowWindow(g_app.hwnd, nCmdShow);
        UpdateWindow(g_app.hwnd);
    }

    for (const auto& f : cliFiles) {
        OpenFileInTab(f, false);
    }
    UpdateSelfStats();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_app.dashedStroke) g_app.dashedStroke->Release();
    if (g_app.wicFactory) g_app.wicFactory->Release();
    if (g_app.dwFactory) g_app.dwFactory->Release();
    if (g_app.d2dFactory) g_app.d2dFactory->Release();
    CoUninitialize();
    if (hMutex) CloseHandle(hMutex);
    return static_cast<int>(msg.wParam);
}

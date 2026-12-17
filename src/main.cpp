#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

// MinGW SAL annotation fallbacks before including WebView2.h
#ifndef _In_
#define _In_
#endif
#ifndef _In_opt_
#define _In_opt_
#endif
#ifndef _In_z_
#define _In_z_
#endif
#ifndef _In_opt_z_
#define _In_opt_z_
#endif
#ifndef _Out_
#define _Out_
#endif
#ifndef _Out_opt_
#define _Out_opt_
#endif
#ifndef _Outptr_
#define _Outptr_
#endif
#ifndef _Outptr_opt_
#define _Outptr_opt_
#endif
#ifndef _Outptr_result_maybenull_
#define _Outptr_result_maybenull_
#endif
#ifndef _Outptr_opt_result_maybenull_
#define _Outptr_opt_result_maybenull_
#endif
#ifndef _COM_Outptr_
#define _COM_Outptr_
#endif
#ifndef _COM_Outptr_opt_
#define _COM_Outptr_opt_
#endif
#ifndef _Inout_
#define _Inout_
#endif
#ifndef _Inout_opt_
#define _Inout_opt_
#endif
#ifndef _Ret_maybenull_
#define _Ret_maybenull_
#endif
#ifndef _Field_size_
#define _Field_size_(x)
#endif
#ifndef _Field_size_opt_
#define _Field_size_opt_(x)
#endif

#include <windows.h>
#include <objbase.h>
#include <eventtoken.h>
#include <commdlg.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <psapi.h>

#include "../third_party/webview2/WebView2.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

constexpr wchar_t kWindowClass[] = L"XM_MarkdownViewer_WndClass";
constexpr wchar_t kAppTitle[] = L"XM Markdown Viewer";
constexpr wchar_t kMutexName[] = L"Local\\XM_MarkdownViewer_SingleInstance";
constexpr ULONG_PTR kCopyDataMagic = 0x584D4F50; // "XMOP"

constexpr UINT_PTR kReloadTimerId = 1;
constexpr UINT kReloadIntervalMs = 700;
constexpr UINT_PTR kStatsTimerId = 2;
constexpr UINT kStatsIntervalMs = 2000;

constexpr UINT kTrayCallbackMsg = WM_APP + 1;
constexpr UINT kTrayIconId = 1001;
constexpr UINT kCmdTrayRestore = 2001;
constexpr UINT kCmdTrayOpen = 2002;
constexpr UINT kCmdTrayExit = 2003;

constexpr DWORD kMaxFileBytes = 64 * 1024 * 1024; // 64 MB safety limit

constexpr wchar_t kRegRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kRegRunValue[] = L"XM_MarkdownViewer";
constexpr wchar_t kRegAppKey[] = L"Software\\XM_MarkdownViewer";
constexpr wchar_t kRegMinimizeValue[] = L"MinimizeToTray";
constexpr wchar_t kProgId[] = L"XM.MarkdownFile";

#ifndef DWMWA_USE_IMMUTABLE_DARK_MODE
#define DWMWA_USE_IMMUTABLE_DARK_MODE 20
#endif

using CreateWebView2EnvFn = HRESULT(STDAPICALLTYPE*)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions* environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler* environmentCreatedHandler);

struct FileStamp {
    bool valid = false;
    FILETIME mtime{};
    DWORD sizeLow = 0;
    DWORD sizeHigh = 0;
};

struct AppState {
    HWND hwnd = nullptr;
    HMODULE loaderDll = nullptr;
    CreateWebView2EnvFn createEnv = nullptr;

    ICoreWebView2Environment* env = nullptr;
    ICoreWebView2Controller* controller = nullptr;
    ICoreWebView2* webview = nullptr;
    ICoreWebView2_3* webview3 = nullptr;

    UINT32 webviewBrowserPid = 0;
    bool uiReady = false;
    bool isFullscreen = false;
    bool minimizeToTray = false;
    bool startHidden = false;
    bool trayAdded = false;
    bool forceExit = false;
    DWORD savedStyle = 0;
    RECT savedRect{};

    std::wstring exePath;
    std::wstring exeDir;
    std::wstring uiDir;
    std::wstring activeFilePath;
    FileStamp activeStamp;
    std::vector<std::wstring> pendingFiles;

    DWORD cpuCount = 1;
    uint64_t prevWall100ns = 0;
    std::unordered_map<DWORD, uint64_t> prevCpuTimes;
};

AppState g_app;

// Minimal COM callback template for WebView2 async handlers
template <typename Interface, typename Fn, typename MemFn = decltype(&Interface::Invoke)>
class ComCallback;

template <typename Interface, typename Fn, typename C, typename... Args>
class ComCallback<Interface, Fn, HRESULT (STDMETHODCALLTYPE C::*)(Args...)> final : public Interface {
public:
    explicit ComCallback(Fn fn) : refCount_(1), fn_(std::move(fn)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (!ppvObject) return E_POINTER;
        *ppvObject = nullptr;
        if (riid == IID_IUnknown) {
            *ppvObject = static_cast<IUnknown*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refCount_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG count = --refCount_;
        if (count == 0) {
            delete this;
        }
        return count;
    }

    HRESULT STDMETHODCALLTYPE Invoke(Args... args) override {
        return fn_(args...);
    }

private:
    ~ComCallback() = default;
    std::atomic<ULONG> refCount_;
    Fn fn_;
};

template <typename Interface, typename Fn>
Interface* MakeCallback(Fn&& fn) {
    return new ComCallback<Interface, std::decay_t<Fn>>(std::forward<Fn>(fn));
}

// --- Encoding & JSON Helpers ---

std::wstring JsonEscape(const std::wstring& input) {
    std::wstring out;
    out.reserve(input.size() + 16);
    for (wchar_t c : input) {
        switch (c) {
            case L'\\': out += L"\\\\"; break;
            case L'"':  out += L"\\\""; break;
            case L'\b': out += L"\\b"; break;
            case L'\f': out += L"\\f"; break;
            case L'\n': out += L"\\n"; break;
            case L'\r': out += L"\\r"; break;
            case L'\t': out += L"\\t"; break;
            default:
                if (c < 0x20) {
                    wchar_t buf[8];
                    swprintf(buf, 8, L"\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out += c;
                }
                break;
        }
    }
    return out;
}

std::wstring Base64Encode(const std::vector<uint8_t>& bytes) {
    static constexpr wchar_t kTable[] =
        L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::wstring out;
    out.reserve(((bytes.size() + 2) / 3) * 4);

    size_t i = 0;
    while (i < bytes.size()) {
        uint32_t octetA = bytes[i++];
        uint32_t octetB = (i < bytes.size()) ? bytes[i++] : 0;
        uint32_t octetC = (i < bytes.size()) ? bytes[i++] : 0;
        uint32_t triple = (octetA << 16) | (octetB << 8) | octetC;

        out.push_back(kTable[(triple >> 18) & 0x3F]);
        out.push_back(kTable[(triple >> 12) & 0x3F]);
        out.push_back(kTable[(triple >> 6) & 0x3F]);
        out.push_back(kTable[triple & 0x3F]);
    }

    size_t mod = bytes.size() % 3;
    if (mod == 1) {
        out[out.size() - 1] = L'=';
        out[out.size() - 2] = L'=';
    } else if (mod == 2) {
        out[out.size() - 1] = L'=';
    }
    return out;
}

bool Base64Decode(const std::wstring& b64, std::vector<uint8_t>& outBytes) {
    auto decodeChar = [](wchar_t c) -> int {
        if (c >= L'A' && c <= L'Z') return c - L'A';
        if (c >= L'a' && c <= L'z') return c - L'a' + 26;
        if (c >= L'0' && c <= L'9') return c - L'0' + 52;
        if (c == L'+') return 62;
        if (c == L'/') return 63;
        return -1;
    };

    outBytes.clear();
    outBytes.reserve((b64.size() * 3) / 4);
    uint32_t val = 0;
    int valb = -8;
    for (wchar_t c : b64) {
        if (c == L'=') break;
        if (c == L' ' || c == L'\r' || c == L'\n' || c == L'\t') continue;
        int d = decodeChar(c);
        if (d < 0) return false;
        val = (val << 6) + static_cast<uint32_t>(d);
        valb += 6;
        if (valb >= 0) {
            outBytes.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return true;
}

bool FindJsonKeyValuePos(const std::wstring& json, const std::wstring& key, size_t& outPos) {
    std::wstring needle = L"\"" + key + L"\"";
    size_t pos = 0;
    while (pos < json.size()) {
        size_t found = json.find(needle, pos);
        if (found == std::wstring::npos) return false;
        size_t afterKey = found + needle.size();
        while (afterKey < json.size() && (json[afterKey] == L' ' || json[afterKey] == L'\t' ||
                                          json[afterKey] == L'\r' || json[afterKey] == L'\n')) {
            ++afterKey;
        }
        if (afterKey < json.size() && json[afterKey] == L':') {
            ++afterKey;
            while (afterKey < json.size() && (json[afterKey] == L' ' || json[afterKey] == L'\t' ||
                                              json[afterKey] == L'\r' || json[afterKey] == L'\n')) {
                ++afterKey;
            }
            outPos = afterKey;
            return true;
        }
        pos = found + needle.size();
    }
    return false;
}

bool JsonGetString(const std::wstring& json, const std::wstring& key, std::wstring& outValue) {
    size_t pos = 0;
    if (!FindJsonKeyValuePos(json, key, pos)) return false;
    if (pos >= json.size() || json[pos] != L'"') return false;
    ++pos;

    std::wstring result;
    while (pos < json.size()) {
        wchar_t c = json[pos++];
        if (c == L'"') {
            outValue = std::move(result);
            return true;
        }
        if (c == L'\\' && pos < json.size()) {
            wchar_t esc = json[pos++];
            switch (esc) {
                case L'"':  result.push_back(L'"'); break;
                case L'\\': result.push_back(L'\\'); break;
                case L'/':  result.push_back(L'/'); break;
                case L'b':  result.push_back(L'\b'); break;
                case L'f':  result.push_back(L'\f'); break;
                case L'n':  result.push_back(L'\n'); break;
                case L'r':  result.push_back(L'\r'); break;
                case L't':  result.push_back(L'\t'); break;
                case L'u':
                    if (pos + 4 <= json.size()) {
                        unsigned int code = 0;
                        if (swscanf(json.substr(pos, 4).c_str(), L"%x", &code) == 1) {
                            result.push_back(static_cast<wchar_t>(code));
                            pos += 4;
                        }
                    }
                    break;
                default:
                    result.push_back(esc);
                    break;
            }
        } else {
            result.push_back(c);
        }
    }
    return false;
}

bool JsonGetBool(const std::wstring& json, const std::wstring& key, bool& outValue) {
    size_t pos = 0;
    if (!FindJsonKeyValuePos(json, key, pos)) return false;
    if (json.compare(pos, 4, L"true") == 0) {
        outValue = true;
        return true;
    }
    if (json.compare(pos, 5, L"false") == 0) {
        outValue = false;
        return true;
    }
    return false;
}

// --- Path & File Helpers ---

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
    if (qpos != std::wstring::npos) {
        cleaned = cleaned.substr(0, qpos);
    }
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

bool ReadRawFileBytes(const std::wstring& path, std::vector<uint8_t>& outBytes) {
    HANDLE hFile = CreateFileW(
        path.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hFile, &fileSize) || fileSize.QuadPart > kMaxFileBytes) {
        CloseHandle(hFile);
        return false;
    }

    DWORD total = static_cast<DWORD>(fileSize.QuadPart);
    outBytes.resize(total);
    DWORD offset = 0;
    while (offset < total) {
        DWORD readNow = 0;
        if (!ReadFile(hFile, outBytes.data() + offset, total - offset, &readNow, nullptr)) {
            CloseHandle(hFile);
            return false;
        }
        if (readNow == 0) break;
        offset += readNow;
    }
    CloseHandle(hFile);
    outBytes.resize(offset);
    return true;
}

std::wstring UrlDecodeUtf8ToWide(const std::wstring& encoded) {
    std::string utf8;
    utf8.reserve(encoded.size());
    auto hexVal = [](wchar_t c) -> int {
        if (c >= L'0' && c <= L'9') return c - L'0';
        if (c >= L'a' && c <= L'f') return c - L'a' + 10;
        if (c >= L'A' && c <= L'F') return c - L'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < encoded.size(); ++i) {
        if (encoded[i] == L'%' && i + 2 < encoded.size()) {
            int hi = hexVal(encoded[i + 1]);
            int lo = hexVal(encoded[i + 2]);
            if (hi >= 0 && lo >= 0) {
                utf8.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        wchar_t ch = encoded[i];
        if (ch < 0x80) {
            utf8.push_back(static_cast<char>(ch));
        } else {
            char tmp[8]{};
            int n = WideCharToMultiByte(CP_UTF8, 0, &ch, 1, tmp, sizeof(tmp), nullptr, nullptr);
            if (n > 0) utf8.append(tmp, tmp + n);
        }
    }
    if (utf8.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) return encoded;
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

std::wstring GetMimeTypeForPath(const std::wstring& path) {
    size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos) return L"application/octet-stream";
    std::wstring ext = path.substr(dot);
    for (auto& c : ext) c = static_cast<wchar_t>(towlower(c));

    if (ext == L".svg") return L"image/svg+xml";
    if (ext == L".png") return L"image/png";
    if (ext == L".jpg" || ext == L".jpeg") return L"image/jpeg";
    if (ext == L".gif") return L"image/gif";
    if (ext == L".webp") return L"image/webp";
    if (ext == L".bmp") return L"image/bmp";
    if (ext == L".ico") return L"image/x-icon";
    if (ext == L".avif") return L"image/avif";
    if (ext == L".mp4") return L"video/mp4";
    if (ext == L".webm") return L"video/webm";
    if (ext == L".pdf") return L"application/pdf";
    return L"application/octet-stream";
}

bool ReadFileBytes(const std::wstring& path, std::vector<uint8_t>& outBytes, std::wstring& outErr) {
    HANDLE hFile = CreateFileW(
        path.c_str(),
        GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        outErr = L"Không thể mở tệp (mã lỗi " + std::to_wstring(GetLastError()) + L").";
        return false;
    }

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hFile, &fileSize)) {
        CloseHandle(hFile);
        outErr = L"Không thể đọc kích thước tệp.";
        return false;
    }
    if (fileSize.QuadPart > kMaxFileBytes) {
        CloseHandle(hFile);
        outErr = L"Tệp quá lớn (vượt quá giới hạn 64 MB).";
        return false;
    }

    DWORD total = static_cast<DWORD>(fileSize.QuadPart);
    outBytes.resize(total);
    DWORD offset = 0;
    while (offset < total) {
        DWORD readNow = 0;
        if (!ReadFile(hFile, outBytes.data() + offset, total - offset, &readNow, nullptr)) {
            CloseHandle(hFile);
            outErr = L"Lỗi khi đọc dữ liệu tệp.";
            return false;
        }
        if (readNow == 0) break;
        offset += readNow;
    }
    CloseHandle(hFile);
    outBytes.resize(offset);

    if (outBytes.size() >= 3 && outBytes[0] == 0xEF && outBytes[1] == 0xBB && outBytes[2] == 0xBF) {
        outBytes.erase(outBytes.begin(), outBytes.begin() + 3);
    }
    return true;
}

bool WriteFileBytes(const std::wstring& path, const std::vector<uint8_t>& bytes, std::wstring& outErr) {
    HANDLE hFile = CreateFileW(
        path.c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        outErr = L"Không thể ghi tệp (mã lỗi " + std::to_wstring(GetLastError()) + L").";
        return false;
    }

    DWORD total = static_cast<DWORD>(bytes.size());
    DWORD writtenTotal = 0;
    while (writtenTotal < total) {
        DWORD writtenNow = 0;
        if (!WriteFile(hFile, bytes.data() + writtenTotal, total - writtenTotal, &writtenNow, nullptr)) {
            CloseHandle(hFile);
            outErr = L"Lỗi khi ghi dữ liệu vào đĩa.";
            return false;
        }
        if (writtenNow == 0) break;
        writtenTotal += writtenNow;
    }
    CloseHandle(hFile);
    return true;
}

// --- Windows Registry Settings & Default App Integration ---

bool RegReadString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, std::wstring& outVal) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subKey, 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) return false;
    DWORD type = 0;
    DWORD cbData = 0;
    LSTATUS st = RegQueryValueExW(hKey, valueName, nullptr, &type, nullptr, &cbData);
    if (st != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || cbData < sizeof(wchar_t)) {
        RegCloseKey(hKey);
        return false;
    }
    std::wstring buf(cbData / sizeof(wchar_t), L'\0');
    st = RegQueryValueExW(hKey, valueName, nullptr, &type, reinterpret_cast<LPBYTE>(buf.data()), &cbData);
    RegCloseKey(hKey);
    if (st != ERROR_SUCCESS) return false;
    while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
    outVal = std::move(buf);
    return true;
}

bool RegWriteString(HKEY root, const wchar_t* subKey, const wchar_t* valueName, const std::wstring& val) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(root, subKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) {
        return false;
    }
    DWORD cbData = static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t));
    LSTATUS st = RegSetValueExW(hKey, valueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(val.c_str()), cbData);
    RegCloseKey(hKey);
    return st == ERROR_SUCCESS;
}

bool GetStartWithWindows() {
    std::wstring val;
    return RegReadString(HKEY_CURRENT_USER, kRegRunKey, kRegRunValue, val) && !val.empty();
}

void SetStartWithWindows(bool enable) {
    if (enable) {
        std::wstring cmd = L"\"" + g_app.exePath + L"\" --background";
        RegWriteString(HKEY_CURRENT_USER, kRegRunKey, kRegRunValue, cmd);
    } else {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegRunKey, 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            RegDeleteValueW(hKey, kRegRunValue);
            RegCloseKey(hKey);
        }
    }
}

bool GetMinimizeToTraySetting() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegAppKey, 0, KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD val = 0;
    DWORD cb = sizeof(val);
    DWORD type = 0;
    LSTATUS st = RegQueryValueExW(hKey, kRegMinimizeValue, nullptr, &type, reinterpret_cast<LPBYTE>(&val), &cb);
    RegCloseKey(hKey);
    return st == ERROR_SUCCESS && type == REG_DWORD && val != 0;
}

void SetMinimizeToTraySetting(bool enable) {
    g_app.minimizeToTray = enable;
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegAppKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        DWORD val = enable ? 1 : 0;
        RegSetValueExW(hKey, kRegMinimizeValue, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(val));
        RegCloseKey(hKey);
    }
}

bool GetDefaultMdRegistered() {
    std::wstring cmd;
    std::wstring defProg;
    bool hasCmd = RegReadString(HKEY_CURRENT_USER, L"Software\\Classes\\XM.MarkdownFile\\shell\\open\\command", nullptr, cmd);
    bool isDef = RegReadString(HKEY_CURRENT_USER, L"Software\\Classes\\.md", nullptr, defProg) && defProg == kProgId;
    return hasCmd && isDef;
}

void RegisterDefaultMd(bool setDefault) {
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\XM.MarkdownFile", nullptr, L"Markdown Document (XM)");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\XM.MarkdownFile\\DefaultIcon", nullptr, L"\"" + g_app.exePath + L"\",0");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\XM.MarkdownFile\\shell\\open", L"FriendlyAppName", L"XM Markdown Viewer");
    RegWriteString(HKEY_CURRENT_USER, L"Software\\Classes\\XM.MarkdownFile\\shell\\open\\command", nullptr, L"\"" + g_app.exePath + L"\" \"%1\"");

    const wchar_t* exts[] = { L".md", L".markdown", L".mdown", L".mkd" };
    for (const wchar_t* ext : exts) {
        std::wstring openWith = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        RegWriteString(HKEY_CURRENT_USER, openWith.c_str(), kProgId, L"");
        if (setDefault) {
            std::wstring extKey = std::wstring(L"Software\\Classes\\") + ext;
            RegWriteString(HKEY_CURRENT_USER, extKey.c_str(), nullptr, kProgId);
        }
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

void UnregisterDefaultMd() {
    const wchar_t* exts[] = { L".md", L".markdown", L".mdown", L".mkd" };
    for (const wchar_t* ext : exts) {
        std::wstring openWith = std::wstring(L"Software\\Classes\\") + ext + L"\\OpenWithProgids";
        HKEY hOpenWith = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, openWith.c_str(), 0, KEY_SET_VALUE, &hOpenWith) == ERROR_SUCCESS) {
            RegDeleteValueW(hOpenWith, kProgId);
            RegCloseKey(hOpenWith);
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
    RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Classes\\XM.MarkdownFile");
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

// --- WebView2 & Window Helpers ---

void PostJsonToUI(const std::wstring& json) {
    if (g_app.webview) {
        g_app.webview->PostWebMessageAsJson(json.c_str());
    }
}

void SendErrorToUI(const std::wstring& message, const std::wstring& path = L"") {
    std::wstring json = L"{\"type\":\"error\",\"message\":\"" + JsonEscape(message) +
                        L"\",\"path\":\"" + JsonEscape(path) + L"\"}";
    PostJsonToUI(json);
}

void SendSettingsToUI() {
    bool startup = GetStartWithWindows();
    bool tray = g_app.minimizeToTray;
    bool defMd = GetDefaultMdRegistered();
    std::wstring json = L"{\"type\":\"settingsState\",\"startWithWindows\":" +
                        std::wstring(startup ? L"true" : L"false") +
                        L",\"minimizeToTray\":" + (tray ? L"true" : L"false") +
                        L",\"isDefaultMd\":" + (defMd ? L"true" : L"false") + L"}";
    PostJsonToUI(json);
}

void UpdateWindowTitleForPath(const std::wstring& path) {
    if (!g_app.hwnd) return;
    if (path.empty()) {
        SetWindowTextW(g_app.hwnd, kAppTitle);
    } else {
        std::wstring title = GetFileNameOnly(path) + L" \u2014 " + kAppTitle;
        SetWindowTextW(g_app.hwnd, title.c_str());
    }
}

void SetActiveWatchTarget(const std::wstring& fullPath) {
    if (fullPath.empty()) {
        g_app.activeFilePath.clear();
        g_app.activeStamp = FileStamp{};
        UpdateWindowTitleForPath(L"");
        return;
    }
    std::wstring resolved = ResolveFullPath(fullPath);
    g_app.activeFilePath = resolved;
    g_app.activeStamp = QueryFileStamp(resolved);
    UpdateWindowTitleForPath(resolved);
}

void ResizeWebView() {
    if (!g_app.controller || !g_app.hwnd) return;
    RECT bounds{};
    GetClientRect(g_app.hwnd, &bounds);
    g_app.controller->put_Bounds(bounds);
}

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
    if (Shell_NotifyIconW(NIM_ADD, &nid)) {
        g_app.trayAdded = true;
    }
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

void OpenFileInUI(const std::wstring& rawPath, bool isReload) {
    std::wstring fullPath = ResolveFullPath(rawPath);
    if (fullPath.empty()) return;

    if (!g_app.uiReady) {
        g_app.pendingFiles.push_back(fullPath);
        return;
    }

    if (IsDirectoryPath(fullPath)) return;

    std::vector<uint8_t> bytes;
    std::wstring err;
    if (!ReadFileBytes(fullPath, bytes, err)) {
        if (!isReload) {
            SendErrorToUI(err, fullPath);
        }
        return;
    }

    std::wstring dir = GetParentDir(fullPath);
    std::wstring name = GetFileNameOnly(fullPath);

    if (!isReload || _wcsicmp(fullPath.c_str(), g_app.activeFilePath.c_str()) == 0) {
        g_app.activeFilePath = fullPath;
        g_app.activeStamp = QueryFileStamp(fullPath);
        UpdateWindowTitleForPath(fullPath);
    }

    std::wstring b64 = Base64Encode(bytes);
    std::wstring json = L"{\"type\":\"fileLoaded\",\"path\":\"" + JsonEscape(fullPath) +
                        L"\",\"name\":\"" + JsonEscape(name) +
                        L"\",\"dir\":\"" + JsonEscape(dir) +
                        L"\",\"contentBase64\":\"" + b64 +
                        L"\",\"isReload\":" + (isReload ? L"true" : L"false") + L"}";
    PostJsonToUI(json);
}

void HandleLiveReloadTick() {
    if (!g_app.uiReady || g_app.activeFilePath.empty()) return;
    if (!IsWindowVisible(g_app.hwnd)) return;
    FileStamp current = QueryFileStamp(g_app.activeFilePath);
    if (!current.valid) return;
    if (!StampsEqual(current, g_app.activeStamp)) {
        OpenFileInUI(g_app.activeFilePath, true);
    }
}

void ShowAndFocusWindow() {
    if (!g_app.hwnd) return;
    ShowWindow(g_app.hwnd, SW_SHOW);
    if (IsIconic(g_app.hwnd)) {
        ShowWindow(g_app.hwnd, SW_RESTORE);
    }
    SetForegroundWindow(g_app.hwnd);
    RemoveTrayIcon();
    ResizeWebView();
    HandleLiveReloadTick();
}

void SaveFileFromUI(const std::wstring& requestedPath, const std::wstring& contentBase64) {
    std::wstring targetPath = requestedPath;
    if (targetPath.empty()) {
        std::vector<wchar_t> buf(4096, L'\0');
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = g_app.hwnd;
        ofn.lpstrFilter = L"Markdown Files (*.md)\0*.md\0All Files (*.*)\0*.*\0\0";
        ofn.lpstrFile = buf.data();
        ofn.nMaxFile = static_cast<DWORD>(buf.size());
        ofn.lpstrDefExt = L"md";
        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
        if (!GetSaveFileNameW(&ofn)) {
            PostJsonToUI(L"{\"type\":\"fileSaved\",\"ok\":false,\"cancelled\":true}");
            return;
        }
        targetPath = buf.data();
    }

    std::wstring resolved = ResolveFullPath(targetPath);
    std::vector<uint8_t> bytes;
    if (!Base64Decode(contentBase64, bytes)) {
        PostJsonToUI(L"{\"type\":\"fileSaved\",\"ok\":false,\"message\":\"Dữ liệu mã hóa Base64 không hợp lệ.\"}");
        return;
    }

    std::wstring err;
    if (!WriteFileBytes(resolved, bytes, err)) {
        PostJsonToUI(L"{\"type\":\"fileSaved\",\"ok\":false,\"path\":\"" + JsonEscape(resolved) +
                     L"\",\"message\":\"" + JsonEscape(err) + L"\"}");
        return;
    }

    std::wstring dir = GetParentDir(resolved);
    std::wstring name = GetFileNameOnly(resolved);
    g_app.activeFilePath = resolved;
    g_app.activeStamp = QueryFileStamp(resolved);
    UpdateWindowTitleForPath(resolved);

    std::wstring json = L"{\"type\":\"fileSaved\",\"ok\":true,\"path\":\"" + JsonEscape(resolved) +
                        L"\",\"name\":\"" + JsonEscape(name) +
                        L"\",\"dir\":\"" + JsonEscape(dir) + L"\"}";
    PostJsonToUI(json);
}

void OpenFileDialogMulti() {
    std::vector<wchar_t> buffer(32768, L'\0');
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_app.hwnd;
    ofn.lpstrFilter =
        L"Markdown Files (*.md;*.markdown;*.mdown;*.mkd)\0*.md;*.markdown;*.mdown;*.mkd\0"
        L"Text Files (*.txt)\0*.txt\0"
        L"All Files (*.*)\0*.*\0\0";
    ofn.lpstrFile = buffer.data();
    ofn.nMaxFile = static_cast<DWORD>(buffer.size());
    ofn.Flags = OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!g_app.activeFilePath.empty()) {
        static thread_local std::wstring s_initDir;
        s_initDir = GetParentDir(g_app.activeFilePath);
        ofn.lpstrInitialDir = s_initDir.c_str();
    }

    if (!GetOpenFileNameW(&ofn)) return;

    const wchar_t* p = buffer.data();
    std::wstring first = p;
    p += first.size() + 1;
    if (*p == L'\0') {
        OpenFileInUI(first, false);
    } else {
        while (*p != L'\0') {
            std::wstring fileName = p;
            p += fileName.size() + 1;
            std::wstring full = first;
            if (!full.empty() && full.back() != L'\\' && full.back() != L'/') {
                full.push_back(L'\\');
            }
            full += fileName;
            OpenFileInUI(full, false);
        }
    }
}

void ApplyTitlebarTheme(bool dark) {
    if (!g_app.hwnd) return;
    BOOL useDark = dark ? TRUE : FALSE;
    DwmSetWindowAttribute(g_app.hwnd, DWMWA_USE_IMMUTABLE_DARK_MODE, &useDark, sizeof(useDark));
}

void ToggleFullscreen() {
    HWND hwnd = g_app.hwnd;
    if (!hwnd) return;

    if (!g_app.isFullscreen) {
        g_app.savedStyle = static_cast<DWORD>(GetWindowLongW(hwnd, GWL_STYLE));
        GetWindowRect(hwnd, &g_app.savedRect);

        HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(mon, &mi)) {
            SetWindowLongW(hwnd, GWL_STYLE, static_cast<LONG>(g_app.savedStyle & ~WS_OVERLAPPEDWINDOW));
            SetWindowPos(
                hwnd,
                HWND_TOP,
                mi.rcMonitor.left,
                mi.rcMonitor.top,
                mi.rcMonitor.right - mi.rcMonitor.left,
                mi.rcMonitor.bottom - mi.rcMonitor.top,
                SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            g_app.isFullscreen = true;
        }
    } else {
        SetWindowLongW(hwnd, GWL_STYLE, static_cast<LONG>(g_app.savedStyle));
        SetWindowPos(
            hwnd,
            nullptr,
            g_app.savedRect.left,
            g_app.savedRect.top,
            g_app.savedRect.right - g_app.savedRect.left,
            g_app.savedRect.bottom - g_app.savedRect.top,
            SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_app.isFullscreen = false;
    }
}

bool IsAllowedExternalUrl(const std::wstring& url) {
    auto startsWithCI = [&](const wchar_t* prefix) {
        size_t len = wcslen(prefix);
        return url.size() >= len && _wcsnicmp(url.c_str(), prefix, len) == 0;
    };
    return startsWithCI(L"https://") || startsWithCI(L"http://") || startsWithCI(L"mailto:");
}

void OpenExternalUrl(const std::wstring& url) {
    if (IsAllowedExternalUrl(url)) {
        ShellExecuteW(g_app.hwnd, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
}

// --- CPU % & RAM Resource Monitor ---

uint64_t FileTimeToU64(const FILETIME& ft) {
    ULARGE_INTEGER ui{};
    ui.LowPart = ft.dwLowDateTime;
    ui.HighPart = ft.dwHighDateTime;
    return ui.QuadPart;
}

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

void UpdateSystemStats() {
    if (!g_app.uiReady || !g_app.hwnd) return;
    if (!IsWindowVisible(g_app.hwnd)) {
        g_app.prevWall100ns = 0;
        g_app.prevCpuTimes.clear();
        return;
    }

    static auto ntQueryInfoProc = []() -> NtQueryInformationProcessFn {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll) return nullptr;
        return reinterpret_cast<NtQueryInformationProcessFn>(
            reinterpret_cast<void*>(GetProcAddress(ntdll, "NtQueryInformationProcess")));
    }();

    FILETIME wallFt{};
    GetSystemTimeAsFileTime(&wallFt);
    uint64_t nowWall = FileTimeToU64(wallFt);

    std::unordered_set<DWORD> pidSet;
    pidSet.insert(GetCurrentProcessId());
    if (g_app.webviewBrowserPid != 0) {
        pidSet.insert(g_app.webviewBrowserPid);
    }

    std::vector<std::pair<DWORD, DWORD>> procTree;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                procTree.emplace_back(pe.th32ProcessID, pe.th32ParentProcessID);
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);

        bool added = true;
        while (added) {
            added = false;
            for (const auto& [pid, ppid] : procTree) {
                if (pidSet.count(ppid) && !pidSet.count(pid)) {
                    pidSet.insert(pid);
                    added = true;
                }
            }
        }
    }

    uint64_t totalPrivateWorkingSet = 0;
    uint64_t deltaProcTime = 0;
    std::unordered_map<DWORD, uint64_t> nextCpuTimes;

    for (DWORD pid : pidSet) {
        HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid);
        if (!hProc) {
            hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        }
        if (!hProc) continue;

        bool gotMem = false;
        if (ntQueryInfoProc) {
            VmCountersEx2 vmc2{};
            ULONG retLen = 0;
            LONG status = ntQueryInfoProc(hProc, 3 /* ProcessVmCounters */, &vmc2, sizeof(vmc2), &retLen);
            if (status >= 0 && vmc2.PrivateWorkingSetSize > 0) {
                totalPrivateWorkingSet += vmc2.PrivateWorkingSetSize;
                gotMem = true;
            }
        }
        if (!gotMem) {
            PROCESS_MEMORY_COUNTERS_EX pmcEx{};
            pmcEx.cb = sizeof(pmcEx);
            if (GetProcessMemoryInfo(hProc, reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&pmcEx), sizeof(pmcEx))) {
                totalPrivateWorkingSet += (pmcEx.PrivateUsage > 0 ? pmcEx.PrivateUsage : pmcEx.WorkingSetSize);
            }
        }

        FILETIME ftCreate{}, ftExit{}, ftKernel{}, ftUser{};
        if (GetProcessTimes(hProc, &ftCreate, &ftExit, &ftKernel, &ftUser)) {
            uint64_t procTime = FileTimeToU64(ftKernel) + FileTimeToU64(ftUser);
            nextCpuTimes[pid] = procTime;
            auto it = g_app.prevCpuTimes.find(pid);
            if (it != g_app.prevCpuTimes.end() && procTime >= it->second) {
                deltaProcTime += (procTime - it->second);
            }
        }
        CloseHandle(hProc);
    }

    double cpuPercent = 0.0;
    if (g_app.prevWall100ns != 0 && nowWall > g_app.prevWall100ns && g_app.cpuCount > 0) {
        uint64_t deltaWall = nowWall - g_app.prevWall100ns;
        cpuPercent = (100.0 * static_cast<double>(deltaProcTime)) /
                     (static_cast<double>(deltaWall) * static_cast<double>(g_app.cpuCount));
        cpuPercent = std::clamp(cpuPercent, 0.0, 100.0);
    }

    g_app.prevWall100ns = nowWall;
    g_app.prevCpuTimes = std::move(nextCpuTimes);

    double ramMb = static_cast<double>(totalPrivateWorkingSet) / (1024.0 * 1024.0);

    wchar_t jsonBuf[128];
    swprintf(jsonBuf, 128, L"{\"type\":\"sysStats\",\"cpu\":%.1f,\"ramMb\":%.1f}", cpuPercent, ramMb);
    PostJsonToUI(jsonBuf);
}

// --- WebMessage Dispatcher ---

void HandleWebMessage(ICoreWebView2WebMessageReceivedEventArgs* args) {
    LPWSTR rawJson = nullptr;
    if (FAILED(args->get_WebMessageAsJson(&rawJson)) || !rawJson) return;
    std::wstring msg(rawJson);
    CoTaskMemFree(rawJson);

    std::wstring type;
    if (!JsonGetString(msg, L"type", type)) return;

    if (type == L"ready") {
        g_app.uiReady = true;
        SendSettingsToUI();
        auto queued = std::move(g_app.pendingFiles);
        g_app.pendingFiles.clear();
        for (const auto& f : queued) {
            OpenFileInUI(f, false);
        }
        UpdateSystemStats();
    } else if (type == L"openDialog") {
        OpenFileDialogMulti();
    } else if (type == L"openFile") {
        std::wstring path;
        if (JsonGetString(msg, L"path", path) && !path.empty()) {
            std::wstring baseDir;
            if (!JsonGetString(msg, L"baseDir", baseDir) || baseDir.empty()) {
                baseDir = GetParentDir(g_app.activeFilePath);
            }
            std::wstring resolved = CombineAndResolvePath(baseDir, path);
            OpenFileInUI(resolved, false);
        }
    } else if (type == L"saveFile") {
        std::wstring path;
        std::wstring b64;
        JsonGetString(msg, L"path", path);
        if (JsonGetString(msg, L"contentBase64", b64)) {
            SaveFileFromUI(path, b64);
        }
    } else if (type == L"setActiveTab") {
        std::wstring path;
        JsonGetString(msg, L"path", path);
        SetActiveWatchTarget(path);
    } else if (type == L"openExternal") {
        std::wstring url;
        if (JsonGetString(msg, L"url", url)) {
            OpenExternalUrl(url);
        }
    } else if (type == L"setTheme") {
        bool dark = false;
        if (JsonGetBool(msg, L"dark", dark)) {
            ApplyTitlebarTheme(dark);
        }
    } else if (type == L"toggleFullscreen") {
        ToggleFullscreen();
    } else if (type == L"reload") {
        if (!g_app.activeFilePath.empty()) {
            OpenFileInUI(g_app.activeFilePath, true);
        }
    } else if (type == L"getSettings") {
        SendSettingsToUI();
    } else if (type == L"updateSettings") {
        bool startup = false;
        if (JsonGetBool(msg, L"startWithWindows", startup)) {
            SetStartWithWindows(startup);
        }
        bool tray = false;
        if (JsonGetBool(msg, L"minimizeToTray", tray)) {
            SetMinimizeToTraySetting(tray);
        }
        SendSettingsToUI();
    } else if (type == L"setDefaultMd") {
        RegisterDefaultMd(true);
        SendSettingsToUI();
    } else if (type == L"unregisterDefaultMd") {
        UnregisterDefaultMd();
        SendSettingsToUI();
    } else if (type == L"openWindowsDefaultApps") {
        ShellExecuteW(g_app.hwnd, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOWNORMAL);
    } else if (type == L"dropFiles") {
        ICoreWebView2WebMessageReceivedEventArgs2* args2 = nullptr;
        if (SUCCEEDED(args->QueryInterface(IID_ICoreWebView2WebMessageReceivedEventArgs2,
                                           reinterpret_cast<void**>(&args2))) && args2) {
            ICoreWebView2ObjectCollectionView* objs = nullptr;
            if (SUCCEEDED(args2->get_AdditionalObjects(&objs)) && objs) {
                UINT32 count = 0;
                objs->get_Count(&count);
                for (UINT32 i = 0; i < count; ++i) {
                    IUnknown* item = nullptr;
                    if (SUCCEEDED(objs->GetValueAtIndex(i, &item)) && item) {
                        ICoreWebView2File* wvFile = nullptr;
                        if (SUCCEEDED(item->QueryInterface(IID_ICoreWebView2File,
                                                           reinterpret_cast<void**>(&wvFile))) && wvFile) {
                            LPWSTR filePath = nullptr;
                            if (SUCCEEDED(wvFile->get_Path(&filePath)) && filePath) {
                                OpenFileInUI(filePath, false);
                                CoTaskMemFree(filePath);
                            }
                            wvFile->Release();
                        }
                        item->Release();
                    }
                }
                objs->Release();
            }
            args2->Release();
        }
    }
}

void InitWebView2() {
    wchar_t localAppData[MAX_PATH]{};
    std::wstring userDataDir;
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData))) {
        userDataDir = std::wstring(localAppData) + L"\\xm\\WebView2";
    } else {
        userDataDir = g_app.exeDir + L"\\WebView2Data";
    }

    auto* envHandler = MakeCallback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
        [](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(result) || !env) {
                MessageBoxW(
                    g_app.hwnd,
                    L"Không thể khởi tạo Microsoft Edge WebView2 Runtime.\nVui lòng cài đặt WebView2 Runtime trên Windows.",
                    kAppTitle,
                    MB_ICONERROR | MB_OK);
                return result;
            }
            g_app.env = env;
            g_app.env->AddRef();

            auto* ctrlHandler = MakeCallback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                [](HRESULT ctrlRes, ICoreWebView2Controller* controller) -> HRESULT {
                    if (FAILED(ctrlRes) || !controller) {
                        MessageBoxW(g_app.hwnd, L"Không thể tạo WebView2 Controller.", kAppTitle, MB_ICONERROR | MB_OK);
                        return ctrlRes;
                    }
                    g_app.controller = controller;
                    g_app.controller->AddRef();
                    g_app.controller->get_CoreWebView2(&g_app.webview);

                    if (g_app.webview) {
                        g_app.webview->get_BrowserProcessId(&g_app.webviewBrowserPid);
                        g_app.webview->QueryInterface(
                            IID_ICoreWebView2_3,
                            reinterpret_cast<void**>(&g_app.webview3));

                        ICoreWebView2Settings* settings = nullptr;
                        if (SUCCEEDED(g_app.webview->get_Settings(&settings)) && settings) {
                            settings->put_IsStatusBarEnabled(FALSE);
                            settings->put_AreDefaultContextMenusEnabled(TRUE);
                            settings->put_AreDevToolsEnabled(TRUE);
                            settings->put_IsZoomControlEnabled(FALSE);
                            settings->Release();
                        }

                        if (g_app.webview3) {
                            g_app.webview3->SetVirtualHostNameToFolderMapping(
                                L"app.xm",
                                g_app.uiDir.c_str(),
                                COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);
                        }

                        g_app.webview->AddWebResourceRequestedFilter(
                            L"https://local.xm/*",
                            COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

                        EventRegistrationToken resToken{};
                        auto* resHandler = MakeCallback<ICoreWebView2WebResourceRequestedEventHandler>(
                            [](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                                if (!g_app.env || !args) return S_OK;
                                ICoreWebView2WebResourceRequest* req = nullptr;
                                if (FAILED(args->get_Request(&req)) || !req) return S_OK;
                                LPWSTR uriRaw = nullptr;
                                HRESULT hrUri = req->get_Uri(&uriRaw);
                                req->Release();
                                if (FAILED(hrUri) || !uriRaw) return S_OK;

                                std::wstring uri(uriRaw);
                                CoTaskMemFree(uriRaw);

                                constexpr wchar_t kPrefix[] = L"https://local.xm/";
                                constexpr size_t kPrefixLen = (sizeof(kPrefix) / sizeof(wchar_t)) - 1;
                                if (_wcsnicmp(uri.c_str(), kPrefix, kPrefixLen) != 0) return S_OK;

                                std::wstring relPart = uri.substr(kPrefixLen);
                                size_t qpos = relPart.find_first_of(L"?#");
                                if (qpos != std::wstring::npos) {
                                    relPart = relPart.substr(0, qpos);
                                }
                                std::wstring decodedRel = UrlDecodeUtf8ToWide(relPart);
                                std::wstring baseDir = GetParentDir(g_app.activeFilePath);
                                std::wstring targetPath = baseDir.empty() ? L"" : CombineAndResolvePath(baseDir, decodedRel);

                                std::vector<uint8_t> bytes;
                                ICoreWebView2WebResourceResponse* resp = nullptr;
                                if (!targetPath.empty() && !IsDirectoryPath(targetPath) && ReadRawFileBytes(targetPath, bytes)) {
                                    IStream* stream = SHCreateMemStream(
                                        bytes.empty() ? nullptr : bytes.data(),
                                        static_cast<UINT>(bytes.size()));
                                    std::wstring headers = L"Content-Type: " + GetMimeTypeForPath(targetPath) +
                                                           L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-cache";
                                    if (SUCCEEDED(g_app.env->CreateWebResourceResponse(
                                            stream, 200, L"OK", headers.c_str(), &resp)) && resp) {
                                        args->put_Response(resp);
                                        resp->Release();
                                    }
                                    if (stream) stream->Release();
                                } else {
                                    if (SUCCEEDED(g_app.env->CreateWebResourceResponse(
                                            nullptr, 404, L"Not Found", L"Content-Type: text/plain\r\nAccess-Control-Allow-Origin: *", &resp)) && resp) {
                                        args->put_Response(resp);
                                        resp->Release();
                                    }
                                }
                                return S_OK;
                            });
                        g_app.webview->add_WebResourceRequested(resHandler, &resToken);
                        resHandler->Release();

                        EventRegistrationToken msgToken{};
                        auto* msgHandler = MakeCallback<ICoreWebView2WebMessageReceivedEventHandler>(
                            [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                                HandleWebMessage(args);
                                return S_OK;
                            });
                        g_app.webview->add_WebMessageReceived(msgHandler, &msgToken);
                        msgHandler->Release();

                        EventRegistrationToken newWinToken{};
                        auto* newWinHandler = MakeCallback<ICoreWebView2NewWindowRequestedEventHandler>(
                            [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                                LPWSTR uri = nullptr;
                                if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                                    OpenExternalUrl(uri);
                                    CoTaskMemFree(uri);
                                }
                                args->put_Handled(TRUE);
                                return S_OK;
                            });
                        g_app.webview->add_NewWindowRequested(newWinHandler, &newWinToken);
                        newWinHandler->Release();

                        EventRegistrationToken navToken{};
                        auto* navHandler = MakeCallback<ICoreWebView2NavigationStartingEventHandler>(
                            [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                                LPWSTR uri = nullptr;
                                if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                                    std::wstring u(uri);
                                    CoTaskMemFree(uri);
                                    if (_wcsnicmp(u.c_str(), L"https://app.xm/", 15) != 0) {
                                        args->put_Cancel(TRUE);
                                        OpenExternalUrl(u);
                                    }
                                }
                                return S_OK;
                            });
                        g_app.webview->add_NavigationStarting(navHandler, &navToken);
                        navHandler->Release();

                        g_app.webview->Navigate(L"https://app.xm/index.html");
                    }

                    ResizeWebView();
                    g_app.controller->put_IsVisible(TRUE);
                    return S_OK;
                });

            HRESULT hrCtrl = env->CreateCoreWebView2Controller(g_app.hwnd, ctrlHandler);
            ctrlHandler->Release();
            return hrCtrl;
        });

    HRESULT hr = g_app.createEnv(nullptr, userDataDir.c_str(), nullptr, envHandler);
    envHandler->Release();
    if (FAILED(hr)) {
        MessageBoxW(
            g_app.hwnd,
            L"Không tìm thấy Microsoft Edge WebView2 Runtime trên máy.",
            kAppTitle,
            MB_ICONERROR | MB_OK);
    }
}

void ShowTrayContextMenu(HWND hwnd) {
    POINT pt{};
    GetCursorPos(&pt);
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING, kCmdTrayRestore, L"Mở XM Markdown Viewer");
    AppendMenuW(menu, MF_STRING, kCmdTrayOpen, L"Mở tệp...");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kCmdTrayExit, L"Thoát hẳn");

    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            SetTimer(hwnd, kReloadTimerId, kReloadIntervalMs, nullptr);
            SetTimer(hwnd, kStatsTimerId, kStatsIntervalMs, nullptr);
            return 0;

        case WM_SIZE:
            ResizeWebView();
            return 0;

        case WM_DPICHANGED: {
            const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
            if (suggested) {
                SetWindowPos(
                    hwnd,
                    nullptr,
                    suggested->left,
                    suggested->top,
                    suggested->right - suggested->left,
                    suggested->bottom - suggested->top,
                    SWP_NOZORDER | SWP_NOACTIVATE);
            }
            ResizeWebView();
            return 0;
        }

        case WM_SETFOCUS:
            if (g_app.controller) {
                g_app.controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
            }
            return 0;

        case WM_TIMER:
            if (wParam == kReloadTimerId) {
                HandleLiveReloadTick();
            } else if (wParam == kStatsTimerId) {
                UpdateSystemStats();
            }
            return 0;

        case kTrayCallbackMsg:
            if (lParam == WM_LBUTTONUP || lParam == WM_LBUTTONDBLCLK) {
                ShowAndFocusWindow();
            } else if (lParam == WM_RBUTTONUP) {
                ShowTrayContextMenu(hwnd);
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case kCmdTrayRestore:
                    ShowAndFocusWindow();
                    return 0;
                case kCmdTrayOpen:
                    ShowAndFocusWindow();
                    OpenFileDialogMulti();
                    return 0;
                case kCmdTrayExit:
                    g_app.forceExit = true;
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                    return 0;
            }
            break;

        case WM_COPYDATA: {
            const COPYDATASTRUCT* cds = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
            if (cds && cds->dwData == kCopyDataMagic) {
                ShowAndFocusWindow();
                if (cds->lpData && cds->cbData >= sizeof(wchar_t)) {
                    size_t wcharCount = cds->cbData / sizeof(wchar_t);
                    std::wstring payload(reinterpret_cast<const wchar_t*>(cds->lpData), wcharCount);
                    while (!payload.empty() && payload.back() == L'\0') {
                        payload.pop_back();
                    }
                    size_t start = 0;
                    while (start < payload.size()) {
                        size_t nl = payload.find(L'\n', start);
                        std::wstring part = (nl == std::wstring::npos)
                                                ? payload.substr(start)
                                                : payload.substr(start, nl - start);
                        if (!part.empty()) {
                            OpenFileInUI(part, false);
                        }
                        if (nl == std::wstring::npos) break;
                        start = nl + 1;
                    }
                }
                return TRUE;
            }
            break;
        }

        case WM_CLOSE:
            if (g_app.minimizeToTray && !g_app.forceExit) {
                ShowWindow(hwnd, SW_HIDE);
                AddTrayIcon();
                return 0;
            }
            RemoveTrayIcon();
            KillTimer(hwnd, kReloadTimerId);
            KillTimer(hwnd, kStatsTimerId);
            if (g_app.controller) {
                g_app.controller->Close();
                g_app.controller->Release();
                g_app.controller = nullptr;
            }
            if (g_app.webview3) {
                g_app.webview3->Release();
                g_app.webview3 = nullptr;
            }
            if (g_app.webview) {
                g_app.webview->Release();
                g_app.webview = nullptr;
            }
            if (g_app.env) {
                g_app.env->Release();
                g_app.env = nullptr;
            }
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            RemoveTrayIcon();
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
    if (pid) {
        AllowSetForegroundWindow(pid);
    }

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

void EnableDpiAwarenessFallback() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) return;
    using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
    auto fn = reinterpret_cast<SetDpiCtxFn>(
        reinterpret_cast<void*>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")));
    if (fn) {
        fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)));
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    EnableDpiAwarenessFallback();

    SYSTEM_INFO sysInfo{};
    GetSystemInfo(&sysInfo);
    g_app.cpuCount = std::max<DWORD>(1, sysInfo.dwNumberOfProcessors);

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

    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hrCom)) {
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    g_app.exePath = GetExePath();
    g_app.exeDir = GetParentDir(g_app.exePath);
    g_app.uiDir = g_app.exeDir + L"\\ui";
    g_app.minimizeToTray = GetMinimizeToTraySetting();
    g_app.pendingFiles = std::move(cliFiles);

    std::wstring loaderPath = g_app.exeDir + L"\\WebView2Loader.dll";
    g_app.loaderDll = LoadLibraryW(loaderPath.c_str());
    if (!g_app.loaderDll) {
        MessageBoxW(
            nullptr,
            L"Không tìm thấy WebView2Loader.dll cùng thư mục với xm.exe.",
            kAppTitle,
            MB_ICONERROR | MB_OK);
        CoUninitialize();
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    g_app.createEnv = reinterpret_cast<CreateWebView2EnvFn>(
        reinterpret_cast<void*>(GetProcAddress(g_app.loaderDll, "CreateCoreWebView2EnvironmentWithOptions")));
    if (!g_app.createEnv) {
        MessageBoxW(
            nullptr,
            L"WebView2Loader.dll không hợp lệ (thiếu CreateCoreWebView2EnvironmentWithOptions).",
            kAppTitle,
            MB_ICONERROR | MB_OK);
        FreeLibrary(g_app.loaderDll);
        CoUninitialize();
        if (hMutex) CloseHandle(hMutex);
        return 1;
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
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kWindowClass;

    if (!RegisterClassExW(&wc)) {
        FreeLibrary(g_app.loaderDll);
        CoUninitialize();
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    int areaW = workArea.right - workArea.left;
    int areaH = workArea.bottom - workArea.top;
    int winW = std::min(1220, std::max(840, areaW - 120));
    int winH = std::min(840, std::max(600, areaH - 100));
    int winX = workArea.left + (areaW - winW) / 2;
    int winY = workArea.top + (areaH - winH) / 2;

    g_app.hwnd = CreateWindowExW(
        0,
        kWindowClass,
        kAppTitle,
        WS_OVERLAPPEDWINDOW,
        winX, winY, winW, winH,
        nullptr,
        nullptr,
        hInstance,
        nullptr);

    if (!g_app.hwnd) {
        FreeLibrary(g_app.loaderDll);
        CoUninitialize();
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    if (g_app.startHidden && g_app.minimizeToTray && g_app.pendingFiles.empty()) {
        ShowWindow(g_app.hwnd, SW_HIDE);
        AddTrayIcon();
    } else {
        ShowWindow(g_app.hwnd, nCmdShow);
        UpdateWindow(g_app.hwnd);
    }

    InitWebView2();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_app.loaderDll) {
        FreeLibrary(g_app.loaderDll);
        g_app.loaderDll = nullptr;
    }
    CoUninitialize();
    if (hMutex) CloseHandle(hMutex);
    return static_cast<int>(msg.wParam);
}

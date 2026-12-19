#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wintrust.h>
#include <softpub.h>
#include <bcrypt.h>
#include <iphlpapi.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <thread>
#include <atomic>
#include <mutex>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

enum Controls {
    IDC_EDIT_PATH = 101,
    IDC_BTN_BROWSE,
    IDC_BTN_SCAN,
    IDC_BTN_STOP,
    IDC_BTN_FULLSCREEN,
    IDC_TAB_MAIN,
    IDC_BTN_KILL,
    IDC_BTN_QUAR,
    IDC_BTN_RESTORE,
    IDC_BTN_ALLOW,
    IDC_BTN_REFRESH,
    IDC_BTN_FOLDER,
    IDC_BTN_PROPS,
    IDC_BTN_HOSTS,
    IDC_BTN_EXPORT,
    IDC_LIST_MAIN,
    IDC_STATUS,
    IDC_AUTHOR
};

enum AppMsg {
    WM_APP_ROW = WM_APP + 1,
    WM_APP_STATUS,
    WM_APP_CLEAR,
    WM_APP_DONE
};

enum TabId {
    TAB_PROC = 0,
    TAB_NET = 1,
    TAB_STARTUP = 2,
    TAB_SCAN = 3,
    TAB_QUAR = 4
};

enum MenuCmd {
    IDM_KILL_PROC = 2001,
    IDM_KILL_TREE,
    IDM_QUAR,
    IDM_RESTORE,
    IDM_DELETE_QUAR,
    IDM_OPEN_FOLDER,
    IDM_PROPS,
    IDM_COPY_COL1,
    IDM_COPY_COL3,
    IDM_ADD_ALLOW
};

struct RowData {
    uint64_t gen;
    std::wstring c0;
    std::wstring c1;
    std::wstring c2;
    std::wstring c3;
    std::wstring iconPath;
    int fallbackIcon;
};

static const COLORREF CLR_BLACK    = RGB(0, 0, 0);
static const COLORREF CLR_PANEL    = RGB(14, 14, 14);
static const COLORREF CLR_PANEL_HI = RGB(30, 30, 30);
static const COLORREF CLR_YELLOW   = RGB(255, 204, 0);
static const COLORREF CLR_YELLOW_HI= RGB(255, 224, 72);
static const COLORREF CLR_RED      = RGB(224, 38, 38);
static const COLORREF CLR_TEXT     = RGB(255, 214, 51);
static const COLORREF CLR_MUTED    = RGB(168, 152, 92);

static HBRUSH g_brBlack = nullptr;
static HBRUSH g_brPanel = nullptr;
static HBRUSH g_brYellow = nullptr;
static HFONT g_hFontTitle = nullptr;
static HFONT g_hFontUI = nullptr;
static HICON g_hHeaderIcon = nullptr;
static HANDLE g_hMemFontRes = nullptr;
static bool g_fontDiskLoaded = false;
static std::wstring g_fontFace = L"Warface";
static std::wstring g_fontTag = L"NONE";
static HIMAGELIST g_hImgSmall = nullptr;

static HWND g_hEditPath = nullptr;
static HWND g_hTab = nullptr;
static HWND g_hList = nullptr;
static HWND g_hStatus = nullptr;
static HWND g_hAuthor = nullptr;

static int g_activeTab = TAB_PROC;
static bool g_fullscreen = false;
static WINDOWPLACEMENT g_prevPlacement{ sizeof(WINDOWPLACEMENT) };
static LONG g_prevStyle = 0;
static LONG g_prevExStyle = 0;

static std::atomic<bool> g_stop{false};
static std::atomic<bool> g_running{false};
static std::atomic<uint64_t> g_gen{1};
static std::atomic<size_t> g_highCount{0};
static std::atomic<size_t> g_medCount{0};

static std::mutex g_mtx;
static std::vector<RowData> g_rows;
static std::map<std::wstring, int> g_iconCache;
static std::set<std::wstring> g_allowHashes;
static std::set<std::wstring> g_blockHashes;

static std::wstring GetExeDir() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    PathRemoveFileSpecW(buf);
    return buf;
}

static std::wstring ToLower(std::wstring s) {
    for (auto& c : s) c = towlower(c);
    return s;
}

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
    return out;
}

static std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n, nullptr, nullptr);
    return out;
}

static std::string JsonEscape(const std::wstring& ws) {
    std::string s = WideToUtf8(ws);
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else out.push_back((char)c);
    }
    return out;
}

static void EnablePrivilege(const wchar_t* privName) {
    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) return;
    TOKEN_PRIVILEGES tp{};
    if (LookupPrivilegeValueW(nullptr, privName, &tp.Privileges[0].Luid)) {
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), nullptr, nullptr);
    }
    CloseHandle(hToken);
}

static int CALLBACK EnumWarfaceProc(const LOGFONTW* lf, const TEXTMETRICW*, DWORD, LPARAM lParam) {
    if (!lf || !lf->lfFaceName[0]) return 1;
    std::wstring name = lf->lfFaceName;
    if (ToLower(name).find(L"warface") != std::wstring::npos) {
        *reinterpret_cast<std::wstring*>(lParam) = name;
        return 0;
    }
    return 1;
}

static HFONT MakeWarfaceFont(int height, int weight) {
    return CreateFontW(
        height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, g_fontFace.c_str()
    );
}

static void InitTheme(HINSTANCE hInst) {
    EnablePrivilege(SE_DEBUG_NAME);

    g_brBlack  = CreateSolidBrush(CLR_BLACK);
    g_brPanel  = CreateSolidBrush(CLR_PANEL);
    g_brYellow = CreateSolidBrush(CLR_YELLOW);
    g_fontTag  = L"ERR";

    g_hHeaderIcon = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(101), IMAGE_ICON, 28, 28, LR_DEFAULTCOLOR));
    if (!g_hHeaderIcon) {
        g_hHeaderIcon = LoadIconW(hInst, MAKEINTRESOURCEW(101));
    }

    DWORD resErr = 0;
    DWORD diskErr = 0;

    HRSRC hRes = FindResourceW(hInst, MAKEINTRESOURCEW(201), RT_RCDATA);
    if (hRes) {
        DWORD sz = SizeofResource(hInst, hRes);
        HGLOBAL hMem = LoadResource(hInst, hRes);
        void* ptr = hMem ? LockResource(hMem) : nullptr;
        if (ptr && sz > 0) {
            DWORD installed = 0;
            HANDLE hFont = AddFontMemResourceEx(ptr, sz, nullptr, &installed);
            if (hFont && installed > 0) {
                g_hMemFontRes = hFont;
                g_fontTag = L"RES";
            } else {
                if (hFont) RemoveFontMemResourceEx(hFont);
                resErr = GetLastError();
            }
        } else {
            resErr = GetLastError();
        }
    } else {
        resErr = GetLastError();
    }

    if (!g_hMemFontRes) {
        fs::path localFont = fs::path(GetExeDir()) / L"warface.ttf";
        std::error_code ec;
        if (fs::exists(localFont, ec)) {
            if (AddFontResourceExW(localFont.c_str(), FR_PRIVATE, nullptr) > 0) {
                g_fontDiskLoaded = true;
                g_fontTag = L"DISK";
            } else {
                diskErr = GetLastError();
            }
        } else {
            diskErr = ERROR_FILE_NOT_FOUND;
        }
    }

    HDC hdcScr = GetDC(nullptr);
    LOGFONTW probe{};
    probe.lfCharSet = DEFAULT_CHARSET;
    std::wstring found = L"Warface";
    EnumFontFamiliesExW(hdcScr, &probe, EnumWarfaceProc, (LPARAM)&found, 0);
    ReleaseDC(nullptr, hdcScr);
    g_fontFace = found;

    if (g_hMemFontRes || g_fontDiskLoaded) {
        g_fontTag += L":" + g_fontFace;
    } else {
        g_fontTag = L"ERR(R=" + std::to_wstring(resErr) + L",D=" + std::to_wstring(diskErr) + L")";
    }

    SendMessageTimeoutW(HWND_BROADCAST, WM_FONTCHANGE, 0, 0, SMTO_ABORTIFHUNG, 200, nullptr);

    g_hFontTitle = MakeWarfaceFont(-26, FW_HEAVY);
    g_hFontUI    = MakeWarfaceFont(-15, FW_BOLD);

    g_hImgSmall = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 128, 128);
    const wchar_t* sysIcons[] = {
        IDI_APPLICATION, IDI_SHIELD, IDI_WINLOGO, IDI_WARNING, IDI_INFORMATION
    };
    for (auto id : sysIcons) {
        HICON hIc = LoadIconW(nullptr, id);
        if (hIc) ImageList_AddIcon(g_hImgSmall, hIc);
    }
}

static void CleanupTheme() {
    if (g_hHeaderIcon) {
        DestroyIcon(g_hHeaderIcon);
        g_hHeaderIcon = nullptr;
    }
    if (g_hImgSmall) ImageList_Destroy(g_hImgSmall);
    if (g_hFontTitle) DeleteObject(g_hFontTitle);
    if (g_hFontUI) DeleteObject(g_hFontUI);
    if (g_brBlack) DeleteObject(g_brBlack);
    if (g_brPanel) DeleteObject(g_brPanel);
    if (g_brYellow) DeleteObject(g_brYellow);
    if (g_hMemFontRes) RemoveFontMemResourceEx(g_hMemFontRes);
    if (g_fontDiskLoaded) {
        fs::path localFont = fs::path(GetExeDir()) / L"warface.ttf";
        RemoveFontResourceExW(localFont.c_str(), FR_PRIVATE, nullptr);
    }
}

static int GetFileIconIndex(const std::wstring& path, int fallback) {
    if (path.empty() || path == L"-") return fallback;
    std::wstring key = ToLower(path);
    auto it = g_iconCache.find(key);
    if (it != g_iconCache.end()) return it->second;

    SHFILEINFOW sfi{};
    DWORD_PTR res = SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON);
    int idx = fallback;
    if (res && sfi.hIcon) {
        idx = ImageList_AddIcon(g_hImgSmall, sfi.hIcon);
        DestroyIcon(sfi.hIcon);
    } else {
        SHFILEINFOW sfiExt{};
        const wchar_t* ext = PathFindExtensionW(path.c_str());
        if (ext && *ext && SHGetFileInfoW(ext, FILE_ATTRIBUTE_NORMAL, &sfiExt, sizeof(sfiExt),
            SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES) && sfiExt.hIcon) {
            idx = ImageList_AddIcon(g_hImgSmall, sfiExt.hIcon);
            DestroyIcon(sfiExt.hIcon);
        }
    }
    g_iconCache[key] = idx;
    return idx;
}

static void PostRow(HWND hwnd, uint64_t gen, const std::wstring& c0, const std::wstring& c1,
    const std::wstring& c2, const std::wstring& c3, const std::wstring& iconPath = L"", int fallback = 0) {
    PostMessageW(hwnd, WM_APP_ROW, 0, reinterpret_cast<LPARAM>(new RowData{ gen, c0, c1, c2, c3, iconPath, fallback }));
}

static void PostStatus(HWND hwnd, const std::wstring& s) {
    PostMessageW(hwnd, WM_APP_STATUS, 0, reinterpret_cast<LPARAM>(new std::wstring(s)));
}

static void ApplyWarfaceToAll(HWND hwnd) {
    SendMessageW(hwnd, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    HWND controls[] = { g_hEditPath, g_hTab, g_hList, g_hStatus, g_hAuthor };
    for (HWND c : controls) {
        if (c) SendMessageW(c, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    }
    int btnIds[] = {
        IDC_BTN_BROWSE, IDC_BTN_SCAN, IDC_BTN_STOP, IDC_BTN_FULLSCREEN,
        IDC_BTN_KILL, IDC_BTN_QUAR, IDC_BTN_RESTORE, IDC_BTN_ALLOW,
        IDC_BTN_REFRESH, IDC_BTN_FOLDER, IDC_BTN_PROPS, IDC_BTN_HOSTS, IDC_BTN_EXPORT
    };
    for (int id : btnIds) {
        HWND b = GetDlgItem(hwnd, id);
        if (b) SendMessageW(b, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    }
    if (g_hList) {
        HWND hdr = ListView_GetHeader(g_hList);
        if (hdr) SendMessageW(hdr, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    }
}

static void SetListColumns(int tab) {
    while (ListView_DeleteColumn(g_hList, 0)) {}
    const wchar_t* hProc[4]    = { L"PID", L"PROCESS / ПРОЦЕСС", L"STATUS / СТАТУС", L"PATH / ПУТЬ" };
    const wchar_t* hNet[4]     = { L"STATE", L"LOCAL -> REMOTE", L"PROCESS / PID", L"RISK / ОЦЕНКА" };
    const wchar_t* hStartup[4] = { L"TYPE", L"NAME / ИМЯ", L"CMD / КОМАНДА", L"SOURCE" };
    const wchar_t* hScan[4]    = { L"RISK", L"FILE / ФАЙЛ", L"REASON / ПРИЧИНА", L"SHA-256" };
    const wchar_t** hdr = hProc;
    if (tab == TAB_NET) hdr = hNet;
    else if (tab == TAB_STARTUP) hdr = hStartup;
    else if (tab == TAB_SCAN || tab == TAB_QUAR) hdr = hScan;

    RECT rc{};
    GetClientRect(g_hList, &rc);
    int totalW = std::max(600, (int)rc.right - 24);
    int widths[4] = {
        std::max(90, totalW * 10 / 100),
        std::max(180, totalW * 27 / 100),
        std::max(160, totalW * 23 / 100),
        std::max(200, totalW * 40 / 100)
    };

    LVCOLUMNW col{};
    col.mask = LVCF_TEXT | LVCF_WIDTH;
    for (int i = 0; i < 4; ++i) {
        col.pszText = const_cast<LPWSTR>(hdr[i]);
        col.cx = widths[i];
        ListView_InsertColumn(g_hList, i, &col);
    }
    HWND hHdr = ListView_GetHeader(g_hList);
    if (hHdr) SendMessageW(hHdr, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
}

static void LoadHashLists() {
    g_allowHashes.clear();
    g_blockHashes.clear();
    fs::path dir(GetExeDir());
    auto loadFile = [](const fs::path& file, std::set<std::wstring>& dst) {
        std::ifstream f(file, std::ios::binary);
        if (!f) return;
        std::string line;
        while (std::getline(f, line)) {
            auto p = line.find('#');
            if (p != std::string::npos) line = line.substr(0, p);
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || isspace((unsigned char)line.back()))) line.pop_back();
            while (!line.empty() && isspace((unsigned char)line.front())) line.erase(line.begin());
            if (!line.empty()) dst.insert(ToLower(Utf8ToWide(line)));
        }
    };
    loadFile(dir / L"hashes_allow.txt", g_allowHashes);
    loadFile(dir / L"hashes_block.txt", g_blockHashes);
}

static bool IsSignedAuthenticode(const std::wstring& path) {
    WINTRUST_FILE_INFO fi{};
    fi.cbStruct = sizeof(fi);
    fi.pcwszFilePath = path.c_str();
    GUID policy = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    WINTRUST_DATA wd{};
    wd.cbStruct = sizeof(wd);
    wd.dwUIChoice = WTD_UI_NONE;
    wd.fdwRevocationChecks = WTD_REVOKE_NONE;
    wd.dwUnionChoice = WTD_CHOICE_FILE;
    wd.pFile = &fi;
    wd.dwStateAction = WTD_STATEACTION_VERIFY;
    LONG status = WinVerifyTrust(nullptr, &policy, &wd);
    wd.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust(nullptr, &policy, &wd);
    return status == ERROR_SUCCESS;
}

static bool AnalyzeFile(const std::wstring& path, std::wstring& shaHex, double& entropy, bool& peWx, bool& hasOverlay) {
    shaHex.clear();
    entropy = 0.0;
    peWx = false;
    hasOverlay = false;

    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER fSize{};
    GetFileSizeEx(hFile, &fSize);

    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    DWORD objLen = 0, cbData = 0;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
        CloseHandle(hFile);
        return false;
    }
    BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&objLen, sizeof(objLen), &cbData, 0);
    std::vector<BYTE> hashObj(objLen);
    BCryptCreateHash(hAlg, &hHash, hashObj.data(), objLen, nullptr, 0, 0);

    uint64_t freq[256]{};
    uint64_t total = 0;
    std::vector<BYTE> buf(65536);
    DWORD read = 0;
    bool peChecked = false;

    while (ReadFile(hFile, buf.data(), (DWORD)buf.size(), &read, nullptr) && read > 0) {
        BCryptHashData(hHash, buf.data(), read, 0);
        for (DWORD i = 0; i < read; ++i) freq[buf[i]]++;
        total += read;

        if (!peChecked && read >= 0x400 && buf[0] == 'M' && buf[1] == 'Z') {
            peChecked = true;
            DWORD peOff = *reinterpret_cast<DWORD*>(&buf[0x3C]);
            if (peOff + 0x18 + 40 < read && buf[peOff] == 'P' && buf[peOff + 1] == 'E') {
                WORD numSec = *reinterpret_cast<WORD*>(&buf[peOff + 6]);
                WORD optHdr = *reinterpret_cast<WORD*>(&buf[peOff + 20]);
                DWORD secStart = peOff + 24 + optHdr;
                DWORD maxEnd = 0;
                for (WORD s = 0; s < std::min<WORD>(numSec, 24); ++s) {
                    DWORD off = secStart + s * 40;
                    if (off + 40 > read) break;
                    DWORD rawSize = *reinterpret_cast<DWORD*>(&buf[off + 16]);
                    DWORD rawPtr  = *reinterpret_cast<DWORD*>(&buf[off + 20]);
                    DWORD ch      = *reinterpret_cast<DWORD*>(&buf[off + 36]);
                    if ((ch & IMAGE_SCN_MEM_WRITE) && (ch & IMAGE_SCN_MEM_EXECUTE)) peWx = true;
                    if (rawPtr + rawSize > maxEnd) maxEnd = rawPtr + rawSize;
                }
                if (maxEnd > 0 && fSize.QuadPart > (LONGLONG)maxEnd + 4096) hasOverlay = true;
            }
        }
    }
    CloseHandle(hFile);

    BYTE digest[32]{};
    BCryptFinishHash(hHash, digest, sizeof(digest), 0);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);

    if (total > 0) {
        for (int i = 0; i < 256; ++i) {
            if (!freq[i]) continue;
            double p = (double)freq[i] / (double)total;
            entropy -= p * std::log2(p);
        }
    }

    std::wstringstream ss;
    ss << std::hex << std::setfill(L'0');
    for (BYTE b : digest) ss << std::setw(2) << (int)b;
    shaHex = ss.str();
    return true;
}

static bool HasDoubleExtension(const std::wstring& name) {
    std::wstring low = ToLower(name);
    const wchar_t* risky[] = { L".exe", L".scr", L".bat", L".cmd", L".vbs", L".ps1", L".js", L".hta" };
    const wchar_t* decoys[] = { L".pdf", L".doc", L".docx", L".xls", L".jpg", L".png", L".txt", L".zip" };
    for (auto ext : risky) {
        size_t len = wcslen(ext);
        if (low.size() > len && low.rfind(ext) == low.size() - len) {
            std::wstring prefix = low.substr(0, low.size() - len);
            for (auto d : decoys) {
                size_t dlen = wcslen(d);
                if (prefix.size() > dlen && prefix.rfind(d) == prefix.size() - dlen) return true;
            }
        }
    }
    return false;
}

static const wchar_t* TcpStateName(DWORD state) {
    switch (state) {
    case MIB_TCP_STATE_CLOSED:     return L"CLOSED";
    case MIB_TCP_STATE_LISTEN:     return L"LISTEN";
    case MIB_TCP_STATE_SYN_SENT:   return L"SYN_SENT";
    case MIB_TCP_STATE_SYN_RCVD:   return L"SYN_RCVD";
    case MIB_TCP_STATE_ESTAB:      return L"ESTABLISHED";
    case MIB_TCP_STATE_FIN_WAIT1:  return L"FIN_WAIT1";
    case MIB_TCP_STATE_FIN_WAIT2:  return L"FIN_WAIT2";
    case MIB_TCP_STATE_CLOSE_WAIT: return L"CLOSE_WAIT";
    case MIB_TCP_STATE_CLOSING:    return L"CLOSING";
    case MIB_TCP_STATE_LAST_ACK:   return L"LAST_ACK";
    case MIB_TCP_STATE_TIME_WAIT:  return L"TIME_WAIT";
    default:                       return L"TCP";
    }
}

static void ScanWorker(HWND hwnd, uint64_t gen, std::wstring root) {
    g_running = true;
    g_stop = false;
    g_highCount = 0;
    g_medCount = 0;
    LoadHashLists();

    std::vector<std::wstring> stack{ root };
    size_t scanned = 0, hits = 0;

    while (!stack.empty() && !g_stop && gen == g_gen.load()) {
        std::wstring dir = stack.back();
        stack.pop_back();

        WIN32_FIND_DATAW fd{};
        HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) continue;

        do {
            if (g_stop || gen != g_gen.load()) break;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring full = dir + L"\\" + fd.cFileName;

            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) stack.push_back(full);
                continue;
            }

            scanned++;
            if (scanned % 200 == 0) {
                PostStatus(hwnd, L"СКАН: " + std::to_wstring(scanned) +
                    L" | HIGH: " + std::to_wstring(g_highCount.load()) +
                    L" | MED: " + std::to_wstring(g_medCount.load()));
            }

            std::wstring ext = ToLower(PathFindExtensionW(fd.cFileName));
            bool isExec = (ext == L".exe" || ext == L".dll" || ext == L".scr" || ext == L".sys" ||
                ext == L".ps1" || ext == L".vbs" || ext == L".bat" || ext == L".hta" || ext == L".lnk");
            bool dbl = HasDoubleExtension(fd.cFileName);
            if (!isExec && !dbl) continue;

            std::wstring sha;
            double entropy = 0.0;
            bool wx = false, overlay = false;
            if (!AnalyzeFile(full, sha, entropy, wx, overlay)) continue;
            if (g_allowHashes.count(sha)) continue;

            std::vector<std::wstring> reasons;
            std::wstring risk = L"LOW";
            std::wstring low = ToLower(full);

            if (g_blockHashes.count(sha)) { reasons.push_back(L"BLOCK_HASH"); risk = L"HIGH"; }
            if (dbl) { reasons.push_back(L"DOUBLE_EXT"); risk = L"HIGH"; }
            if (wx) { reasons.push_back(L"PE_RWX"); if (risk != L"HIGH") risk = L"MED"; }
            if (overlay) { reasons.push_back(L"OVERLAY"); if (risk == L"LOW") risk = L"MED"; }
            if (entropy >= 7.35) { reasons.push_back(L"HIGH_ENTROPY"); if (risk != L"HIGH") risk = L"MED"; }
            if ((ext == L".exe" || ext == L".scr" || ext == L".bat") &&
                (low.find(L"\\temp\\") != std::wstring::npos || low.find(L"\\users\\public\\") != std::wstring::npos)) {
                reasons.push_back(L"DROPPER_PATH");
                risk = L"HIGH";
            }
            if ((ext == L".exe" || ext == L".sys") && !IsSignedAuthenticode(full)) {
                reasons.push_back(L"UNSIGNED");
                if (risk == L"LOW") risk = L"MED";
            }

            if (!reasons.empty()) {
                if (risk == L"HIGH") g_highCount++;
                else if (risk == L"MED") g_medCount++;

                std::wstring joined;
                for (size_t i = 0; i < reasons.size(); ++i) {
                    if (i) joined += L", ";
                    joined += reasons[i];
                }
                std::wstringstream rs;
                rs << joined << L" (H=" << std::fixed << std::setprecision(2) << entropy << L")";
                PostRow(hwnd, gen, risk, full, rs.str(), sha, full, (risk == L"HIGH") ? 3 : 0);
                hits++;
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }

    if (gen == g_gen.load()) {
        PostStatus(hwnd, (g_stop ? L"ОСТАНОВЛЕНО. " : L"ГОТОВО. ") + std::wstring(L"ФАЙЛОВ: ") +
            std::to_wstring(scanned) + L" | УГРОЗ: " + std::to_wstring(hits) +
            L" (HIGH: " + std::to_wstring(g_highCount.load()) + L", MED: " + std::to_wstring(g_medCount.load()) + L")");
    }
    g_running = false;
    PostMessageW(hwnd, WM_APP_DONE, 0, 0);
}

static void LoadProcesses(HWND hwnd, uint64_t gen) {
    SendMessageW(hwnd, WM_APP_CLEAR, 0, 0);
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    size_t total = 0;
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (gen != g_gen.load()) break;
            DWORD pid = pe.th32ProcessID;
            if (!pid) continue;
            std::wstring name = pe.szExeFile;
            std::wstring path = L"-";
            std::wstring status = L"OK";
            int fb = 0;

            HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (hProc) {
                wchar_t exe[MAX_PATH]{};
                DWORD sz = MAX_PATH;
                if (QueryFullProcessImageNameW(hProc, 0, exe, &sz)) {
                    path = exe;
                    std::wstring low = ToLower(path);
                    if (low.find(L"\\appdata\\") != std::wstring::npos ||
                        low.find(L"\\temp\\") != std::wstring::npos ||
                        low.find(L"\\users\\public\\") != std::wstring::npos) {
                        status = L"HIGH (PATH)";
                        fb = 3;
                    } else if (!IsSignedAuthenticode(path)) {
                        status = L"MED (UNSIGNED)";
                        fb = 3;
                    } else {
                        fb = 1;
                    }
                }
                CloseHandle(hProc);
            }
            PostRow(hwnd, gen, std::to_wstring(pid), name, status, path, path, fb);
            total++;
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
    if (gen == g_gen.load()) {
        PostStatus(hwnd, L"ПРОЦЕССЫ: " + std::to_wstring(total) + L" | " + g_fontTag);
    }
}

static void LoadNetwork(HWND hwnd, uint64_t gen, bool externalOnly) {
    SendMessageW(hwnd, WM_APP_CLEAR, 0, 0);
    std::map<DWORD, std::pair<std::wstring, std::wstring>> procMap;
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(hSnap, &pe)) {
            do {
                std::wstring exePath;
                HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
                if (hProc) {
                    wchar_t buf[MAX_PATH]{};
                    DWORD sz = MAX_PATH;
                    if (QueryFullProcessImageNameW(hProc, 0, buf, &sz)) exePath = buf;
                    CloseHandle(hProc);
                }
                procMap[pe.th32ProcessID] = { pe.szExeFile, exePath };
            } while (Process32NextW(hSnap, &pe));
        }
        CloseHandle(hSnap);
    }

    DWORD size = 0;
    GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
    std::vector<BYTE> buf(size);
    if (GetExtendedTcpTable(buf.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) != NO_ERROR) return;

    auto* tbl = reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buf.data());
    size_t shown = 0;
    for (DWORD i = 0; i < tbl->dwNumEntries && gen == g_gen.load(); ++i) {
        const auto& r = tbl->table[i];
        in_addr la{}, ra{};
        la.S_un.S_addr = r.dwLocalAddr;
        ra.S_un.S_addr = r.dwRemoteAddr;
        wchar_t lStr[64]{}, rStr[64]{};
        InetNtopW(AF_INET, &la, lStr, 64);
        InetNtopW(AF_INET, &ra, rStr, 64);
        int lPort = ntohs((u_short)r.dwLocalPort);
        int rPort = ntohs((u_short)r.dwRemotePort);

        bool isLoop = (r.dwRemoteAddr == 0 || (r.dwRemoteAddr & 0xFF) == 127);
        if (externalOnly && isLoop) continue;

        std::wstring pair = std::wstring(lStr) + L":" + std::to_wstring(lPort) + L" -> " + rStr + L":" + std::to_wstring(rPort);
        auto it = procMap.find(r.dwOwningPid);
        std::wstring pname = (it != procMap.end()) ? it->second.first : L"System";
        std::wstring exePath = (it != procMap.end()) ? it->second.second : L"";
        std::wstring procCol = pname + L" (" + std::to_wstring(r.dwOwningPid) + L")";
        std::wstring risk = (rPort == 4444 || rPort == 1337 || rPort == 9001 || rPort == 31337) ? L"HIGH" : (isLoop ? L"LOW" : L"INFO");
        PostRow(hwnd, gen, TcpStateName(r.dwState), pair, procCol, risk, exePath, (risk == L"HIGH") ? 3 : 4);
        shown++;
    }
    if (gen == g_gen.load()) {
        PostStatus(hwnd, (externalOnly ? L"ВНЕШНИЕ TCP: " : L"ВСЕ TCP: ") + std::to_wstring(shown));
    }
}

static void LoadStartup(HWND hwnd, uint64_t gen) {
    SendMessageW(hwnd, WM_APP_CLEAR, 0, 0);
    struct Entry { HKEY root; const wchar_t* sub; const wchar_t* label; };
    const Entry keys[] = {
        { HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"HKCU\\Run" },
        { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"HKLM\\Run" }
    };
    int count = 0;
    for (const auto& k : keys) {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(k.root, k.sub, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            wchar_t name[256], val[MAX_PATH * 2];
            DWORD idx = 0, nLen, vLen, type;
            while (gen == g_gen.load()) {
                nLen = 256; vLen = sizeof(val);
                if (RegEnumValueW(hKey, idx++, name, &nLen, nullptr, &type, (LPBYTE)val, &vLen) != ERROR_SUCCESS) break;
                std::wstring exePath = val;
                if (!exePath.empty() && exePath.front() == L'"') {
                    auto q = exePath.find(L'"', 1);
                    if (q != std::wstring::npos) exePath = exePath.substr(1, q - 1);
                } else {
                    auto sp = exePath.find(L' ');
                    if (sp != std::wstring::npos) exePath = exePath.substr(0, sp);
                }
                PostRow(hwnd, gen, L"REG", name, val, k.label, exePath, 2);
                count++;
            }
            RegCloseKey(hKey);
        }
    }
    if (gen == g_gen.load()) {
        PostStatus(hwnd, L"АВТОЗАГРУЗКА: " + std::to_wstring(count));
    }
}

static void LoadQuarantine(HWND hwnd, uint64_t gen) {
    SendMessageW(hwnd, WM_APP_CLEAR, 0, 0);
    fs::path qDir = fs::path(GetExeDir()) / L"Quarantine";
    if (!fs::exists(qDir)) {
        PostStatus(hwnd, L"КАРАНТИН ПУСТ");
        return;
    }
    int count = 0;
    for (const auto& entry : fs::directory_iterator(qDir)) {
        if (entry.path().extension() != L".meta") continue;
        std::ifstream mf(entry.path(), std::ios::binary);
        std::string line, orig, sha;
        while (std::getline(mf, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("orig=", 0) == 0) orig = line.substr(5);
            else if (line.rfind("sha256=", 0) == 0) sha = line.substr(7);
        }
        std::wstring id = entry.path().stem().wstring();
        PostRow(hwnd, gen, L"QUAR", Utf8ToWide(orig), id, Utf8ToWide(sha), L"", 3);
        count++;
    }
    PostStatus(hwnd, L"В КАРАНТИНЕ: " + std::to_wstring(count));
}

static void CheckHostsPopup(HWND hwnd) {
    fs::path hosts = L"C:\\Windows\\System32\\drivers\\etc\\hosts";
    std::ifstream f(hosts, std::ios::binary);
    std::string line;
    int bad = 0;
    while (std::getline(f, line)) {
        auto p = line.find('#');
        if (p != std::string::npos) line = line.substr(0, p);
        std::istringstream iss(line);
        std::string ip, host;
        if (iss >> ip >> host) {
            if (ip != "127.0.0.1" && ip != "::1" && ip != "0.0.0.0") bad++;
        }
    }
    MessageBoxW(hwnd, (L"Проверка hosts завершена.\nПодозрительных редиректов: " + std::to_wstring(bad)).c_str(),
        L"SchadgeInspector", MB_OK | (bad ? MB_ICONWARNING : MB_ICONINFORMATION));
}

static void KillSelectedProcess(HWND hwnd, bool tree) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    wchar_t pidBuf[32]{}, nameBuf[256]{};
    ListView_GetItemText(g_hList, sel, 0, pidBuf, _countof(pidBuf));
    ListView_GetItemText(g_hList, sel, 1, nameBuf, _countof(nameBuf));
    DWORD pid = (DWORD)wcstoul(pidBuf, nullptr, 10);
    if (!pid) return;

    std::wstring msg = tree
        ? (L"Завершить дерево процессов " + std::wstring(nameBuf) + L" (PID " + pidBuf + L")?")
        : (L"Завершить процесс " + std::wstring(nameBuf) + L" (PID " + pidBuf + L")?");
    if (MessageBoxW(hwnd, msg.c_str(), L"SchadgeInspector", MB_YESNO | MB_ICONWARNING) != IDYES) return;

    if (tree) {
        std::wstring cmd = L"/c taskkill /F /T /PID " + std::to_wstring(pid);
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_NOCLOSEPROCESS;
        sei.lpFile = L"cmd.exe";
        sei.lpParameters = cmd.c_str();
        sei.nShow = SW_HIDE;
        if (ShellExecuteExW(&sei) && sei.hProcess) {
            WaitForSingleObject(sei.hProcess, 5000);
            DWORD code = 1;
            GetExitCodeProcess(sei.hProcess, &code);
            CloseHandle(sei.hProcess);
            if (code == 0) {
                std::thread(LoadProcesses, hwnd, ++g_gen).detach();
                return;
            }
        }
    }

    HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (hProc && TerminateProcess(hProc, 1)) {
        CloseHandle(hProc);
        std::thread(LoadProcesses, hwnd, ++g_gen).detach();
    } else {
        if (hProc) CloseHandle(hProc);
        MessageBoxW(hwnd, L"Не удалось завершить процесс (нужны права администратора).", L"SchadgeInspector", MB_ICONERROR);
    }
}

static void QuarantineSelected(HWND hwnd) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    wchar_t path[MAX_PATH * 2]{}, sha[128]{};
    ListView_GetItemText(g_hList, sel, 1, path, _countof(path));
    ListView_GetItemText(g_hList, sel, 3, sha, _countof(sha));
    if (!PathFileExistsW(path)) return;

    fs::path qDir = fs::path(GetExeDir()) / L"Quarantine";
    fs::create_directories(qDir);
    std::wstring id = std::to_wstring(GetTickCount64());
    fs::path qFile = qDir / (id + L".quar");
    fs::path metaFile = qDir / (id + L".meta");

    if (MoveFileExW(path, qFile.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING)) {
        std::ofstream mf(metaFile, std::ios::binary);
        mf << "orig=" << WideToUtf8(path) << "\nsha256=" << WideToUtf8(sha) << "\n";
        ListView_SetItemText(g_hList, sel, 0, const_cast<LPWSTR>(L"QUAR"));
        InvalidateRect(g_hList, nullptr, TRUE);
        SetWindowTextW(g_hStatus, L"ФАЙЛ ОТПРАВЛЕН В КАРАНТИН");
    }
}

static void AddSelectedToAllowlist() {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    wchar_t sha[128]{};
    ListView_GetItemText(g_hList, sel, 3, sha, _countof(sha));
    if (!sha[0] || wcscmp(sha, L"-") == 0) return;
    std::ofstream f(fs::path(GetExeDir()) / L"hashes_allow.txt", std::ios::binary | std::ios::app);
    f << WideToUtf8(ToLower(sha)) << "\n";
    SetWindowTextW(g_hStatus, L"SHA-256 ДОБАВЛЕН В hashes_allow.txt");
}

static void RestoreQuarantineRow(HWND hwnd, int sel) {
    if (sel < 0) return;
    wchar_t orig[MAX_PATH * 2]{}, id[64]{};
    ListView_GetItemText(g_hList, sel, 1, orig, _countof(orig));
    ListView_GetItemText(g_hList, sel, 2, id, _countof(id));
    fs::path qDir = fs::path(GetExeDir()) / L"Quarantine";
    fs::path qFile = qDir / (std::wstring(id) + L".quar");
    fs::path meta = qDir / (std::wstring(id) + L".meta");
    fs::path dst(orig);
    if (dst.has_parent_path()) fs::create_directories(dst.parent_path());
    if (MoveFileExW(qFile.c_str(), dst.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING)) {
        std::error_code ec;
        fs::remove(meta, ec);
        LoadQuarantine(hwnd, ++g_gen);
        SetWindowTextW(g_hStatus, L"ФАЙЛ ВОССТАНОВЛЕН");
    }
}

static void DeleteQuarantineRow(HWND hwnd, int sel) {
    if (sel < 0) return;
    wchar_t id[64]{};
    ListView_GetItemText(g_hList, sel, 2, id, _countof(id));
    fs::path qDir = fs::path(GetExeDir()) / L"Quarantine";
    std::error_code ec;
    fs::remove(qDir / (std::wstring(id) + L".quar"), ec);
    fs::remove(qDir / (std::wstring(id) + L".meta"), ec);
    LoadQuarantine(hwnd, ++g_gen);
    SetWindowTextW(g_hStatus, L"ЗАПИСЬ КАРАНТИНА УДАЛЕНА");
}

static void CopySelectedText(int col) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    wchar_t buf[MAX_PATH * 2]{};
    ListView_GetItemText(g_hList, sel, col, buf, _countof(buf));
    if (!OpenClipboard(g_hList)) return;
    EmptyClipboard();
    size_t bytes = (wcslen(buf) + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        memcpy(GlobalLock(hMem), buf, bytes);
        GlobalUnlock(hMem);
        SetClipboardData(CF_UNICODETEXT, hMem);
    }
    CloseClipboard();
}

static void OpenSelectedFolder() {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    int col = (g_activeTab == TAB_PROC) ? 3 : 1;
    wchar_t path[MAX_PATH * 2]{};
    ListView_GetItemText(g_hList, sel, col, path, _countof(path));
    if (!path[0] || wcscmp(path, L"-") == 0) return;
    std::wstring arg = L"/select,\"" + std::wstring(path) + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
}

static void OpenSelectedProperties(HWND hwnd) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    int col = (g_activeTab == TAB_PROC) ? 3 : 1;
    wchar_t path[MAX_PATH * 2]{};
    ListView_GetItemText(g_hList, sel, col, path, _countof(path));
    if (!path[0] || wcscmp(path, L"-") == 0) return;
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.hwnd = hwnd;
    sei.lpVerb = L"properties";
    sei.lpFile = path;
    sei.nShow = SW_SHOW;
    sei.fMask = SEE_MASK_INVOKEIDLIST;
    ShellExecuteExW(&sei);
}

static void ExportReport() {
    fs::path dir(GetExeDir());
    std::lock_guard<std::mutex> lk(g_mtx);

    std::ofstream txt(dir / L"report_schadge.txt", std::ios::binary);
    txt << "\xEF\xBB\xBF";
    txt << "SchadgeInspector Report (AxellTseymet)\n\n";
    for (const auto& r : g_rows) {
        txt << WideToUtf8(r.c0) << " | " << WideToUtf8(r.c1) << " | "
            << WideToUtf8(r.c2) << " | " << WideToUtf8(r.c3) << "\n";
    }

    std::ofstream js(dir / L"report_schadge.json", std::ios::binary);
    js << "{\n  \"tool\": \"SchadgeInspector\",\n  \"author\": \"AxellTseymet\",\n  \"rows\": [\n";
    for (size_t i = 0; i < g_rows.size(); ++i) {
        const auto& r = g_rows[i];
        js << "    {\"c0\":\"" << JsonEscape(r.c0) << "\",\"c1\":\"" << JsonEscape(r.c1)
           << "\",\"c2\":\"" << JsonEscape(r.c2) << "\",\"c3\":\"" << JsonEscape(r.c3) << "\"}";
        if (i + 1 < g_rows.size()) js << ",";
        js << "\n";
    }
    js << "  ]\n}\n";
    SetWindowTextW(g_hStatus, L"ЭКСПОРТ ГОТОВ: report_schadge.txt & .json");
}

static void ToggleFullscreen(HWND hwnd, bool forceExit = false) {
    if (!g_fullscreen && !forceExit) {
        g_prevStyle = GetWindowLongW(hwnd, GWL_STYLE);
        g_prevExStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
        GetWindowPlacement(hwnd, &g_prevPlacement);
        MONITORINFO mi{ sizeof(mi) };
        GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongW(hwnd, GWL_STYLE, g_prevStyle & ~(WS_CAPTION | WS_THICKFRAME));
        SetWindowLongW(hwnd, GWL_EXSTYLE, g_prevExStyle & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
            SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_fullscreen = true;
    } else if (g_fullscreen) {
        SetWindowLongW(hwnd, GWL_STYLE, g_prevStyle);
        SetWindowLongW(hwnd, GWL_EXSTYLE, g_prevExStyle);
        SetWindowPlacement(hwnd, &g_prevPlacement);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_fullscreen = false;
    }
}

static void DrawHazardStripe(HDC hdc, int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    RECT r{ x, y, x + w, y + h };
    FillRect(hdc, &r, g_brYellow);

    int saved = SaveDC(hdc);
    HRGN clip = CreateRectRgn(x, y, x + w, y + h);
    if (clip) {
        SelectClipRgn(hdc, clip);
        DeleteObject(clip);
    }

    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, g_brBlack);
    HPEN blackPen = CreatePen(PS_SOLID, 1, CLR_BLACK);
    HPEN oldPen = (HPEN)SelectObject(hdc, blackPen);

    for (int i = x - h; i < x + w + h; i += 24) {
        POINT pts[4] = {
            { i, y + h },
            { i + 12, y + h },
            { i + 12 + h, y },
            { i + h, y }
        };
        Polygon(hdc, pts, 4);
    }

    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBr);
    DeleteObject(blackPen);
    RestoreDC(hdc, saved);
}

static void LayoutControls(HWND hwnd, int w, int h) {
    const int margin = 16;
    const int availW = std::max(320, w - margin * 2);

    const int wFull = 144;
    const int wStop = 78;
    const int wScan = 134;
    const int wBrowse = 96;
    const int gapTop = 6;
    const int fixedTop = wFull + wStop + wScan + wBrowse + gapTop * 4;
    const int editW = std::max(140, availW - fixedTop);

    int tx = margin;
    MoveWindow(g_hEditPath, tx, 62, editW, 28, TRUE);
    tx += editW + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_BROWSE), tx, 62, wBrowse, 28, TRUE);
    tx += wBrowse + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_SCAN), tx, 62, wScan, 28, TRUE);
    tx += wScan + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_STOP), tx, 62, wStop, 28, TRUE);
    tx += wStop + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_FULLSCREEN), tx, 62, wFull, 28, TRUE);

    MoveWindow(g_hTab, margin, 98, availW, 28, TRUE);
    TabCtrl_SetItemSize(g_hTab, std::max(80, availW / 5 - 2), 24);

    const struct { int id; int bw; } rowBtns[] = {
        { IDC_BTN_KILL, 116 }, { IDC_BTN_QUAR, 116 }, { IDC_BTN_RESTORE, 122 },
        { IDC_BTN_ALLOW, 108 }, { IDC_BTN_REFRESH, 102 }, { IDC_BTN_FOLDER, 92 },
        { IDC_BTN_PROPS, 98 }, { IDC_BTN_HOSTS, 102 }, { IDC_BTN_EXPORT, 108 }
    };

    int yRow = 134;
    int x = margin;
    const int gap = 6;
    for (const auto& b : rowBtns) {
        if (x > margin && x + b.bw > w - margin) {
            yRow += 34;
            x = margin;
        }
        MoveWindow(GetDlgItem(hwnd, b.id), x, yRow, b.bw, 28, TRUE);
        x += b.bw + gap;
    }

    int listTop = yRow + 36;
    int bottomBarY = h - 46;
    int listH = std::max(120, bottomBarY - listTop - 8);
    MoveWindow(g_hList, margin, listTop, availW, listH, TRUE);

    int authorW = std::min(240, std::max(140, availW / 4));
    int statusW = std::max(140, availW - authorW - 12);
    MoveWindow(g_hStatus, margin, bottomBarY, statusW, 22, TRUE);
    MoveWindow(g_hAuthor, margin + statusW + 12, bottomBarY, authorW, 22, TRUE);

    if (g_hList && ListView_GetColumnWidth(g_hList, 0) > 0) {
        int colW = std::max(560, availW - 24);
        ListView_SetColumnWidth(g_hList, 0, std::max(90, colW * 10 / 100));
        ListView_SetColumnWidth(g_hList, 1, std::max(180, colW * 27 / 100));
        ListView_SetColumnWidth(g_hList, 2, std::max(160, colW * 23 / 100));
        ListView_SetColumnWidth(g_hList, 3, std::max(200, colW * 40 / 100));
    }
}

static void SwitchTab(HWND hwnd, int tab) {
    g_activeTab = tab;
    TabCtrl_SetCurSel(g_hTab, tab);
    InvalidateRect(g_hTab, nullptr, TRUE);
    SetListColumns(tab);
    uint64_t gen = ++g_gen;
    if (tab == TAB_PROC) std::thread(LoadProcesses, hwnd, gen).detach();
    else if (tab == TAB_NET) std::thread(LoadNetwork, hwnd, gen, false).detach();
    else if (tab == TAB_STARTUP) std::thread(LoadStartup, hwnd, gen).detach();
    else if (tab == TAB_QUAR) LoadQuarantine(hwnd, gen);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        mmi->ptMinTrackSize.x = 980;
        mmi->ptMinTrackSize.y = 520;
        return 0;
    }

    case WM_CREATE: {
        InitTheme(reinterpret_cast<LPCREATESTRUCTW>(lp)->hInstance);

        g_hEditPath = CreateWindowExW(0, L"EDIT", L"C:\\Users",
            WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 100, 28, hwnd, (HMENU)IDC_EDIT_PATH, nullptr, nullptr);

        const struct { int id; const wchar_t* text; } btns[] = {
            { IDC_BTN_BROWSE, L"ПАПКА..." },
            { IDC_BTN_SCAN, L"СКАНИРОВАТЬ" },
            { IDC_BTN_STOP, L"СТОП" },
            { IDC_BTN_FULLSCREEN, L"ПОЛНЫЙ ЭКРАН" },
            { IDC_BTN_KILL, L"ЗАВЕРШИТЬ" },
            { IDC_BTN_QUAR, L"В КАРАНТИН" },
            { IDC_BTN_RESTORE, L"ВОССТАНОВИТЬ" },
            { IDC_BTN_ALLOW, L"ALLOWLIST" },
            { IDC_BTN_REFRESH, L"ОБНОВИТЬ" },
            { IDC_BTN_FOLDER, L"ПАПКА" },
            { IDC_BTN_PROPS, L"СВОЙСТВА" },
            { IDC_BTN_HOSTS, L"HOSTS ЧЕК" },
            { IDC_BTN_EXPORT, L"ЭКСПОРТ" }
        };
        for (const auto& b : btns) {
            CreateWindowW(L"BUTTON", b.text, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                0, 0, 100, 28, hwnd, (HMENU)(INT_PTR)b.id, nullptr, nullptr);
        }

        g_hTab = CreateWindowW(WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | TCS_FIXEDWIDTH | TCS_OWNERDRAWFIXED,
            0, 0, 600, 28, hwnd, (HMENU)IDC_TAB_MAIN, nullptr, nullptr);
        const wchar_t* tabs[] = { L"ПРОЦЕССЫ", L"СЕТЬ", L"АВТОЗАГРУЗКА", L"СКАНЕР", L"КАРАНТИН" };
        for (int i = 0; i < 5; ++i) {
            TCITEMW ti{};
            ti.mask = TCIF_TEXT;
            ti.pszText = const_cast<LPWSTR>(tabs[i]);
            TabCtrl_InsertItem(g_hTab, i, &ti);
        }

        g_hList = CreateWindowExW(0, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHAREIMAGELISTS,
            0, 0, 800, 400, hwnd, (HMENU)IDC_LIST_MAIN, nullptr, nullptr);
        ListView_SetExtendedListViewStyle(g_hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        ListView_SetImageList(g_hList, g_hImgSmall, LVSIL_SMALL);
        ListView_SetBkColor(g_hList, CLR_PANEL);
        ListView_SetTextBkColor(g_hList, CLR_PANEL);
        ListView_SetTextColor(g_hList, CLR_TEXT);
        SetListColumns(TAB_PROC);

        g_hStatus = CreateWindowW(L"STATIC", (L"SchadgeInspector // " + g_fontTag).c_str(),
            WS_CHILD | WS_VISIBLE, 0, 0, 800, 22, hwnd, (HMENU)IDC_STATUS, nullptr, nullptr);

        g_hAuthor = CreateWindowExW(0, L"STATIC", L"Разработчик: AxellTseymet",
            WS_CHILD | WS_VISIBLE | SS_RIGHT, 0, 0, 240, 22, hwnd, (HMENU)IDC_AUTHOR, nullptr, nullptr);

        ApplyWarfaceToAll(hwnd);

        RECT rc{};
        GetClientRect(hwnd, &rc);
        LayoutControls(hwnd, rc.right, rc.bottom);
        std::thread(LoadProcesses, hwnd, g_gen.load()).detach();
        return 0;
    }

    case WM_FONTCHANGE:
        ApplyWarfaceToAll(hwnd);
        InvalidateRect(hwnd, nullptr, TRUE);
        return 0;

    case WM_KEYDOWN:
        if (wp == VK_F11) ToggleFullscreen(hwnd);
        else if (wp == VK_ESCAPE && g_fullscreen) ToggleFullscreen(hwnd, true);
        return 0;

    case WM_SIZE:
        LayoutControls(hwnd, LOWORD(lp), HIWORD(lp));
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_CTLCOLOREDIT:
        SetBkColor((HDC)wp, CLR_PANEL);
        SetTextColor((HDC)wp, CLR_YELLOW);
        return (LRESULT)g_brPanel;

    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)wp, CLR_BLACK);
        SetTextColor((HDC)wp, CLR_YELLOW);
        return (LRESULT)g_brBlack;

    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if (dis->CtlType == ODT_TAB) {
            int idx = (int)dis->itemID;
            bool selected = (idx == TabCtrl_GetCurSel(g_hTab));
            COLORREF bg = selected ? CLR_YELLOW_HI : CLR_YELLOW;
            COLORREF fg = CLR_BLACK;

            HBRUSH br = CreateSolidBrush(bg);
            FillRect(dis->hDC, &dis->rcItem, br);
            DeleteObject(br);

            HPEN pen = CreatePen(PS_SOLID, selected ? 2 : 1, CLR_BLACK);
            HPEN oldPen = (HPEN)SelectObject(dis->hDC, pen);
            HBRUSH oldBr = (HBRUSH)SelectObject(dis->hDC, GetStockObject(NULL_BRUSH));
            Rectangle(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom);
            SelectObject(dis->hDC, oldBr);
            SelectObject(dis->hDC, oldPen);
            DeleteObject(pen);

            wchar_t text[128]{};
            TCITEMW ti{};
            ti.mask = TCIF_TEXT;
            ti.pszText = text;
            ti.cchTextMax = _countof(text);
            TabCtrl_GetItem(g_hTab, idx, &ti);

            SetBkMode(dis->hDC, TRANSPARENT);
            SetTextColor(dis->hDC, fg);
            HFONT oldF = (HFONT)SelectObject(dis->hDC, g_hFontUI);
            DrawTextW(dis->hDC, text, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dis->hDC, oldF);
            return TRUE;
        }

        if (dis->CtlType != ODT_BUTTON) break;

        bool danger = (dis->CtlID == IDC_BTN_STOP || dis->CtlID == IDC_BTN_KILL || dis->CtlID == IDC_BTN_QUAR);
        COLORREF bg = (dis->itemState & ODS_SELECTED) ? CLR_PANEL_HI : CLR_BLACK;
        COLORREF fg = danger ? CLR_RED : CLR_YELLOW;
        COLORREF border = danger ? CLR_RED : CLR_YELLOW;

        HBRUSH br = CreateSolidBrush(bg);
        FillRect(dis->hDC, &dis->rcItem, br);
        DeleteObject(br);

        HPEN pen = CreatePen(PS_SOLID, 2, border);
        HPEN oldPen = (HPEN)SelectObject(dis->hDC, pen);
        HBRUSH oldBr = (HBRUSH)SelectObject(dis->hDC, g_brBlack);
        Rectangle(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom);
        SelectObject(dis->hDC, oldBr);
        SelectObject(dis->hDC, oldPen);
        DeleteObject(pen);

        wchar_t text[128]{};
        GetWindowTextW(dis->hwndItem, text, _countof(text));
        SetBkMode(dis->hDC, TRANSPARENT);
        SetTextColor(dis->hDC, fg);
        HFONT oldF = (HFONT)SelectObject(dis->hDC, g_hFontUI);
        DrawTextW(dis->hDC, text, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dis->hDC, oldF);
        return TRUE;
    }

    case WM_NOTIFY: {
        auto* nm = reinterpret_cast<NMHDR*>(lp);
        if (nm->idFrom == IDC_TAB_MAIN && nm->code == TCN_SELCHANGE) {
            SwitchTab(hwnd, TabCtrl_GetCurSel(g_hTab));
            return 0;
        }
        if (nm->hwndFrom == g_hList && nm->code == NM_CUSTOMDRAW) {
            auto* cd = reinterpret_cast<NMLVCUSTOMDRAW*>(lp);
            if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                wchar_t c0[64]{}, c2[64]{}, c3[64]{};
                ListView_GetItemText(g_hList, (int)cd->nmcd.dwItemSpec, 0, c0, _countof(c0));
                ListView_GetItemText(g_hList, (int)cd->nmcd.dwItemSpec, 2, c2, _countof(c2));
                ListView_GetItemText(g_hList, (int)cd->nmcd.dwItemSpec, 3, c3, _countof(c3));
                cd->clrTextBk = CLR_PANEL;
                if (wcsncmp(c0, L"HIGH", 4) == 0 || wcsncmp(c2, L"HIGH", 4) == 0 || wcsncmp(c3, L"HIGH", 4) == 0) {
                    cd->clrText = CLR_RED;
                } else if (wcsncmp(c0, L"QUAR", 4) == 0 || wcsncmp(c0, L"MED", 3) == 0 || wcsncmp(c2, L"MED", 3) == 0) {
                    cd->clrText = CLR_YELLOW;
                } else {
                    cd->clrText = CLR_MUTED;
                }
                return CDRF_NEWFONT;
            }
        }
        if (nm->hwndFrom == g_hList && nm->code == NM_DBLCLK) {
            OpenSelectedProperties(hwnd);
            return 0;
        }
        if (nm->hwndFrom == g_hList && nm->code == NM_RCLICK) {
            POINT pt;
            GetCursorPos(&pt);
            HMENU hMenu = CreatePopupMenu();
            if (g_activeTab == TAB_PROC) {
                AppendMenuW(hMenu, MF_STRING, IDM_KILL_PROC, L"Завершить процесс");
                AppendMenuW(hMenu, MF_STRING, IDM_KILL_TREE, L"Завершить дерево процессов");
                AppendMenuW(hMenu, MF_STRING, IDM_OPEN_FOLDER, L"Открыть папку EXE");
                AppendMenuW(hMenu, MF_STRING, IDM_PROPS, L"Свойства файла");
                AppendMenuW(hMenu, MF_STRING, IDM_COPY_COL1, L"Копировать имя");
                AppendMenuW(hMenu, MF_STRING, IDM_COPY_COL3, L"Копировать путь");
            } else if (g_activeTab == TAB_SCAN) {
                AppendMenuW(hMenu, MF_STRING, IDM_QUAR, L"В карантин");
                AppendMenuW(hMenu, MF_STRING, IDM_ADD_ALLOW, L"Добавить SHA-256 в allowlist");
                AppendMenuW(hMenu, MF_STRING, IDM_OPEN_FOLDER, L"Открыть папку");
                AppendMenuW(hMenu, MF_STRING, IDM_PROPS, L"Свойства файла");
                AppendMenuW(hMenu, MF_STRING, IDM_COPY_COL3, L"Копировать SHA-256");
            } else if (g_activeTab == TAB_QUAR) {
                AppendMenuW(hMenu, MF_STRING, IDM_RESTORE, L"Восстановить");
                AppendMenuW(hMenu, MF_STRING, IDM_DELETE_QUAR, L"Удалить из карантина");
            } else {
                AppendMenuW(hMenu, MF_STRING, IDM_OPEN_FOLDER, L"Открыть папку");
                AppendMenuW(hMenu, MF_STRING, IDM_COPY_COL1, L"Копировать значение");
            }
            TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
            DestroyMenu(hMenu);
            return 0;
        }
        break;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_brBlack);

        DrawHazardStripe(hdc, 0, 0, rc.right, 10);
        DrawHazardStripe(hdc, 0, std::max<LONG>(14L, rc.bottom - 10), rc.right, 10);

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, CLR_YELLOW);
        HFONT oldF = (HFONT)SelectObject(hdc, g_hFontTitle);
        const wchar_t* title = L"SchadgeInspector //";
        int titleLen = (int)wcslen(title);
        SIZE textSz{};
        GetTextExtentPoint32W(hdc, title, titleLen, &textSz);
        TextOutW(hdc, 16, 20, title, titleLen);
        SelectObject(hdc, oldF);

        if (g_hHeaderIcon) {
            int iconX = 16 + textSz.cx + 8;
            int iconY = 20 + (textSz.cy - 28) / 2;
            DrawIconEx(hdc, iconX, iconY, g_hHeaderIcon, 28, 28, 0, g_brBlack, DI_NORMAL);
        }

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_BTN_BROWSE) {
            BROWSEINFOW bi{};
            bi.hwndOwner = hwnd;
            bi.lpszTitle = L"Выберите папку или диск";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            if (PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi)) {
                wchar_t p[MAX_PATH]{};
                if (SHGetPathFromIDListW(pidl, p)) SetWindowTextW(g_hEditPath, p);
                CoTaskMemFree(pidl);
            }
        } else if (id == IDC_BTN_SCAN) {
            if (g_running) break;
            g_activeTab = TAB_SCAN;
            TabCtrl_SetCurSel(g_hTab, TAB_SCAN);
            InvalidateRect(g_hTab, nullptr, TRUE);
            SetListColumns(TAB_SCAN);
            ListView_DeleteAllItems(g_hList);
            { std::lock_guard<std::mutex> lk(g_mtx); g_rows.clear(); }
            uint64_t gen = ++g_gen;
            wchar_t p[MAX_PATH]{};
            GetWindowTextW(g_hEditPath, p, _countof(p));
            std::thread(ScanWorker, hwnd, gen, std::wstring(p)).detach();
        } else if (id == IDC_BTN_STOP) {
            g_stop = true;
        } else if (id == IDC_BTN_FULLSCREEN) {
            ToggleFullscreen(hwnd);
        } else if (id == IDC_BTN_KILL) {
            KillSelectedProcess(hwnd, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
        } else if (id == IDC_BTN_QUAR) {
            QuarantineSelected(hwnd);
        } else if (id == IDC_BTN_RESTORE) {
            RestoreQuarantineRow(hwnd, ListView_GetNextItem(g_hList, -1, LVNI_SELECTED));
        } else if (id == IDC_BTN_ALLOW) {
            AddSelectedToAllowlist();
        } else if (id == IDC_BTN_REFRESH) {
            SwitchTab(hwnd, g_activeTab);
        } else if (id == IDC_BTN_FOLDER) {
            OpenSelectedFolder();
        } else if (id == IDC_BTN_PROPS) {
            OpenSelectedProperties(hwnd);
        } else if (id == IDC_BTN_HOSTS) {
            CheckHostsPopup(hwnd);
        } else if (id == IDC_BTN_EXPORT) {
            ExportReport();
        } else if (id == IDM_KILL_PROC) {
            KillSelectedProcess(hwnd, false);
        } else if (id == IDM_KILL_TREE) {
            KillSelectedProcess(hwnd, true);
        } else if (id == IDM_QUAR) {
            QuarantineSelected(hwnd);
        } else if (id == IDM_ADD_ALLOW) {
            AddSelectedToAllowlist();
        } else if (id == IDM_OPEN_FOLDER) {
            OpenSelectedFolder();
        } else if (id == IDM_PROPS) {
            OpenSelectedProperties(hwnd);
        } else if (id == IDM_COPY_COL1) {
            CopySelectedText(1);
        } else if (id == IDM_COPY_COL3) {
            CopySelectedText(3);
        } else if (id == IDM_RESTORE) {
            RestoreQuarantineRow(hwnd, ListView_GetNextItem(g_hList, -1, LVNI_SELECTED));
        } else if (id == IDM_DELETE_QUAR) {
            DeleteQuarantineRow(hwnd, ListView_GetNextItem(g_hList, -1, LVNI_SELECTED));
        }
        return 0;
    }

    case WM_APP_CLEAR:
        ListView_DeleteAllItems(g_hList);
        { std::lock_guard<std::mutex> lk(g_mtx); g_rows.clear(); }
        return 0;

    case WM_APP_ROW: {
        auto* r = reinterpret_cast<RowData*>(lp);
        if (r) {
            if (r->gen == g_gen.load()) {
                { std::lock_guard<std::mutex> lk(g_mtx); g_rows.push_back(*r); }
                int idx = ListView_GetItemCount(g_hList);
                LVITEMW item{};
                item.mask = LVIF_TEXT | LVIF_IMAGE;
                item.iItem = idx;
                item.pszText = const_cast<LPWSTR>(r->c0.c_str());
                item.iImage = GetFileIconIndex(r->iconPath, r->fallbackIcon);
                ListView_InsertItem(g_hList, &item);
                ListView_SetItemText(g_hList, idx, 1, const_cast<LPWSTR>(r->c1.c_str()));
                ListView_SetItemText(g_hList, idx, 2, const_cast<LPWSTR>(r->c2.c_str()));
                ListView_SetItemText(g_hList, idx, 3, const_cast<LPWSTR>(r->c3.c_str()));
            }
            delete r;
        }
        return 0;
    }

    case WM_APP_STATUS: {
        auto* s = reinterpret_cast<std::wstring*>(lp);
        if (s) { SetWindowTextW(g_hStatus, s->c_str()); delete s; }
        return 0;
    }

    case WM_APP_DONE:
        InvalidateRect(g_hList, nullptr, TRUE);
        return 0;

    case WM_DESTROY:
        g_stop = true;
        g_gen++;
        CleanupTheme();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(101));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(CLR_BLACK);
    wc.lpszClassName = L"SchadgeInspectorWindow";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"SchadgeInspector",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720,
        nullptr, nullptr, hInst, nullptr);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
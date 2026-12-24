#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <winternl.h>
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
    IDC_BTN_PAUSE,
    IDC_BTN_STOP,
    IDC_BTN_ADMIN,
    IDC_BTN_FULLSCREEN,
    IDC_TAB_MAIN,
    IDC_LBL_SEARCH,
    IDC_EDIT_FILTER,
    IDC_CHK_EXT,
    IDC_BTN_DETAILS,
    IDC_BTN_KILL,
    IDC_BTN_QUAR,
    IDC_BTN_RESTORE,
    IDC_BTN_ALLOW,
    IDC_BTN_REFRESH,
    IDC_BTN_LIVE,
    IDC_BTN_FOLDER,
    IDC_BTN_PROPS,
    IDC_BTN_HOSTS,
    IDC_BTN_EXPORT,
    IDC_LIST_MAIN,
    IDC_STATUS,
    IDC_BTN_MENU,
    IDC_AUTHOR,

    IDC_MENU_BOX_THEME = 501,
    IDC_MENU_BTN_YELLOW,
    IDC_MENU_BTN_GREEN,
    IDC_MENU_BTN_ORANGE,
    IDC_MENU_CHK_AUTO,
    IDC_MENU_BOX_DOCS,
    IDC_MENU_BTN_LICENSE,
    IDC_MENU_BTN_README,
    IDC_MENU_BTN_WIZARD,
    IDC_MENU_BOX_ABOUT,
    IDC_MENU_TEXT_ABOUT,
    IDC_MENU_TEXT_CONTACT,
    IDC_MENU_BTN_COPY_MAIL,

    IDC_SETUP_BOX = 600,
    IDC_SETUP_LBL_NAME,
    IDC_SETUP_EDIT_NAME,
    IDC_SETUP_LBL_LANG,
    IDC_SETUP_BTN_RU,
    IDC_SETUP_BTN_UK,
    IDC_SETUP_BTN_EN,
    IDC_SETUP_LBL_THEME,
    IDC_SETUP_BTN_YELLOW,
    IDC_SETUP_BTN_GREEN,
    IDC_SETUP_BTN_ORANGE,
    IDC_SETUP_BTN_APPLY
};

enum DetailControls {
    IDC_DET_EDIT = 301,
    IDC_DET_COPY,
    IDC_DET_FOLDER,
    IDC_DET_CLOSE
};

enum AppMsg {
    WM_APP_BATCH = WM_APP + 1,
    WM_APP_STATUS,
    WM_APP_DONE
};

enum TabId {
    TAB_PROC = 0,
    TAB_NET = 1,
    TAB_STARTUP = 2,
    TAB_SCAN = 3,
    TAB_QUAR = 4
};

enum ThemeMode {
    THEME_YELLOW = 0,
    THEME_GREEN = 1,
    THEME_ORANGE = 2
};

enum LangMode {
    LANG_RU = 0,
    LANG_UK = 1,
    LANG_EN = 2
};

enum MenuCmd {
    IDM_DETAILS = 2000,
    IDM_KILL_PROC = 2001,
    IDM_KILL_TREE,
    IDM_QUAR,
    IDM_RESTORE,
    IDM_DELETE_QUAR,
    IDM_OPEN_FOLDER,
    IDM_PROPS,
    IDM_COPY_COL1,
    IDM_COPY_COL3,
    IDM_ADD_ALLOW,
    IDM_DEL_STARTUP,
    IDM_STOP_SERVICE
};

enum PageMode {
    PAGE_SETUP = 0,
    PAGE_MENU = 1,
    PAGE_TABLE = 2
};

struct RowData {
    std::wstring c0;
    std::wstring c1;
    std::wstring c2;
    std::wstring c3;
    std::wstring iconPath;
    int fallbackIcon = 0;
    std::wstring meta;
};

struct BatchPayload {
    uint64_t gen = 0;
    int tab = TAB_PROC;
    bool clearFirst = false;
    bool done = false;
    std::vector<RowData> rows;
};

struct FileVersionInfoData {
    std::wstring company;
    std::wstring product;
    bool signedOk = false;
    bool isMicrosoft = false;
};

static const COLORREF CLR_BLACK     = RGB(0, 0, 0);
static const COLORREF CLR_PANEL     = RGB(14, 14, 14);
static const COLORREF CLR_PANEL_HI  = RGB(30, 30, 30);
static const COLORREF CLR_RED       = RGB(224, 38, 38);

static COLORREF g_clrAccent    = RGB(255, 204, 0);
static COLORREF g_clrAccentHi  = RGB(255, 224, 72);
static COLORREF g_clrText      = RGB(255, 214, 51);
static COLORREF g_clrMuted     = RGB(168, 152, 92);
static int g_themeMode         = THEME_YELLOW;
static int g_langMode          = LANG_EN;
static int g_setupLang         = LANG_EN;
static int g_setupTheme        = THEME_YELLOW;
static std::wstring g_minerName = L"Miner";
static bool g_firstRunDone     = false;
static bool g_autoThreatTheme  = true;
static bool g_threatActive     = false;
static bool g_realtimeMode     = false;
static int g_pageMode          = PAGE_SETUP;
static bool g_loadingTape      = false;
static int g_tapeOffset        = 0;
static std::wstring g_tapeLabel;

static HINSTANCE g_hInst = nullptr;
static HBRUSH g_brBlack = nullptr;
static HBRUSH g_brPanel = nullptr;
static HBRUSH g_brAccent = nullptr;
static HFONT g_hFontTitle = nullptr;
static HFONT g_hFontUI = nullptr;
static HFONT g_hFontMono = nullptr;
static HICON g_hHeaderIcon = nullptr;
static HANDLE g_hMemFontRes = nullptr;
static bool g_fontDiskLoaded = false;
static std::wstring g_fontFace = L"Warface";
static std::wstring g_fontTag = L"NONE";
static HIMAGELIST g_hImgSmall = nullptr;

static HWND g_hEditPath = nullptr;
static HWND g_hTab = nullptr;
static HWND g_hLblSearch = nullptr;
static HWND g_hFilter = nullptr;
static HWND g_hChkExt = nullptr;
static HWND g_hList = nullptr;
static HWND g_hStatus = nullptr;
static HWND g_hBtnMenu = nullptr;
static HWND g_hAuthor = nullptr;
static HWND g_hDetails = nullptr;

static HWND g_hSetupBox = nullptr;
static HWND g_hSetupLblName = nullptr;
static HWND g_hSetupEditName = nullptr;
static HWND g_hSetupLblLang = nullptr;
static HWND g_hSetupBtnRu = nullptr;
static HWND g_hSetupBtnUk = nullptr;
static HWND g_hSetupBtnEn = nullptr;
static HWND g_hSetupLblTheme = nullptr;
static HWND g_hSetupBtnYellow = nullptr;
static HWND g_hSetupBtnGreen = nullptr;
static HWND g_hSetupBtnOrange = nullptr;
static HWND g_hSetupBtnApply = nullptr;

static HWND g_hMenuThemeBox = nullptr;
static HWND g_hMenuBtnYellow = nullptr;
static HWND g_hMenuBtnGreen = nullptr;
static HWND g_hMenuBtnOrange = nullptr;
static HWND g_hMenuChkAuto = nullptr;
static HWND g_hMenuDocsBox = nullptr;
static HWND g_hMenuBtnLicense = nullptr;
static HWND g_hMenuBtnReadme = nullptr;
static HWND g_hMenuBtnWizard = nullptr;
static HWND g_hMenuAboutBox = nullptr;
static HWND g_hMenuAboutText = nullptr;
static HWND g_hMenuContactText = nullptr;
static HWND g_hMenuBtnCopyMail = nullptr;

static int g_activeTab = TAB_PROC;
static int g_sortCol = -1;
static bool g_sortAsc = true;
static std::wstring g_filterText;
static bool g_extOnly = false;

static bool g_fullscreen = false;
static WINDOWPLACEMENT g_prevPlacement{ sizeof(WINDOWPLACEMENT) };
static LONG g_prevStyle = 0;
static LONG g_prevExStyle = 0;

static std::atomic<bool> g_stop{ false };
static std::atomic<bool> g_paused{ false };
static std::atomic<bool> g_running{ false };
static std::atomic<bool> g_closing{ false };
static std::atomic<uint64_t> g_gen{ 1 };
static std::atomic<size_t> g_highCount{ 0 };
static std::atomic<size_t> g_medCount{ 0 };
static std::atomic<size_t> g_skippedCount{ 0 };

static std::mutex g_mtx;
static std::mutex g_threadsMtx;
static std::vector<std::thread> g_workers;
static std::vector<RowData> g_rows;
static std::map<std::wstring, int> g_iconCache;
static std::map<std::wstring, FileVersionInfoData> g_verCache;
static std::set<std::wstring> g_allowHashes;
static std::set<std::wstring> g_blockHashes;

static void SpawnWorker(std::thread&& th) {
    std::lock_guard<std::mutex> lk(g_threadsMtx);
    g_workers.push_back(std::move(th));
}

static void JoinAllWorkers() {
    std::vector<std::thread> local;
    {
        std::lock_guard<std::mutex> lk(g_threadsMtx);
        local.swap(g_workers);
    }
    for (auto& t : local) {
        if (t.joinable()) t.join();
    }
}

static std::wstring GetExeDir() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    PathRemoveFileSpecW(buf);
    return buf;
}

static std::wstring GetIniPath() {
    return (fs::path(GetExeDir()) / L"SchadgeInspector.ini").wstring();
}

static std::wstring ToLower(std::wstring s) {
    for (auto& c : s) c = towlower(c);
    return s;
}

static std::wstring Trim(std::wstring s) {
    while (!s.empty() && iswspace(s.front())) s.erase(s.begin());
    while (!s.empty() && iswspace(s.back())) s.pop_back();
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

static const wchar_t* T(const wchar_t* ru, const wchar_t* uk, const wchar_t* en) {
    if (g_langMode == LANG_UK) return uk;
    if (g_langMode == LANG_RU) return ru;
    return en;
}

static std::wstring ContactLine() {
    if (g_langMode == LANG_UK) return L"Є питання? Напиши тоді мені axelltseymet@gmail.com";
    if (g_langMode == LANG_RU) return L"Есть вопросы? напиши тогда мне axelltseymet@gmail.com";
    return L"Have questions? Write to me at axelltseymet@gmail.com";
}

static bool IsElevatedProcess() {
    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) return false;
    TOKEN_ELEVATION elev{};
    DWORD sz = sizeof(elev);
    BOOL ok = GetTokenInformation(hToken, TokenElevation, &elev, sizeof(elev), &sz);
    CloseHandle(hToken);
    return ok && elev.TokenIsElevated != 0;
}

static std::wstring AuthTag() {
    return IsElevatedProcess() ? L"ADMIN" : L"USER";
}

static void SaveSettings(HWND hwnd) {
    std::wstring ini = GetIniPath();
    WritePrivateProfileStringW(L"General", L"Theme", std::to_wstring(g_themeMode).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"General", L"Lang", std::to_wstring(g_langMode).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"General", L"MinerName", g_minerName.c_str(), ini.c_str());
    WritePrivateProfileStringW(L"General", L"FirstRunDone", g_firstRunDone ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"General", L"AutoThreat", g_autoThreatTheme ? L"1" : L"0", ini.c_str());
    if (g_hEditPath) {
        wchar_t path[MAX_PATH]{};
        GetWindowTextW(g_hEditPath, path, _countof(path));
        WritePrivateProfileStringW(L"General", L"ScanPath", path, ini.c_str());
    }
    if (hwnd && !g_fullscreen) {
        WINDOWPLACEMENT wp{ sizeof(wp) };
        if (GetWindowPlacement(hwnd, &wp)) {
            WritePrivateProfileStringW(L"Window", L"Left", std::to_wstring(wp.rcNormalPosition.left).c_str(), ini.c_str());
            WritePrivateProfileStringW(L"Window", L"Top", std::to_wstring(wp.rcNormalPosition.top).c_str(), ini.c_str());
            WritePrivateProfileStringW(L"Window", L"Right", std::to_wstring(wp.rcNormalPosition.right).c_str(), ini.c_str());
            WritePrivateProfileStringW(L"Window", L"Bottom", std::to_wstring(wp.rcNormalPosition.bottom).c_str(), ini.c_str());
        }
    }
}

static COLORREF ActiveAccentColor() {
    if (g_autoThreatTheme && g_threatActive) return CLR_RED;
    return g_clrAccent;
}

static COLORREF ActiveAccentHiColor() {
    if (g_autoThreatTheme && g_threatActive) return RGB(255, 86, 86);
    return g_clrAccentHi;
}

static void RefreshAboutText() {
    if (g_hMenuAboutText) {
        const wchar_t* themeName = (g_themeMode == THEME_GREEN) ? T(L"Зелёный (Радиация)", L"Зелений (Радіація)", L"Green (Radiation)")
            : (g_themeMode == THEME_ORANGE) ? T(L"Оранжевый (Тревога)", L"Помаранчевий (Тривога)", L"Orange (Alert)")
            : T(L"Жёлтый (Бункер)", L"Жовтий (Бункер)", L"Yellow (Bunker)");
        const wchar_t* langName = (g_langMode == LANG_UK) ? L"УКР" : (g_langMode == LANG_RU) ? L"RU" : L"EN";
        std::wstringstream ss;
        ss << L"SchadgeInspector\r\n"
           << T(L"Имя: ", L"Ім'я: ", L"Name: ") << g_minerName << L"\r\n"
           << T(L"Дата: 24 декабря 2026", L"Дата: 24 грудня 2026", L"Date: Dec 24, 2026") << L"\r\n"
           << T(L"Язык: ", L"Мова: ", L"Lang: ") << langName << L"\r\n"
           << T(L"Права: ", L"Права: ", L"Rights: ") << AuthTag() << L"\r\n"
           << T(L"Тема: ", L"Тема: ", L"Theme: ") << themeName << L"\r\n"
           << T(L"Авто-угроза: ", L"Авто-загроза: ", L"Auto-threat: ") << (g_autoThreatTheme ? T(L"ВКЛ", L"УВІМК", L"ON") : T(L"ВЫКЛ", L"ВИМК", L"OFF"));
        SetWindowTextW(g_hMenuAboutText, ss.str().c_str());
    }
    if (g_hMenuContactText) SetWindowTextW(g_hMenuContactText, ContactLine().c_str());
    if (g_hAuthor) SetWindowTextW(g_hAuthor, (g_minerName + L" • 24.12.2026").c_str());
}

static const wchar_t* const* GetTabHeaders(int tab) {
    static const wchar_t* hProcRu[4]    = { L"PID", L"Процесс", L"Статус", L"Путь" };
    static const wchar_t* hProcUk[4]    = { L"PID", L"Процес", L"Статус", L"Шлях" };
    static const wchar_t* hProcEn[4]    = { L"PID", L"Process", L"Status", L"Path" };

    static const wchar_t* hNetRu[4]     = { L"Протокол / Состояние", L"Локальный -> Удалённый", L"Процесс (PID)", L"Риск" };
    static const wchar_t* hNetUk[4]     = { L"Протокол / Стан", L"Локальний -> Віддалений", L"Процес (PID)", L"Ризик" };
    static const wchar_t* hNetEn[4]     = { L"Proto / State", L"Local -> Remote", L"Process (PID)", L"Risk" };

    static const wchar_t* hStartRu[4]  = { L"Тип", L"Имя", L"Команда / Путь", L"Источник" };
    static const wchar_t* hStartUk[4]  = { L"Тип", L"Ім'я", L"Команда / Шлях", L"Джерело" };
    static const wchar_t* hStartEn[4]  = { L"Type", L"Name", L"Command / Path", L"Source" };

    static const wchar_t* hScanRu[4]   = { L"Риск", L"Файл", L"Причина", L"SHA-256" };
    static const wchar_t* hScanUk[4]   = { L"Ризик", L"Файл", L"Причина", L"SHA-256" };
    static const wchar_t* hScanEn[4]   = { L"Risk", L"File", L"Reason", L"SHA-256" };

    if (tab == TAB_NET) {
        if (g_langMode == LANG_UK) return hNetUk;
        if (g_langMode == LANG_RU) return hNetRu;
        return hNetEn;
    }
    if (tab == TAB_STARTUP) {
        if (g_langMode == LANG_UK) return hStartUk;
        if (g_langMode == LANG_RU) return hStartRu;
        return hStartEn;
    }
    if (tab == TAB_SCAN || tab == TAB_QUAR) {
        if (g_langMode == LANG_UK) return hScanUk;
        if (g_langMode == LANG_RU) return hScanRu;
        return hScanEn;
    }
    if (g_langMode == LANG_UK) return hProcUk;
    if (g_langMode == LANG_RU) return hProcRu;
    return hProcEn;
}

static void UpdateHeaderArrows() {
    if (!g_hList) return;
    const wchar_t* const* hdr = GetTabHeaders(g_activeTab);
    for (int i = 0; i < 4; ++i) {
        std::wstring label = hdr[i];
        if (i == g_sortCol) label += g_sortAsc ? L" ▲" : L" ▼";
        LVCOLUMNW col{};
        col.mask = LVCF_TEXT;
        col.pszText = const_cast<LPWSTR>(label.c_str());
        ListView_SetColumn(g_hList, i, &col);
    }
}

static void ApplyLanguageUI(HWND hwnd) {
    const wchar_t* tabs[5] = {
        T(L"ПРОЦЕССЫ", L"ПРОЦЕСИ", L"PROCESSES"),
        T(L"СЕТЬ", L"МЕРЕЖА", L"NETWORK"),
        T(L"АВТОЗАГРУЗКА", L"АВТОЗАВАНТАЖЕННЯ", L"STARTUP"),
        T(L"СКАНЕР", L"СКАНЕР", L"SCANNER"),
        T(L"КАРАНТИН", L"КАРАНТИН", L"QUARANTINE")
    };
    for (int i = 0; i < 5; ++i) {
        TCITEMW ti{ TCIF_TEXT };
        ti.pszText = const_cast<LPWSTR>(tabs[i]);
        TabCtrl_SetItem(g_hTab, i, &ti);
    }

    SetDlgItemTextW(hwnd, IDC_BTN_BROWSE, T(L"ПАПКА...", L"ТЕКА...", L"FOLDER..."));
    SetDlgItemTextW(hwnd, IDC_BTN_SCAN, T(L"СКАНИРОВАТЬ", L"СКАНУВАТИ", L"SCAN"));
    SetDlgItemTextW(hwnd, IDC_BTN_PAUSE, T(L"ПАУЗА", L"ПАУЗА", L"PAUSE"));
    SetDlgItemTextW(hwnd, IDC_BTN_STOP, T(L"СТОП", L"СТОП", L"STOP"));
    SetDlgItemTextW(hwnd, IDC_BTN_ADMIN, L"ADMIN");
    SetDlgItemTextW(hwnd, IDC_BTN_FULLSCREEN, T(L"ПОЛНЫЙ ЭКРАН", L"ПОВНИЙ ЕКРАН", L"FULLSCREEN"));
    SetDlgItemTextW(hwnd, IDC_LBL_SEARCH, T(L"ПОИСК:", L"ПОШУК:", L"SEARCH:"));
    SendMessageW(g_hFilter, EM_SETCUEBANNER, FALSE, (LPARAM)T(L"Фильтр по имени, PID, пути...", L"Фільтр за ім'ям, PID, шляхом...", L"Filter by name, PID, path..."));
    SetWindowTextW(g_hChkExt, T(L"ТОЛЬКО ВНЕШНИЕ", L"ЛИШЕ ЗОВНІШНІ", L"EXTERNAL ONLY"));

    SetDlgItemTextW(hwnd, IDC_BTN_DETAILS, T(L"ДЕТАЛИ", L"ДЕТАЛІ", L"DETAILS"));
    SetDlgItemTextW(hwnd, IDC_BTN_KILL, T(L"ЗАВЕРШИТЬ", L"ЗАВЕРШИТИ", L"KILL"));
    SetDlgItemTextW(hwnd, IDC_BTN_QUAR, T(L"В КАРАНТИН", L"У КАРАНТИН", L"QUARANTINE"));
    SetDlgItemTextW(hwnd, IDC_BTN_RESTORE, T(L"ВОССТАНОВИТЬ", L"ВІДНОВИТИ", L"RESTORE"));
    SetDlgItemTextW(hwnd, IDC_BTN_ALLOW, T(L"БЕЛЫЙ СПИСОК", L"БІЛИЙ СПИСОК", L"ALLOWLIST"));
    SetDlgItemTextW(hwnd, IDC_BTN_REFRESH, T(L"ОБНОВИТЬ", L"ОНОВИТИ", L"REFRESH"));
    SetDlgItemTextW(hwnd, IDC_BTN_LIVE, T(L"РЕАЛ-ТАЙМ", L"РЕАЛ-ТАЙМ", L"LIVE"));
    SetDlgItemTextW(hwnd, IDC_BTN_FOLDER, T(L"ПАПКА", L"ТЕКА", L"FOLDER"));
    SetDlgItemTextW(hwnd, IDC_BTN_PROPS, T(L"СВОЙСТВА", L"ВЛАСТИВОСТІ", L"PROPERTIES"));
    SetDlgItemTextW(hwnd, IDC_BTN_HOSTS, L"HOSTS");
    SetDlgItemTextW(hwnd, IDC_BTN_EXPORT, T(L"ЭКСПОРТ", L"ЕКСПОРТ", L"EXPORT"));
    SetDlgItemTextW(hwnd, IDC_BTN_MENU, T(L"МЕНЮ", L"МЕНЮ", L"MENU"));

    SetWindowTextW(g_hSetupBox, T(L"НАЧАЛЬНАЯ НАСТРОЙКА", L"ПОЧАТКОВЕ НАЛАШТУВАННЯ", L"INITIAL SETUP"));
    SetWindowTextW(g_hSetupLblName, T(L"ИМЯ:", L"ІМ'Я:", L"NAME:"));
    SetWindowTextW(g_hSetupLblLang, T(L"ЯЗЫК:", L"МОВА:", L"LANGUAGE:"));
    SetWindowTextW(g_hSetupLblTheme, T(L"ТЕМА:", L"ТЕМА:", L"THEME:"));
    SetWindowTextW(g_hSetupBtnYellow, T(L"ЖЁЛТЫЙ", L"ЖОВТИЙ", L"YELLOW"));
    SetWindowTextW(g_hSetupBtnGreen, T(L"ЗЕЛЁНЫЙ", L"ЗЕЛЕНИЙ", L"GREEN"));
    SetWindowTextW(g_hSetupBtnOrange, T(L"ОРАНЖЕВЫЙ", L"ПОМАРАНЧЕВИЙ", L"ORANGE"));
    SetWindowTextW(g_hSetupBtnApply, T(L"ПРИМЕНИТЬ И ЗАПУСТИТЬ", L"ЗАСТОСУВАТИ І ЗАПУСТИТИ", L"APPLY AND START"));

    SetWindowTextW(g_hMenuThemeBox, T(L"ТЕМА ОФОРМЛЕНИЯ", L"ТЕМА ОФОРМЛЕННЯ", L"COLOR THEME"));
    SetWindowTextW(g_hMenuBtnYellow, T(L"БУНКЕР (ЖЁЛТЫЙ)", L"БУНКЕР (ЖОВТИЙ)", L"BUNKER (YELLOW)"));
    SetWindowTextW(g_hMenuBtnGreen, T(L"РАДИАЦИЯ (ЗЕЛЁНЫЙ)", L"РАДІАЦІЯ (ЗЕЛЕНИЙ)", L"RADIATION (GREEN)"));
    SetWindowTextW(g_hMenuBtnOrange, T(L"ТРЕВОГА (ОРАНЖЕВЫЙ)", L"ТРИВОГА (ПОМАРАНЧЕВИЙ)", L"ALERT (ORANGE)"));
    SetWindowTextW(g_hMenuChkAuto, T(L"АВТО-УГРОЗА (HIGH)", L"АВТО-ЗАГРОЗА (HIGH)", L"AUTO-THREAT (HIGH)"));

    SetWindowTextW(g_hMenuDocsBox, T(L"ДОКУМЕНТЫ И СТАРТ", L"ДОКУМЕНТИ ТА СТАРТ", L"DOCS & SETUP"));
    SetWindowTextW(g_hMenuBtnLicense, L"LICENSE.TXT");
    SetWindowTextW(g_hMenuBtnReadme, L"README.TXT");
    SetWindowTextW(g_hMenuBtnWizard, T(L"МАСТЕР ЗАПУСКА", L"МАЙСТЕР ЗАПУСКУ", L"SETUP WIZARD"));

    SetWindowTextW(g_hMenuAboutBox, T(L"О ПРОГРАММЕ И КОНТАКТЫ", L"ПРО ПРОГРАМУ ТА КОНТАКТИ", L"ABOUT & CONTACT"));
    SetWindowTextW(g_hMenuBtnCopyMail, T(L"КОПИРОВАТЬ EMAIL", L"КОПІЮВАТИ EMAIL", L"COPY EMAIL"));

    UpdateHeaderArrows();
    RefreshAboutText();
    InvalidateRect(hwnd, nullptr, TRUE);
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

static void ApplyColorTheme(HWND hwnd, int mode, bool save = true) {
    g_themeMode = mode;
    if (mode == THEME_GREEN) {
        g_clrAccent   = RGB(77, 255, 107);
        g_clrAccentHi = RGB(142, 255, 162);
        g_clrText     = RGB(112, 255, 138);
        g_clrMuted    = RGB(86, 156, 98);
    } else if (mode == THEME_ORANGE) {
        g_clrAccent   = RGB(255, 140, 26);
        g_clrAccentHi = RGB(255, 174, 82);
        g_clrText     = RGB(255, 162, 66);
        g_clrMuted    = RGB(168, 118, 72);
    } else {
        g_themeMode   = THEME_YELLOW;
        g_clrAccent   = RGB(255, 204, 0);
        g_clrAccentHi = RGB(255, 224, 72);
        g_clrText     = RGB(255, 214, 51);
        g_clrMuted    = RGB(168, 152, 92);
    }
    if (g_brAccent) DeleteObject(g_brAccent);
    g_brAccent = CreateSolidBrush(ActiveAccentColor());
    if (g_hList) {
        ListView_SetTextColor(g_hList, (g_autoThreatTheme && g_threatActive) ? RGB(255, 120, 120) : g_clrText);
        InvalidateRect(g_hList, nullptr, TRUE);
    }
    RefreshAboutText();
    if (hwnd) {
        InvalidateRect(hwnd, nullptr, TRUE);
        RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        if (g_hDetails && IsWindow(g_hDetails)) InvalidateRect(g_hDetails, nullptr, TRUE);
        if (save) SaveSettings(hwnd);
    }
}

static void SetThreatState(HWND hwnd, bool active) {
    if (g_threatActive == active) return;
    g_threatActive = active;
    ApplyColorTheme(hwnd, g_themeMode, false);
}

static void SetLoadingTape(HWND hwnd, bool active, const std::wstring& label = L"") {
    g_loadingTape = active;
    if (!label.empty()) g_tapeLabel = label;
    if (active) {
        SetTimer(hwnd, 2, 30, nullptr);
    } else {
        KillTimer(hwnd, 2);
    }
    if (hwnd && IsWindow(hwnd)) {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        int tapeH = 68, tapeY = (rc.bottom - tapeH) / 2;
        RECT tapeRect{ 0, tapeY, rc.right, tapeY + tapeH };
        InvalidateRect(hwnd, &tapeRect, FALSE);
    }
}

static std::wstring FormatFileSize(uint64_t bytes) {
    const wchar_t* units[4] = {
        T(L"Б", L"Б", L"B"),
        T(L"КБ", L"КБ", L"KB"),
        T(L"МБ", L"МБ", L"MB"),
        T(L"ГБ", L"ГБ", L"GB")
    };
    double v = (double)bytes;
    int u = 0;
    while (v >= 1024.0 && u < 3) { v /= 1024.0; u++; }
    std::wstringstream ss;
    ss << std::fixed << std::setprecision(u == 0 ? 0 : 2) << v << L" " << units[u];
    return ss.str();
}

static std::wstring FormatFileTime(const FILETIME& ft) {
    FILETIME local{};
    SYSTEMTIME st{};
    FileTimeToLocalFileTime(&ft, &local);
    FileTimeToSystemTime(&local, &st);
    wchar_t buf[64]{};
    swprintf_s(buf, L"%04u-%02u-%02u %02u:%02u:%02u",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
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

static void CopyToClipboard(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return;
    EmptyClipboard();
    size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        memcpy(GlobalLock(hMem), text.c_str(), bytes);
        GlobalUnlock(hMem);
        SetClipboardData(CF_UNICODETEXT, hMem);
    }
    CloseClipboard();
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
    g_hInst = hInst;
    EnablePrivilege(SE_DEBUG_NAME);

    std::wstring ini = GetIniPath();
    g_themeMode = (int)GetPrivateProfileIntW(L"General", L"Theme", THEME_YELLOW, ini.c_str());
    g_langMode = (int)GetPrivateProfileIntW(L"General", L"Lang", LANG_EN, ini.c_str());
    g_firstRunDone = GetPrivateProfileIntW(L"General", L"FirstRunDone", 0, ini.c_str()) != 0;
    g_autoThreatTheme = GetPrivateProfileIntW(L"General", L"AutoThreat", 1, ini.c_str()) != 0;

    wchar_t nameBuf[128]{};
    GetPrivateProfileStringW(L"General", L"MinerName", L"Miner", nameBuf, _countof(nameBuf), ini.c_str());
    if (nameBuf[0]) g_minerName = nameBuf;

    g_setupLang = g_langMode;
    g_setupTheme = g_themeMode;

    g_brBlack = CreateSolidBrush(CLR_BLACK);
    g_brPanel = CreateSolidBrush(CLR_PANEL);
    ApplyColorTheme(nullptr, g_themeMode, false);
    g_fontTag = L"ERR";

    g_hHeaderIcon = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(101), IMAGE_ICON, 28, 28, LR_DEFAULTCOLOR));
    if (!g_hHeaderIcon) g_hHeaderIcon = LoadIconW(hInst, MAKEINTRESOURCEW(101));

    DWORD resErr = 0, diskErr = 0;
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
        } else resErr = GetLastError();
    } else resErr = GetLastError();

    if (!g_hMemFontRes) {
        fs::path localFont = fs::path(GetExeDir()) / L"warface.ttf";
        std::error_code ec;
        if (fs::exists(localFont, ec)) {
            if (AddFontResourceExW(localFont.c_str(), FR_PRIVATE, nullptr) > 0) {
                g_fontDiskLoaded = true;
                g_fontTag = L"DISK";
            } else diskErr = GetLastError();
        } else diskErr = ERROR_FILE_NOT_FOUND;
    }

    HDC hdcScr = GetDC(nullptr);
    LOGFONTW probe{};
    probe.lfCharSet = DEFAULT_CHARSET;
    std::wstring found = L"Warface";
    EnumFontFamiliesExW(hdcScr, &probe, EnumWarfaceProc, (LPARAM)&found, 0);
    ReleaseDC(nullptr, hdcScr);
    g_fontFace = found;

    if (g_hMemFontRes || g_fontDiskLoaded) g_fontTag += L":" + g_fontFace;
    else g_fontTag = L"ERR(R=" + std::to_wstring(resErr) + L",D=" + std::to_wstring(diskErr) + L")";

    g_hFontTitle = MakeWarfaceFont(-26, FW_HEAVY);
    g_hFontUI    = MakeWarfaceFont(-15, FW_BOLD);
    g_hFontMono  = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

    g_hImgSmall = ImageList_Create(16, 16, ILC_COLOR32 | ILC_MASK, 128, 256);
    const wchar_t* sysIcons[] = {
        IDI_APPLICATION, IDI_SHIELD, IDI_WINLOGO, IDI_WARNING, IDI_INFORMATION
    };
    for (auto id : sysIcons) {
        HICON hIc = LoadIconW(nullptr, id);
        if (hIc) ImageList_AddIcon(g_hImgSmall, hIc);
    }
}

static void CleanupTheme() {
    JoinAllWorkers();
    if (g_hDetails && IsWindow(g_hDetails)) DestroyWindow(g_hDetails);
    g_hDetails = nullptr;
    if (g_hHeaderIcon) { DestroyIcon(g_hHeaderIcon); g_hHeaderIcon = nullptr; }
    if (g_hImgSmall) { ImageList_Destroy(g_hImgSmall); g_hImgSmall = nullptr; }
    if (g_hFontTitle) { DeleteObject(g_hFontTitle); g_hFontTitle = nullptr; }
    if (g_hFontUI) { DeleteObject(g_hFontUI); g_hFontUI = nullptr; }
    if (g_hFontMono) { DeleteObject(g_hFontMono); g_hFontMono = nullptr; }
    if (g_brBlack) { DeleteObject(g_brBlack); g_brBlack = nullptr; }
    if (g_brPanel) { DeleteObject(g_brPanel); g_brPanel = nullptr; }
    if (g_brAccent) { DeleteObject(g_brAccent); g_brAccent = nullptr; }
    if (g_hMemFontRes) { RemoveFontMemResourceEx(g_hMemFontRes); g_hMemFontRes = nullptr; }
    if (g_fontDiskLoaded) {
        fs::path localFont = fs::path(GetExeDir()) / L"warface.ttf";
        RemoveFontResourceExW(localFont.c_str(), FR_PRIVATE, nullptr);
        g_fontDiskLoaded = false;
    }
}

static int GetFileIconIndex(const std::wstring& path, int fallback) {
    if (path.empty() || path == L"-" || path == L"System") return fallback;
    std::wstring key = ToLower(path);
    auto it = g_iconCache.find(key);
    if (it != g_iconCache.end()) return it->second;
    if (g_iconCache.size() > 600) return fallback;

    SHFILEINFOW sfi{};
    int idx = fallback;
    if (SHGetFileInfoW(path.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON) && sfi.hIcon) {
        idx = ImageList_AddIcon(g_hImgSmall, sfi.hIcon);
        DestroyIcon(sfi.hIcon);
    }
    g_iconCache[key] = idx;
    return idx;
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

static FileVersionInfoData GetFileVersionInfoCached(const std::wstring& path) {
    std::wstring key = ToLower(path);
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        auto it = g_verCache.find(key);
        if (it != g_verCache.end()) return it->second;
    }

    FileVersionInfoData out{};
    if (!path.empty() && path != L"-" && PathFileExistsW(path.c_str())) {
        out.signedOk = IsSignedAuthenticode(path);
        DWORD handle = 0;
        DWORD sz = GetFileVersionInfoSizeW(path.c_str(), &handle);
        if (sz > 0) {
            std::vector<BYTE> data(sz);
            if (GetFileVersionInfoW(path.c_str(), 0, sz, data.data())) {
                struct LangCP { WORD lang; WORD cp; } *lpTranslate = nullptr;
                UINT cbTranslate = 0;
                if (VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", (LPVOID*)&lpTranslate, &cbTranslate) && cbTranslate >= sizeof(LangCP)) {
                    wchar_t sub[128]{};
                    swprintf_s(sub, L"\\StringFileInfo\\%04x%04x\\CompanyName", lpTranslate[0].lang, lpTranslate[0].cp);
                    wchar_t* val = nullptr; UINT len = 0;
                    if (VerQueryValueW(data.data(), sub, (LPVOID*)&val, &len) && val) out.company = Trim(val);
                    swprintf_s(sub, L"\\StringFileInfo\\%04x%04x\\ProductName", lpTranslate[0].lang, lpTranslate[0].cp);
                    if (VerQueryValueW(data.data(), sub, (LPVOID*)&val, &len) && val) out.product = Trim(val);
                }
            }
        }
        std::wstring cl = ToLower(out.company);
        out.isMicrosoft = out.signedOk && (cl.find(L"microsoft") != std::wstring::npos);
    }

    std::lock_guard<std::mutex> lk(g_mtx);
    g_verCache[key] = out;
    return out;
}

static std::wstring QueryProcessCommandLine(DWORD pid) {
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (!hProc) return L"-";
    typedef NTSTATUS(NTAPI* PFN_NtQueryInformationProcess)(HANDLE, PROCESSINFOCLASS, PVOID, ULONG, PULONG);
    auto fn = reinterpret_cast<PFN_NtQueryInformationProcess>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess"));
    std::wstring cmd = L"-";
    if (fn) {
        PROCESS_BASIC_INFORMATION pbi{};
        ULONG retLen = 0;
        if (fn(hProc, ProcessBasicInformation, &pbi, sizeof(pbi), &retLen) == 0 && pbi.PebBaseAddress) {
            PEB peb{};
            if (ReadProcessMemory(hProc, pbi.PebBaseAddress, &peb, sizeof(peb), nullptr) && peb.ProcessParameters) {
                RTL_USER_PROCESS_PARAMETERS params{};
                if (ReadProcessMemory(hProc, peb.ProcessParameters, &params, sizeof(params), nullptr) && params.CommandLine.Length > 0) {
                    std::wstring buf(params.CommandLine.Length / sizeof(wchar_t), 0);
                    if (ReadProcessMemory(hProc, params.CommandLine.Buffer, buf.data(), params.CommandLine.Length, nullptr)) {
                        cmd = buf;
                    }
                }
            }
        }
    }
    CloseHandle(hProc);
    return cmd;
}

static void PostBatch(HWND hwnd, uint64_t gen, int tab, bool clearFirst, std::vector<RowData>&& rows, bool done = false) {
    if (g_closing.load() || !IsWindow(hwnd)) return;
    auto* p = new BatchPayload{ gen, tab, clearFirst, done, std::move(rows) };
    if (!PostMessageW(hwnd, WM_APP_BATCH, 0, reinterpret_cast<LPARAM>(p))) delete p;
}

static void PostStatus(HWND hwnd, const std::wstring& s) {
    if (g_closing.load() || !IsWindow(hwnd)) return;
    auto* p = new std::wstring(s);
    if (!PostMessageW(hwnd, WM_APP_STATUS, 0, reinterpret_cast<LPARAM>(p))) delete p;
}

static void RebuildListView() {
    if (!g_hList) return;
    UpdateHeaderArrows();
    std::wstring needle = ToLower(Trim(g_filterText));
    std::vector<RowData> copy;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        copy = g_rows;
    }

    if (g_sortCol >= 0) {
        int col = g_sortCol;
        bool asc = g_sortAsc;
        std::stable_sort(copy.begin(), copy.end(), [col, asc](const RowData& a, const RowData& b) {
            const std::wstring& sa = (col == 0) ? a.c0 : (col == 1) ? a.c1 : (col == 2) ? a.c2 : a.c3;
            const std::wstring& sb = (col == 0) ? b.c0 : (col == 1) ? b.c1 : (col == 2) ? b.c2 : b.c3;
            auto riskRank = [](const std::wstring& s) {
                if (s.rfind(L"Высокий", 0) == 0 || s.rfind(L"Високий", 0) == 0 || s.rfind(L"HIGH", 0) == 0) return 3;
                if (s.rfind(L"Средний", 0) == 0 || s.rfind(L"Середній", 0) == 0 || s.rfind(L"MED", 0) == 0
                    || s.rfind(L"Карантин", 0) == 0 || s.rfind(L"QUAR", 0) == 0) return 2;
                if (s.rfind(L"Инфо", 0) == 0 || s.rfind(L"Інфо", 0) == 0 || s.rfind(L"INFO", 0) == 0) return 1;
                return 0;
            };
            bool numA = !sa.empty() && std::all_of(sa.begin(), sa.end(), ::iswdigit);
            bool numB = !sb.empty() && std::all_of(sb.begin(), sb.end(), ::iswdigit);
            int cmp = 0;
            if (numA && numB) {
                unsigned long va = wcstoul(sa.c_str(), nullptr, 10);
                unsigned long vb = wcstoul(sb.c_str(), nullptr, 10);
                cmp = (va < vb) ? -1 : (va > vb ? 1 : 0);
            } else if (col == 0 && (riskRank(sa) > 0 || riskRank(sb) > 0)) {
                int ra = riskRank(sa), rb = riskRank(sb);
                cmp = (ra < rb) ? -1 : (ra > rb ? 1 : _wcsicmp(sa.c_str(), sb.c_str()));
            } else {
                cmp = _wcsicmp(sa.c_str(), sb.c_str());
            }
            return asc ? (cmp < 0) : (cmp > 0);
        });
    }

    SendMessageW(g_hList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g_hList);
    for (const auto& r : copy) {
        if (!needle.empty()) {
            std::wstring hay = ToLower(r.c0 + L" " + r.c1 + L" " + r.c2 + L" " + r.c3 + L" " + r.meta);
            if (hay.find(needle) == std::wstring::npos) continue;
        }
        int idx = ListView_GetItemCount(g_hList);
        LVITEMW item{};
        item.mask = LVIF_TEXT | LVIF_IMAGE;
        item.iItem = idx;
        item.pszText = const_cast<LPWSTR>(r.c0.c_str());
        item.iImage = GetFileIconIndex(r.iconPath, r.fallbackIcon);
        ListView_InsertItem(g_hList, &item);
        ListView_SetItemText(g_hList, idx, 1, const_cast<LPWSTR>(r.c1.c_str()));
        ListView_SetItemText(g_hList, idx, 2, const_cast<LPWSTR>(r.c2.c_str()));
        ListView_SetItemText(g_hList, idx, 3, const_cast<LPWSTR>(r.c3.c_str()));
    }
    SendMessageW(g_hList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_hList, nullptr, TRUE);
}

static void ApplyWarfaceToAll(HWND hwnd) {
    SendMessageW(hwnd, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    HWND controls[] = {
        g_hEditPath, g_hTab, g_hLblSearch, g_hFilter, g_hChkExt, g_hList, g_hStatus, g_hBtnMenu, g_hAuthor,
        g_hSetupBox, g_hSetupLblName, g_hSetupEditName, g_hSetupLblLang, g_hSetupBtnRu, g_hSetupBtnUk, g_hSetupBtnEn,
        g_hSetupLblTheme, g_hSetupBtnYellow, g_hSetupBtnGreen, g_hSetupBtnOrange, g_hSetupBtnApply,
        g_hMenuThemeBox, g_hMenuBtnYellow, g_hMenuBtnGreen, g_hMenuBtnOrange, g_hMenuChkAuto,
        g_hMenuDocsBox, g_hMenuBtnLicense, g_hMenuBtnReadme, g_hMenuBtnWizard,
        g_hMenuAboutBox, g_hMenuBtnCopyMail
    };
    for (HWND c : controls) if (c) SendMessageW(c, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    if (g_hMenuAboutText) SendMessageW(g_hMenuAboutText, WM_SETFONT, (WPARAM)g_hFontMono, TRUE);
    if (g_hMenuContactText) SendMessageW(g_hMenuContactText, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
    int btnIds[] = {
        IDC_BTN_BROWSE, IDC_BTN_SCAN, IDC_BTN_PAUSE, IDC_BTN_STOP, IDC_BTN_ADMIN, IDC_BTN_FULLSCREEN,
        IDC_BTN_DETAILS, IDC_BTN_KILL, IDC_BTN_QUAR, IDC_BTN_RESTORE, IDC_BTN_ALLOW,
        IDC_BTN_REFRESH, IDC_BTN_LIVE, IDC_BTN_FOLDER, IDC_BTN_PROPS, IDC_BTN_HOSTS, IDC_BTN_EXPORT, IDC_BTN_MENU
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
    const wchar_t* const* hdr = GetTabHeaders(tab);

    RECT rc{};
    GetClientRect(g_hList, &rc);
    int totalW = std::max(600, (int)rc.right - 24);
    int widths[4] = {
        std::max(110, totalW * 13 / 100),
        std::max(190, totalW * 26 / 100),
        std::max(170, totalW * 23 / 100),
        std::max(210, totalW * 38 / 100)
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
            std::wstring w = Trim(Utf8ToWide(line));
            if (!w.empty()) dst.insert(ToLower(w));
        }
    };
    loadFile(dir / L"hashes_allow.txt", g_allowHashes);
    loadFile(dir / L"hashes_block.txt", g_blockHashes);
}

static bool AnalyzeFile(const std::wstring& path, std::wstring& shaHex, double& entropy, bool& peWx, bool& hasOverlay) {
    shaHex.clear(); entropy = 0.0; peWx = false; hasOverlay = false;
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER fSize{};
    GetFileSizeEx(hFile, &fSize);
    if (fSize.QuadPart > 256LL * 1024LL * 1024LL) {
        CloseHandle(hFile);
        return false;
    }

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

static bool IsExcludedDir(const std::wstring& path) {
    std::wstring low = ToLower(path);
    const wchar_t* skip[] = {
        L"\\windows\\winsxs", L"\\program files\\windowsapps",
        L"\\$recycle.bin", L"\\system volume information"
    };
    for (auto s : skip) if (low.find(s) != std::wstring::npos) return true;
    return false;
}

static const wchar_t* TcpStateName(DWORD state) {
    switch (state) {
    case MIB_TCP_STATE_CLOSED:     return T(L"TCP / Закрыто", L"TCP / Закрито", L"TCP / Closed");
    case MIB_TCP_STATE_LISTEN:     return T(L"TCP / Прослушивание", L"TCP / Прослуховування", L"TCP / Listen");
    case MIB_TCP_STATE_SYN_SENT:   return T(L"TCP / SYN отправлен", L"TCP / SYN надіслано", L"TCP / SYN Sent");
    case MIB_TCP_STATE_SYN_RCVD:   return T(L"TCP / SYN получен", L"TCP / SYN отримано", L"TCP / SYN Rcvd");
    case MIB_TCP_STATE_ESTAB:      return T(L"TCP / Активно", L"TCP / Активно", L"TCP / Established");
    case MIB_TCP_STATE_FIN_WAIT1:  return T(L"TCP / Завершение 1", L"TCP / Завершення 1", L"TCP / Fin Wait 1");
    case MIB_TCP_STATE_FIN_WAIT2:  return T(L"TCP / Завершение 2", L"TCP / Завершення 2", L"TCP / Fin Wait 2");
    case MIB_TCP_STATE_CLOSE_WAIT: return T(L"TCP / Ожидание закрытия", L"TCP / Очікування закриття", L"TCP / Close Wait");
    case MIB_TCP_STATE_CLOSING:    return T(L"TCP / Закрывается", L"TCP / Закривається", L"TCP / Closing");
    case MIB_TCP_STATE_LAST_ACK:   return T(L"TCP / Последнее ACK", L"TCP / Останнє ACK", L"TCP / Last ACK");
    case MIB_TCP_STATE_TIME_WAIT:  return T(L"TCP / Ожидание", L"TCP / Очікування", L"TCP / Time Wait");
    default:                       return L"TCP";
    }
}

static void ScanWorker(HWND hwnd, uint64_t gen, std::wstring root) {
    g_running = true;
    g_stop = false;
    g_paused = false;
    g_highCount = 0;
    g_medCount = 0;
    g_skippedCount = 0;
    LoadHashLists();

    std::vector<std::wstring> stack{ root };
    std::vector<RowData> batch;
    batch.reserve(64);
    size_t scanned = 0, hits = 0;

    while (!stack.empty() && !g_stop && !g_closing && gen == g_gen.load()) {
        while (g_paused && !g_stop && !g_closing && gen == g_gen.load()) {
            PostStatus(hwnd, L"[" + AuthTag() + L"] " + T(L"Пауза", L"Пауза", L"Paused"));
            Sleep(120);
        }
        if (g_stop || g_closing || gen != g_gen.load()) break;

        std::wstring dir = stack.back();
        stack.pop_back();
        if (IsExcludedDir(dir)) { g_skippedCount++; continue; }

        WIN32_FIND_DATAW fd{};
        HANDLE hFind = FindFirstFileW((dir + L"\\*").c_str(), &fd);
        if (hFind == INVALID_HANDLE_VALUE) { g_skippedCount++; continue; }

        do {
            if (g_stop || g_closing || gen != g_gen.load()) break;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring full = dir + L"\\" + fd.cFileName;

            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) stack.push_back(full);
                continue;
            }

            scanned++;
            if (scanned % 250 == 0) {
                PostStatus(hwnd, L"[" + AuthTag() + L"] " + std::to_wstring(scanned) + L" | HIGH:" + std::to_wstring(g_highCount.load()) + L" MED:" + std::to_wstring(g_medCount.load()));
                Sleep(1);
            }

            std::wstring ext = ToLower(PathFindExtensionW(fd.cFileName));
            bool isExec = (ext == L".exe" || ext == L".dll" || ext == L".scr" || ext == L".sys" ||
                ext == L".ps1" || ext == L".vbs" || ext == L".bat" || ext == L".hta" || ext == L".lnk");
            bool dbl = HasDoubleExtension(fd.cFileName);
            if (!isExec && !dbl) continue;

            std::wstring sha;
            double entropy = 0.0;
            bool wx = false, overlay = false;
            if (!AnalyzeFile(full, sha, entropy, wx, overlay)) { g_skippedCount++; continue; }
            if (g_allowHashes.count(sha)) continue;

            std::vector<std::wstring> reasons;
            std::wstring risk = T(L"Низкий", L"Низький", L"Low");
            std::wstring highRisk = T(L"Высокий", L"Високий", L"High");
            std::wstring medRisk = T(L"Средний", L"Середній", L"Medium");
            std::wstring low = ToLower(full);

            if (g_blockHashes.count(sha)) { reasons.push_back(L"Blocklist"); risk = highRisk; }
            if (dbl) { reasons.push_back(L"DoubleExt"); risk = highRisk; }
            if (wx) { reasons.push_back(L"RWX"); if (risk != highRisk) risk = medRisk; }
            if (overlay) { reasons.push_back(L"Overlay"); if (risk != highRisk) risk = medRisk; }
            if (entropy >= 7.35) { reasons.push_back(L"Entropy"); if (risk != highRisk) risk = medRisk; }
            if ((ext == L".exe" || ext == L".scr" || ext == L".bat") &&
                (low.find(L"\\temp\\") != std::wstring::npos || low.find(L"\\users\\public\\") != std::wstring::npos)) {
                reasons.push_back(L"TempDir"); risk = highRisk;
            }

            if (!reasons.empty()) {
                if (risk == highRisk) g_highCount++;
                else if (risk == medRisk) g_medCount++;

                std::wstring joined;
                for (size_t i = 0; i < reasons.size(); ++i) {
                    if (i) joined += L", ";
                    joined += reasons[i];
                }
                std::wstringstream rs;
                rs << joined << L" (H=" << std::fixed << std::setprecision(2) << entropy << L")";
                uint64_t fsz = (static_cast<uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
                std::wstring meta = std::wstring(T(L"Размер: ", L"Розмір: ", L"Size: ")) + FormatFileSize(fsz)
                    + L"\n" + T(L"Изменён: ", L"Змінено: ", L"Modified: ") + FormatFileTime(fd.ftLastWriteTime);
                batch.push_back(RowData{ risk, full, rs.str(), sha, full, (risk == highRisk) ? 3 : 0, meta });
                hits++;
                if (batch.size() >= 32) {
                    PostBatch(hwnd, gen, TAB_SCAN, false, std::move(batch), false);
                    batch.clear();
                }
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }

    if (!batch.empty() && !g_closing && gen == g_gen.load()) {
        PostBatch(hwnd, gen, TAB_SCAN, false, std::move(batch), true);
    } else if (!g_closing && gen == g_gen.load()) {
        PostBatch(hwnd, gen, TAB_SCAN, false, {}, true);
    }

    if (!g_closing && gen == g_gen.load()) {
        PostStatus(hwnd, L"[" + AuthTag() + L"] " + std::to_wstring(scanned) + L" | " + T(L"Совпадений: ", L"Збігів: ", L"Hits: ") + std::to_wstring(hits));
    }
    g_running = false;
    g_paused = false;
    if (!g_closing && IsWindow(hwnd)) PostMessageW(hwnd, WM_APP_DONE, 0, 0);
}

static void LoadProcesses(HWND hwnd, uint64_t gen) {
    std::vector<RowData> batch;
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) {
        PostBatch(hwnd, gen, TAB_PROC, true, {}, true);
        return;
    }

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    size_t total = 0;
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (g_closing || gen != g_gen.load()) break;
            DWORD pid = pe.th32ProcessID;
            if (!pid) continue;
            std::wstring name = pe.szExeFile;
            std::wstring path = L"-";
            std::wstring status = T(L"Защищён", L"Захищено", L"Protected");
            int fb = 1;

            if (pid == 4 || _wcsicmp(name.c_str(), L"Registry") == 0) {
                status = T(L"Ядро", L"Ядро", L"Kernel");
                fb = 1;
            } else {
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
                            status = T(L"Подозрительный путь", L"Підозрілий шлях", L"Suspicious path"); fb = 3;
                        } else if (low.find(L"\\windows\\") != std::wstring::npos) {
                            status = L"Windows"; fb = 1;
                        } else {
                            status = T(L"Приложение", L"Програма", L"App"); fb = 2;
                        }
                    }
                    CloseHandle(hProc);
                }
            }
            std::wstring meta = L"PPID: " + std::to_wstring(pe.th32ParentProcessID);
            batch.push_back(RowData{ std::to_wstring(pid), name, status, path, path, fb, meta });
            total++;
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
    if (!g_closing && gen == g_gen.load()) {
        PostBatch(hwnd, gen, TAB_PROC, true, std::move(batch), true);
        PostStatus(hwnd, L"[" + AuthTag() + L"] " + std::to_wstring(total) + L" | " + g_fontTag);
    }
}

static void LoadNetwork(HWND hwnd, uint64_t gen, bool externalOnly) {
    std::map<DWORD, std::wstring> procMap;
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
        if (Process32FirstW(hSnap, &pe)) {
            do {
                procMap[pe.th32ProcessID] = pe.szExeFile;
            } while (Process32NextW(hSnap, &pe));
        }
        CloseHandle(hSnap);
    }

    std::vector<RowData> batch;
    size_t shown = 0;
    DWORD size = 0;
    GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
    std::vector<BYTE> buf(size);
    if (GetExtendedTcpTable(buf.data(), &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0) == NO_ERROR) {
        auto* tbl = reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buf.data());
        for (DWORD i = 0; i < tbl->dwNumEntries && !g_closing && gen == g_gen.load(); ++i) {
            const auto& r = tbl->table[i];
            in_addr la{}, ra{}; la.S_un.S_addr = r.dwLocalAddr; ra.S_un.S_addr = r.dwRemoteAddr;
            wchar_t lStr[64]{}, rStr[64]{};
            InetNtopW(AF_INET, &la, lStr, 64); InetNtopW(AF_INET, &ra, rStr, 64);
            int lPort = ntohs((u_short)r.dwLocalPort), rPort = ntohs((u_short)r.dwRemotePort);
            bool isLoop = (r.dwRemoteAddr == 0 || (r.dwRemoteAddr & 0xFF) == 127);
            if (externalOnly && isLoop) continue;

            auto it = procMap.find(r.dwOwningPid);
            std::wstring pname = (it != procMap.end()) ? it->second : L"System";
            std::wstring pair = std::wstring(lStr) + L":" + std::to_wstring(lPort) + L" -> " + rStr + L":" + std::to_wstring(rPort);
            std::wstring procCol = pname + L" (" + std::to_wstring(r.dwOwningPid) + L")";
            std::wstring risk = (rPort == 4444 || rPort == 1337 || rPort == 9001 || rPort == 31337)
                ? T(L"Высокий", L"Високий", L"High")
                : (isLoop ? T(L"Низкий", L"Низький", L"Low") : T(L"Инфо", L"Інфо", L"Info"));
            batch.push_back(RowData{ TcpStateName(r.dwState), pair, procCol, risk, L"",
                (risk == T(L"Высокий", L"Високий", L"High")) ? 3 : 4, L"PID: " + std::to_wstring(r.dwOwningPid) });
            shown++;
        }
    }

    size = 0;
    GetExtendedUdpTable(nullptr, &size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);
    buf.resize(size);
    if (GetExtendedUdpTable(buf.data(), &size, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0) == NO_ERROR) {
        auto* tbl = reinterpret_cast<MIB_UDPTABLE_OWNER_PID*>(buf.data());
        for (DWORD i = 0; i < tbl->dwNumEntries && !g_closing && gen == g_gen.load(); ++i) {
            const auto& r = tbl->table[i];
            in_addr la{}; la.S_un.S_addr = r.dwLocalAddr;
            wchar_t lStr[64]{}; InetNtopW(AF_INET, &la, lStr, 64);
            int lPort = ntohs((u_short)r.dwLocalPort);
            bool isLoop = (r.dwLocalAddr == 0 || (r.dwLocalAddr & 0xFF) == 127);
            if (externalOnly && isLoop) continue;

            auto it = procMap.find(r.dwOwningPid);
            std::wstring pname = (it != procMap.end()) ? it->second : L"System";
            std::wstring pair = std::wstring(lStr) + L":" + std::to_wstring(lPort) + L" -> *:*";
            std::wstring procCol = pname + L" (" + std::to_wstring(r.dwOwningPid) + L")";
            std::wstring risk = (lPort == 4444 || lPort == 1337 || lPort == 9001 || lPort == 31337)
                ? T(L"Высокий", L"Високий", L"High") : T(L"Инфо", L"Інфо", L"Info");
            batch.push_back(RowData{ L"UDP", pair, procCol, risk, L"",
                (risk == T(L"Высокий", L"Високий", L"High")) ? 3 : 4, L"PID: " + std::to_wstring(r.dwOwningPid) });
            shown++;
        }
    }

    if (!g_closing && gen == g_gen.load()) {
        PostBatch(hwnd, gen, TAB_NET, true, std::move(batch), true);
        PostStatus(hwnd, L"[" + AuthTag() + L"] " + std::to_wstring(shown));
    }
}

static std::wstring ExtractExeFromCmd(const std::wstring& cmd) {
    if (cmd.empty()) return L"";
    if (cmd.front() == L'"') {
        auto q = cmd.find(L'"', 1);
        if (q != std::wstring::npos) return cmd.substr(1, q - 1);
    }
    auto sp = cmd.find(L' ');
    return (sp == std::wstring::npos) ? cmd : cmd.substr(0, sp);
}

static void LoadStartup(HWND hwnd, uint64_t gen) {
    std::vector<RowData> batch;
    struct Entry { HKEY root; const wchar_t* sub; const wchar_t* label; };
    const Entry keys[] = {
        { HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"HKCU\\Run" },
        { HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", L"HKCU\\RunOnce" },
        { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"HKLM\\Run" },
        { HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", L"HKLM\\RunOnce" },
        { HKEY_LOCAL_MACHINE, L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run", L"WOW6432\\Run" },
        { HKEY_LOCAL_MACHINE, L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\RunOnce", L"WOW6432\\RunOnce" }
    };
    int count = 0;
    for (const auto& k : keys) {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(k.root, k.sub, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            wchar_t name[256], val[MAX_PATH * 2];
            DWORD idx = 0, nLen, vLen, type;
            while (!g_closing && gen == g_gen.load()) {
                nLen = 256; vLen = sizeof(val);
                if (RegEnumValueW(hKey, idx++, name, &nLen, nullptr, &type, (LPBYTE)val, &vLen) != ERROR_SUCCESS) break;
                std::wstring exe = ExtractExeFromCmd(val);
                batch.push_back(RowData{ L"Reg", name, val, k.label, exe, 2, L"File: " + (exe.empty() ? L"-" : exe) });
                count++;
            }
            RegCloseKey(hKey);
        }
    }

    wchar_t startupDir[MAX_PATH]{};
    if (SHGetFolderPathW(nullptr, CSIDL_STARTUP, nullptr, 0, startupDir) == S_OK) {
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(startupDir, ec)) {
            if (g_closing || gen != g_gen.load()) break;
            std::wstring p = entry.path().wstring();
            batch.push_back(RowData{ T(L"Папка", L"Тека", L"Folder"), entry.path().filename().wstring(), p, L"Startup", p, 2, L"Path: " + p });
            count++;
        }
    }

    SC_HANDLE hScm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ENUMERATE_SERVICE);
    if (hScm) {
        DWORD needed = 0, returned = 0, resume = 0;
        EnumServicesStatusExW(hScm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE, nullptr, 0, &needed, &returned, &resume, nullptr);
        if (needed > 0) {
            std::vector<BYTE> buf(needed);
            if (EnumServicesStatusExW(hScm, SC_ENUM_PROCESS_INFO, SERVICE_WIN32, SERVICE_ACTIVE,
                buf.data(), needed, &needed, &returned, &resume, nullptr)) {
                auto* svcs = reinterpret_cast<ENUM_SERVICE_STATUS_PROCESSW*>(buf.data());
                for (DWORD i = 0; i < returned && !g_closing && gen == g_gen.load(); ++i) {
                    std::wstring exe;
                    HKEY hSvc = nullptr;
                    std::wstring sub = L"SYSTEM\\CurrentControlSet\\Services\\" + std::wstring(svcs[i].lpServiceName);
                    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, sub.c_str(), 0, KEY_READ, &hSvc) == ERROR_SUCCESS) {
                        wchar_t img[MAX_PATH * 2]{}; DWORD sz = sizeof(img);
                        if (RegQueryValueExW(hSvc, L"ImagePath", nullptr, nullptr, (LPBYTE)img, &sz) == ERROR_SUCCESS) {
                            exe = ExtractExeFromCmd(img);
                        }
                        RegCloseKey(hSvc);
                    }
                    std::wstring lowExe = ToLower(exe);
                    if (lowExe.find(L"\\windows\\system32\\") == std::wstring::npos && lowExe.find(L"\\windows\\syswow64\\") == std::wstring::npos) {
                        batch.push_back(RowData{ T(L"Служба", L"Служба", L"Service"), svcs[i].lpServiceName, exe.empty() ? svcs[i].lpDisplayName : exe, L"Services", exe, 1,
                            L"Desc: " + std::wstring(svcs[i].lpDisplayName) });
                        count++;
                    }
                }
            }
        }
        CloseServiceHandle(hScm);
    }

    if (!g_closing && gen == g_gen.load()) {
        PostBatch(hwnd, gen, TAB_STARTUP, true, std::move(batch), true);
        PostStatus(hwnd, L"[" + AuthTag() + L"] " + std::to_wstring(count));
    }
}

static void LoadQuarantine(HWND hwnd, uint64_t gen) {
    std::vector<RowData> batch;
    fs::path qDir = fs::path(GetExeDir()) / L"Quarantine";
    int count = 0;
    if (fs::exists(qDir)) {
        for (const auto& entry : fs::directory_iterator(qDir)) {
            if (entry.path().extension() != L".meta") continue;
            std::ifstream mf(entry.path(), std::ios::binary);
            std::string line, orig, sha;
            while (std::getline(mf, line)) {
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (line.rfind("orig=", 0) == 0) orig = line.substr(5);
                else if (line.rfind("sha256=", 0) == 0) sha = line.substr(7);
            }
            batch.push_back(RowData{ T(L"Карантин", L"Карантин", L"Quarantine"), Utf8ToWide(orig), entry.path().stem().wstring(), Utf8ToWide(sha), L"", 3, L"ID: " + entry.path().stem().wstring() });
            count++;
        }
    }
    if (!g_closing && gen == g_gen.load()) {
        PostBatch(hwnd, gen, TAB_QUAR, true, std::move(batch), true);
        PostStatus(hwnd, L"[" + AuthTag() + L"] " + std::to_wstring(count));
    }
}

static void SetPageMode(HWND hwnd, int mode);
static void SwitchTab(HWND hwnd, int tab, bool showTape = true);

static LRESULT CALLBACK DetailsWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        auto* text = reinterpret_cast<std::wstring*>(cs->lpCreateParams);
        HWND hEdit = CreateWindowExW(0, L"EDIT", text ? text->c_str() : L"",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_HSCROLL,
            12, 12, 616, 330, hwnd, (HMENU)IDC_DET_EDIT, g_hInst, nullptr);
        SendMessageW(hEdit, WM_SETFONT, (WPARAM)g_hFontMono, TRUE);

        const struct { int id; const wchar_t* label; int x; } btns[] = {
            { IDC_DET_COPY,   T(L"КОПИРОВАТЬ", L"КОПІЮВАТИ", L"COPY"),   12 },
            { IDC_DET_FOLDER, T(L"ПАПКА", L"ТЕКА", L"FOLDER"),          148 },
            { IDC_DET_CLOSE,  T(L"ЗАКРЫТЬ", L"ЗАКРИТИ", L"CLOSE"),       508 }
        };
        for (const auto& b : btns) {
            HWND hb = CreateWindowW(L"BUTTON", b.label, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                b.x, 354, 120, 30, hwnd, (HMENU)(INT_PTR)b.id, g_hInst, nullptr);
            SendMessageW(hb, WM_SETFONT, (WPARAM)g_hFontUI, TRUE);
        }
        return 0;
    }
    case WM_SIZE: {
        int w = LOWORD(lp), h = HIWORD(lp);
        MoveWindow(GetDlgItem(hwnd, IDC_DET_EDIT), 12, 12, std::max(200, w - 24), std::max(120, h - 62), TRUE);
        MoveWindow(GetDlgItem(hwnd, IDC_DET_COPY), 12, h - 40, 124, 28, TRUE);
        MoveWindow(GetDlgItem(hwnd, IDC_DET_FOLDER), 144, h - 40, 136, 28, TRUE);
        MoveWindow(GetDlgItem(hwnd, IDC_DET_CLOSE), std::max(290, w - 132), h - 40, 120, 28, TRUE);
        return 0;
    }
    case WM_CTLCOLOREDIT: SetBkColor((HDC)wp, CLR_PANEL); SetTextColor((HDC)wp, ActiveAccentColor()); return (LRESULT)g_brPanel;
    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        COLORREF fg = (dis->CtlID == IDC_DET_CLOSE) ? CLR_RED : ActiveAccentColor();
        HBRUSH br = CreateSolidBrush((dis->itemState & ODS_SELECTED) ? CLR_PANEL_HI : CLR_BLACK);
        FillRect(dis->hDC, &dis->rcItem, br); DeleteObject(br);
        HPEN pen = CreatePen(PS_SOLID, 2, fg);
        HPEN oldPen = (HPEN)SelectObject(dis->hDC, pen);
        HBRUSH oldBr = (HBRUSH)SelectObject(dis->hDC, g_brBlack);
        Rectangle(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom);
        SelectObject(dis->hDC, oldBr); SelectObject(dis->hDC, oldPen); DeleteObject(pen);
        wchar_t buf[64]{}; GetWindowTextW(dis->hwndItem, buf, _countof(buf));
        SetBkMode(dis->hDC, TRANSPARENT); SetTextColor(dis->hDC, fg);
        HFONT oldF = (HFONT)SelectObject(dis->hDC, g_hFontUI);
        DrawTextW(dis->hDC, buf, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dis->hDC, oldF);
        return TRUE;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_DET_COPY) {
            int len = GetWindowTextLengthW(GetDlgItem(hwnd, IDC_DET_EDIT));
            std::wstring buf(len + 1, 0);
            GetWindowTextW(GetDlgItem(hwnd, IDC_DET_EDIT), buf.data(), len + 1);
            buf.resize(wcslen(buf.c_str()));
            CopyToClipboard(hwnd, buf);
        } else if (id == IDC_DET_FOLDER) {
            int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
            if (sel >= 0) {
                int col = (g_activeTab == TAB_PROC) ? 3 : 1;
                wchar_t path[MAX_PATH * 2]{};
                ListView_GetItemText(g_hList, sel, col, path, _countof(path));
                if (path[0] && wcscmp(path, L"-") != 0) {
                    std::wstring arg = L"/select,\"" + std::wstring(path) + L"\"";
                    ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
                }
            }
        } else if (id == IDC_DET_CLOSE) DestroyWindow(hwnd);
        return 0;
    }
    case WM_DESTROY: if (g_hDetails == hwnd) g_hDetails = nullptr; return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ShowDetailsDialog(HWND hwnd) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    wchar_t c0[256]{}, c1[MAX_PATH * 2]{}, c2[MAX_PATH * 2]{}, c3[MAX_PATH * 2]{};
    ListView_GetItemText(g_hList, sel, 0, c0, _countof(c0));
    ListView_GetItemText(g_hList, sel, 1, c1, _countof(c1));
    ListView_GetItemText(g_hList, sel, 2, c2, _countof(c2));
    ListView_GetItemText(g_hList, sel, 3, c3, _countof(c3));

    std::wstring meta;
    {
        std::lock_guard<std::mutex> lk(g_mtx);
        for (const auto& r : g_rows) if (r.c0 == c0 && r.c1 == c1 && r.c2 == c2 && r.c3 == c3) { meta = r.meta; break; }
    }
    const wchar_t* const* hdr = GetTabHeaders(g_activeTab);
    std::wstring path = (g_activeTab == TAB_PROC) ? c3 : c1;
    std::wstringstream ss;
    ss << hdr[0] << L": " << c0 << L"\r\n" << hdr[1] << L": " << c1 << L"\r\n" << hdr[2] << L": " << c2 << L"\r\n" << hdr[3] << L": " << c3 << L"\r\n";
    if (!meta.empty()) ss << L"\r\n" << meta << L"\r\n";
    if (g_activeTab == TAB_PROC) {
        DWORD pid = (DWORD)wcstoul(c0, nullptr, 10);
        if (pid > 4) ss << L"\r\nCMD: " << QueryProcessCommandLine(pid);
    }
    if (!path.empty() && wcscmp(path.c_str(), L"-") != 0 && PathFileExistsW(path.c_str())) {
        auto ver = GetFileVersionInfoCached(path);
        ss << L"\r\n" << T(L"Компания: ", L"Компанія: ", L"Company: ") << (ver.company.empty() ? L"-" : ver.company)
           << L"\r\n" << T(L"Подпись: ", L"Підпис: ", L"Signed: ") << (ver.signedOk ? L"OK" : L"NO");
    }

    static bool regDone = false;
    if (!regDone) {
        WNDCLASSEXW wc{}; wc.cbSize = sizeof(wc); wc.lpfnWndProc = DetailsWndProc; wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW); wc.hbrBackground = g_brBlack; wc.lpszClassName = L"SchadgeDetailsWnd";
        RegisterClassExW(&wc); regDone = true;
    }
    if (g_hDetails && IsWindow(g_hDetails)) DestroyWindow(g_hDetails);
    std::wstring text = ss.str();
    g_hDetails = CreateWindowExW(WS_EX_DLGMODALFRAME, L"SchadgeDetailsWnd", L"SchadgeInspector — Details",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_SIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT, 656, 436, hwnd, nullptr, g_hInst, &text);
    ShowWindow(g_hDetails, SW_SHOW);
}

static void RelaunchAsAdmin(HWND hwnd) {
    if (IsElevatedProcess()) return;
    SaveSettings(hwnd);
    wchar_t exe[MAX_PATH]{}; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    SHELLEXECUTEINFOW sei{ sizeof(sei) }; sei.lpVerb = L"runas"; sei.lpFile = exe; sei.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&sei)) DestroyWindow(hwnd);
}

static void OpenInNotepad(HWND hwnd, const fs::path& file, const std::string& fallbackText) {
    if (!fs::exists(file)) {
        std::ofstream f(file, std::ios::binary);
        f << "\xEF\xBB\xBF" << fallbackText;
    }
    std::wstring args = L"\"" + file.wstring() + L"\"";
    ShellExecuteW(hwnd, L"open", L"notepad.exe", args.c_str(), GetExeDir().c_str(), SW_SHOWNORMAL);
}

static void OpenReadmeFile(HWND hwnd) {
    OpenInNotepad(hwnd, fs::path(GetExeDir()) / L"README.txt",
        "SchadgeInspector — README\nHandle: AxellTseymet\nDate: 24 декабря 2026\nContact: axelltseymet@gmail.com\n");
}

static void OpenLicenseFile(HWND hwnd) {
    OpenInNotepad(hwnd, fs::path(GetExeDir()) / L"LICENSE.txt",
        "LICENSE — SchadgeInspector\nHandle: AxellTseymet\nDate: 24 декабря 2026\nAS-IS local inspection tool.\n");
}

static void DeleteSelectedStartup(HWND hwnd) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED); if (sel < 0) return;
    wchar_t type[64]{}, name[256]{}, src[256]{};
    ListView_GetItemText(g_hList, sel, 0, type, _countof(type));
    ListView_GetItemText(g_hList, sel, 1, name, _countof(name));
    ListView_GetItemText(g_hList, sel, 3, src, _countof(src));
    if (wcscmp(type, L"Reg") != 0) return;
    HKEY root = (wcsncmp(src, L"HKCU", 4) == 0) ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
    std::wstring sub = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    if (wcsstr(src, L"RunOnce")) sub = L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce";
    if (wcsncmp(src, L"WOW6432", 7) == 0) sub = L"Software\\WOW6432Node\\" + sub;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, sub.c_str(), 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        RegDeleteValueW(hKey, name); RegCloseKey(hKey);
        SpawnWorker(std::thread(LoadStartup, hwnd, ++g_gen));
    }
}

static void StopSelectedService(HWND hwnd) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED); if (sel < 0) return;
    wchar_t type[64]{}, svc[256]{};
    ListView_GetItemText(g_hList, sel, 0, type, _countof(type));
    ListView_GetItemText(g_hList, sel, 1, svc, _countof(svc));
    if (wcscmp(type, L"Service") != 0) return;
    SC_HANDLE hScm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!hScm) return;
    SC_HANDLE hSvc = OpenServiceW(hScm, svc, SERVICE_STOP);
    SERVICE_STATUS st{};
    if (hSvc) { ControlService(hSvc, SERVICE_CONTROL_STOP, &st); CloseServiceHandle(hSvc); }
    CloseServiceHandle(hScm);
    SpawnWorker(std::thread(LoadStartup, hwnd, ++g_gen));
}

static void CheckHostsPopup(HWND hwnd) {
    std::ifstream f(L"C:\\Windows\\System32\\drivers\\etc\\hosts", std::ios::binary);
    std::string line; int bad = 0;
    while (std::getline(f, line)) {
        auto p = line.find('#'); if (p != std::string::npos) line = line.substr(0, p);
        std::istringstream iss(line); std::string ip, host;
        if (iss >> ip >> host && ip != "127.0.0.1" && ip != "::1" && ip != "0.0.0.0") bad++;
    }
    MessageBoxW(hwnd, (std::wstring(T(L"Записей в hosts: ", L"Записів у hosts: ", L"hosts entries: ")) + std::to_wstring(bad)).c_str(), L"SchadgeInspector", MB_OK);
}

static void KillSelectedProcess(HWND hwnd, bool tree) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    wchar_t pidBuf[32]{};
    ListView_GetItemText(g_hList, sel, 0, pidBuf, _countof(pidBuf));
    DWORD pid = (DWORD)wcstoul(pidBuf, nullptr, 10);
    if (!pid || pid == GetCurrentProcessId()) return;

    bool ok = false;
    if (!tree) {
        HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
        if (hProc) {
            ok = TerminateProcess(hProc, 1) != FALSE;
            CloseHandle(hProc);
        }
    }
    if (!ok) {
        std::wstring cmd = tree
            ? (L"/c taskkill /F /T /PID " + std::to_wstring(pid))
            : (L"/c taskkill /F /PID " + std::to_wstring(pid));
        SHELLEXECUTEINFOW sei{ sizeof(sei) };
        sei.lpFile = L"cmd.exe";
        sei.lpParameters = cmd.c_str();
        sei.nShow = SW_HIDE;
        sei.fMask = SEE_MASK_NOCLOSEPROCESS;
        if (ShellExecuteExW(&sei) && sei.hProcess) {
            WaitForSingleObject(sei.hProcess, 4000);
            DWORD code = 1;
            GetExitCodeProcess(sei.hProcess, &code);
            CloseHandle(sei.hProcess);
            ok = (code == 0);
        }
    }

    std::wstring statusMsg = ok
        ? (L"[" + AuthTag() + L"] KILLED PID " + std::to_wstring(pid))
        : (L"[" + AuthTag() + L"] KILL DENIED (PID " + std::to_wstring(pid) + L")");
    SetWindowTextW(g_hStatus, statusMsg.c_str());
    SwitchTab(hwnd, TAB_PROC, false);
}

static void QuarantineSelected(HWND hwnd) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED); if (sel < 0) return;
    wchar_t path[MAX_PATH * 2]{}, sha[128]{};
    ListView_GetItemText(g_hList, sel, 1, path, _countof(path));
    ListView_GetItemText(g_hList, sel, 3, sha, _countof(sha));
    if (!PathFileExistsW(path)) return;
    fs::path qDir = fs::path(GetExeDir()) / L"Quarantine"; fs::create_directories(qDir);
    std::wstring id = std::to_wstring(GetTickCount64());
    if (MoveFileExW(path, (qDir / (id + L".quar")).c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING)) {
        std::ofstream mf(qDir / (id + L".meta"), std::ios::binary);
        mf << "orig=" << WideToUtf8(path) << "\nsha256=" << WideToUtf8(sha) << "\n";
        ListView_SetItemText(g_hList, sel, 0, const_cast<LPWSTR>(T(L"Карантин", L"Карантин", L"Quarantine")));
    }
}

static void AddSelectedToAllowlist() {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED); if (sel < 0) return;
    wchar_t sha[128]{}; ListView_GetItemText(g_hList, sel, 3, sha, _countof(sha));
    if (!sha[0] || wcscmp(sha, L"-") == 0) return;
    std::ofstream f(fs::path(GetExeDir()) / L"hashes_allow.txt", std::ios::binary | std::ios::app);
    f << WideToUtf8(ToLower(sha)) << "\n";
}

static void RestoreQuarantineRow(HWND hwnd, int sel) {
    if (sel < 0) return;
    wchar_t orig[MAX_PATH * 2]{}, id[64]{};
    ListView_GetItemText(g_hList, sel, 1, orig, _countof(orig));
    ListView_GetItemText(g_hList, sel, 2, id, _countof(id));
    fs::path qDir = fs::path(GetExeDir()) / L"Quarantine", dst(orig);
    if (MoveFileExW((qDir / (std::wstring(id) + L".quar")).c_str(), dst.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING)) {
        std::error_code ec; fs::remove(qDir / (std::wstring(id) + L".meta"), ec);
        SpawnWorker(std::thread(LoadQuarantine, hwnd, ++g_gen));
    }
}

static void DeleteQuarantineRow(HWND hwnd, int sel) {
    if (sel < 0) return;
    wchar_t id[64]{}; ListView_GetItemText(g_hList, sel, 2, id, _countof(id));
    fs::path qDir = fs::path(GetExeDir()) / L"Quarantine";
    std::error_code ec; fs::remove(qDir / (std::wstring(id) + L".quar"), ec); fs::remove(qDir / (std::wstring(id) + L".meta"), ec);
    SpawnWorker(std::thread(LoadQuarantine, hwnd, ++g_gen));
}

static void CopySelectedText(int col) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED); if (sel < 0) return;
    wchar_t buf[MAX_PATH * 2]{}; ListView_GetItemText(g_hList, sel, col, buf, _countof(buf));
    CopyToClipboard(g_hList, buf);
}

static void OpenSelectedFolder() {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED); if (sel < 0) return;
    int col = (g_activeTab == TAB_PROC) ? 3 : 1;
    wchar_t path[MAX_PATH * 2]{}; ListView_GetItemText(g_hList, sel, col, path, _countof(path));
    if (!path[0] || wcscmp(path, L"-") == 0) return;
    std::wstring arg = L"/select,\"" + std::wstring(path) + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
}

static void OpenSelectedProperties(HWND hwnd) {
    int sel = ListView_GetNextItem(g_hList, -1, LVNI_SELECTED); if (sel < 0) return;
    int col = (g_activeTab == TAB_PROC) ? 3 : 1;
    wchar_t path[MAX_PATH * 2]{}; ListView_GetItemText(g_hList, sel, col, path, _countof(path));
    if (!path[0] || wcscmp(path, L"-") == 0) return;
    SHELLEXECUTEINFOW sei{ sizeof(sei) }; sei.hwnd = hwnd; sei.lpVerb = L"properties"; sei.lpFile = path; sei.nShow = SW_SHOW; sei.fMask = SEE_MASK_INVOKEIDLIST;
    ShellExecuteExW(&sei);
}

static void ExportReport() {
    fs::path dir(GetExeDir());
    std::lock_guard<std::mutex> lk(g_mtx);
    std::ofstream txt(dir / L"report_schadge.txt", std::ios::binary);
    txt << "\xEF\xBB\xBF" << "SchadgeInspector Report (" << WideToUtf8(g_minerName) << ", 24 декабря 2026)\n\n";
    for (const auto& r : g_rows) txt << WideToUtf8(r.c0) << " | " << WideToUtf8(r.c1) << " | " << WideToUtf8(r.c2) << " | " << WideToUtf8(r.c3) << "\n";
    std::ofstream js(dir / L"report_schadge.json", std::ios::binary);
    js << "{\n  \"tool\": \"SchadgeInspector\",\n  \"author\": \"" << JsonEscape(g_minerName) << "\",\n  \"date\": \"2026-12-24\",\n  \"rows\": [\n";
    for (size_t i = 0; i < g_rows.size(); ++i) {
        const auto& r = g_rows[i];
        js << "    {\"c0\":\"" << JsonEscape(r.c0) << "\",\"c1\":\"" << JsonEscape(r.c1) << "\",\"c2\":\"" << JsonEscape(r.c2) << "\",\"c3\":\"" << JsonEscape(r.c3) << "\"}";
        if (i + 1 < g_rows.size()) js << ",";
        js << "\n";
    }
    js << "  ]\n}\n";
    SetWindowTextW(g_hStatus, L"OK");
}

static void ToggleFullscreen(HWND hwnd, bool forceExit = false) {
    if (!g_fullscreen && !forceExit) {
        g_prevStyle = GetWindowLongW(hwnd, GWL_STYLE); g_prevExStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
        GetWindowPlacement(hwnd, &g_prevPlacement);
        MONITORINFO mi{ sizeof(mi) }; GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongW(hwnd, GWL_STYLE, g_prevStyle & ~(WS_CAPTION | WS_THICKFRAME));
        SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_fullscreen = true;
    } else if (g_fullscreen) {
        SetWindowLongW(hwnd, GWL_STYLE, g_prevStyle); SetWindowLongW(hwnd, GWL_EXSTYLE, g_prevExStyle);
        SetWindowPlacement(hwnd, &g_prevPlacement);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_fullscreen = false;
    }
}

static void DrawHazardStripe(HDC hdc, int x, int y, int w, int h, int shift = 0) {
    if (w <= 0 || h <= 0) return;
    RECT r{ x, y, x + w, y + h }; FillRect(hdc, &r, g_brAccent);
    int saved = SaveDC(hdc);
    HRGN clip = CreateRectRgn(x, y, x + w, y + h);
    if (clip) { SelectClipRgn(hdc, clip); DeleteObject(clip); }
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, g_brBlack);
    HPEN blackPen = CreatePen(PS_SOLID, 1, CLR_BLACK);
    HPEN oldPen = (HPEN)SelectObject(hdc, blackPen);
    int s = ((shift % 24) + 24) % 24;
    for (int i = x - h - s; i < x + w + h + 24; i += 24) {
        POINT pts[4] = { { i, y + h }, { i + 12, y + h }, { i + 12 + h, y }, { i + h, y } };
        Polygon(hdc, pts, 4);
    }
    SelectObject(hdc, oldPen); SelectObject(hdc, oldBr); DeleteObject(blackPen); RestoreDC(hdc, saved);
}

static void DrawLoadingTapeOverlay(HDC hdc, const RECT& rc) {
    if (!g_loadingTape) return;

    int tapeH = 68;
    int tapeY = (rc.bottom - tapeH) / 2;

    HDC memDc = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, std::max(1, (int)rc.right), tapeH);
    HGDIOBJ oldBmp = SelectObject(memDc, memBmp);

    RECT localRc{ 0, 0, rc.right, tapeH };
    FillRect(memDc, &localRc, g_brAccent);

    int saved = SaveDC(memDc);
    HBRUSH oldBr = (HBRUSH)SelectObject(memDc, g_brBlack);
    HPEN blackPen = CreatePen(PS_SOLID, 1, CLR_BLACK);
    HPEN oldPen = (HPEN)SelectObject(memDc, blackPen);
    int s = ((g_tapeOffset % 24) + 24) % 24;
    for (int i = -tapeH - s; i < rc.right + tapeH + 24; i += 24) {
        POINT pts[4] = { { i, tapeH }, { i + 12, tapeH }, { i + 12 + tapeH, 0 }, { i + tapeH, 0 } };
        Polygon(memDc, pts, 4);
    }
    SelectObject(memDc, oldPen); SelectObject(memDc, oldBr); DeleteObject(blackPen); RestoreDC(memDc, saved);

    int boxW = std::min<int>(540, rc.right - 64);
    int boxH = 42;
    RECT labelRect{ (rc.right - boxW) / 2, (tapeH - boxH) / 2, (rc.right + boxW) / 2, (tapeH + boxH) / 2 };
    FillRect(memDc, &labelRect, g_brBlack);

    HPEN pen = CreatePen(PS_SOLID, 2, ActiveAccentColor());
    oldPen = (HPEN)SelectObject(memDc, pen);
    oldBr = (HBRUSH)SelectObject(memDc, GetStockObject(NULL_BRUSH));
    Rectangle(memDc, labelRect.left, labelRect.top, labelRect.right, labelRect.bottom);
    SelectObject(memDc, oldBr); SelectObject(memDc, oldPen); DeleteObject(pen);

    SetBkMode(memDc, TRANSPARENT);
    SetTextColor(memDc, ActiveAccentColor());
    HFONT oldF = (HFONT)SelectObject(memDc, g_hFontUI);
    std::wstring txt = g_tapeLabel.empty() ? L"LOADING..." : g_tapeLabel;
    DrawTextW(memDc, txt.c_str(), -1, &labelRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(memDc, oldF);

    BitBlt(hdc, 0, tapeY, rc.right, tapeH, memDc, 0, 0, SRCCOPY);
    SelectObject(memDc, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDc);
}

static void SetPageMode(HWND hwnd, int mode) {
    g_pageMode = mode;
    int tableShow = (mode == PAGE_TABLE) ? SW_SHOW : SW_HIDE;
    int menuShow  = (mode == PAGE_MENU)  ? SW_SHOW : SW_HIDE;
    int setupShow = (mode == PAGE_SETUP) ? SW_SHOW : SW_HIDE;

    HWND tableIds[] = {
        g_hEditPath, g_hTab, g_hLblSearch, g_hFilter, g_hList,
        GetDlgItem(hwnd, IDC_BTN_BROWSE), GetDlgItem(hwnd, IDC_BTN_SCAN), GetDlgItem(hwnd, IDC_BTN_PAUSE),
        GetDlgItem(hwnd, IDC_BTN_STOP), GetDlgItem(hwnd, IDC_BTN_ADMIN), GetDlgItem(hwnd, IDC_BTN_FULLSCREEN),
        GetDlgItem(hwnd, IDC_BTN_DETAILS), GetDlgItem(hwnd, IDC_BTN_KILL), GetDlgItem(hwnd, IDC_BTN_QUAR),
        GetDlgItem(hwnd, IDC_BTN_RESTORE), GetDlgItem(hwnd, IDC_BTN_ALLOW), GetDlgItem(hwnd, IDC_BTN_REFRESH),
        GetDlgItem(hwnd, IDC_BTN_LIVE), GetDlgItem(hwnd, IDC_BTN_FOLDER), GetDlgItem(hwnd, IDC_BTN_PROPS),
        GetDlgItem(hwnd, IDC_BTN_HOSTS), GetDlgItem(hwnd, IDC_BTN_EXPORT)
    };
    for (HWND c : tableIds) if (c) ShowWindow(c, tableShow);
    ShowWindow(g_hChkExt, (mode == PAGE_TABLE && g_activeTab == TAB_NET) ? SW_SHOW : SW_HIDE);

    HWND menuIds[] = {
        g_hMenuThemeBox, g_hMenuBtnYellow, g_hMenuBtnGreen, g_hMenuBtnOrange, g_hMenuChkAuto,
        g_hMenuDocsBox, g_hMenuBtnLicense, g_hMenuBtnReadme, g_hMenuBtnWizard,
        g_hMenuAboutBox, g_hMenuAboutText, g_hMenuContactText, g_hMenuBtnCopyMail
    };
    for (HWND c : menuIds) if (c) ShowWindow(c, menuShow);

    HWND setupIds[] = {
        g_hSetupBox, g_hSetupLblName, g_hSetupEditName, g_hSetupLblLang,
        g_hSetupBtnRu, g_hSetupBtnUk, g_hSetupBtnEn,
        g_hSetupLblTheme, g_hSetupBtnYellow, g_hSetupBtnGreen, g_hSetupBtnOrange, g_hSetupBtnApply
    };
    for (HWND c : setupIds) if (c) ShowWindow(c, setupShow);

    if (mode == PAGE_SETUP) {
        g_setupLang = g_langMode;
        g_setupTheme = g_themeMode;
        SetWindowTextW(g_hSetupEditName, g_minerName.c_str());
    }
    if (mode == PAGE_MENU) RefreshAboutText();

    RECT rc{}; GetClientRect(hwnd, &rc);
    SendMessageW(hwnd, WM_SIZE, 0, MAKELPARAM(rc.right, rc.bottom));
    InvalidateRect(hwnd, nullptr, TRUE);
}

static void LayoutControls(HWND hwnd, int w, int h) {
    const int margin = 16, availW = std::max(320, w - margin * 2);
    const int bottomBarY = h - 50;

    int menuW = 96;
    int authorW = std::min(260, std::max(160, availW / 5));
    int statusW = std::max(140, availW - menuW - authorW - 16);
    MoveWindow(g_hBtnMenu, margin, bottomBarY, menuW, 26, TRUE);
    MoveWindow(g_hStatus, margin + menuW + 8, bottomBarY + 2, statusW, 22, TRUE);
    MoveWindow(g_hAuthor, margin + menuW + 8 + statusW + 8, bottomBarY + 2, authorW, 22, TRUE);

    if (g_pageMode == PAGE_SETUP) {
        int boxW = std::min(560, availW);
        int boxH = std::min(340, std::max(260, bottomBarY - 84));
        int x = (w - boxW) / 2;
        int y = std::max(64, (bottomBarY - boxH) / 2);

        MoveWindow(g_hSetupBox, x, y, boxW, boxH, TRUE);
        MoveWindow(g_hSetupLblName, x + 24, y + 36, boxW - 48, 22, TRUE);
        MoveWindow(g_hSetupEditName, x + 24, y + 62, boxW - 48, 30, TRUE);

        MoveWindow(g_hSetupLblLang, x + 24, y + 106, boxW - 48, 22, TRUE);
        int bw = (boxW - 68) / 3;
        MoveWindow(g_hSetupBtnRu, x + 24, y + 132, bw, 34, TRUE);
        MoveWindow(g_hSetupBtnUk, x + 34 + bw, y + 132, bw, 34, TRUE);
        MoveWindow(g_hSetupBtnEn, x + 44 + bw * 2, y + 132, bw, 34, TRUE);

        MoveWindow(g_hSetupLblTheme, x + 24, y + 180, boxW - 48, 22, TRUE);
        MoveWindow(g_hSetupBtnYellow, x + 24, y + 206, bw, 34, TRUE);
        MoveWindow(g_hSetupBtnGreen,  x + 34 + bw, y + 206, bw, 34, TRUE);
        MoveWindow(g_hSetupBtnOrange, x + 44 + bw * 2, y + 206, bw, 34, TRUE);

        MoveWindow(g_hSetupBtnApply, x + 24, y + boxH - 58, boxW - 48, 38, TRUE);
        return;
    }

    if (g_pageMode == PAGE_MENU) {
        int topY = 64, areaH = std::max(280, bottomBarY - topY - 12);
        int colGap = 14, colW = (availW - colGap * 2) / 3;
        int x0 = margin, x1 = x0 + colW + colGap, x2 = x1 + colW + colGap;

        MoveWindow(g_hMenuThemeBox, x0, topY, colW, areaH, TRUE);
        MoveWindow(g_hMenuBtnYellow, x0 + 18, topY + 42, colW - 36, 36, TRUE);
        MoveWindow(g_hMenuBtnGreen,  x0 + 18, topY + 88, colW - 36, 36, TRUE);
        MoveWindow(g_hMenuBtnOrange, x0 + 18, topY + 134, colW - 36, 36, TRUE);
        MoveWindow(g_hMenuChkAuto,   x0 + 18, topY + 186, colW - 36, 34, TRUE);

        MoveWindow(g_hMenuDocsBox,    x1, topY, colW, areaH, TRUE);
        MoveWindow(g_hMenuBtnLicense, x1 + 18, topY + 42, colW - 36, 42, TRUE);
        MoveWindow(g_hMenuBtnReadme,  x1 + 18, topY + 96, colW - 36, 38, TRUE);
        MoveWindow(g_hMenuBtnWizard,  x1 + 18, topY + 146, colW - 36, 38, TRUE);

        MoveWindow(g_hMenuAboutBox,    x2, topY, colW, areaH, TRUE);
        MoveWindow(g_hMenuAboutText,   x2 + 18, topY + 42, colW - 36, std::max(110, areaH - 150), TRUE);
        MoveWindow(g_hMenuContactText, x2 + 18, topY + areaH - 98, colW - 36, 42, TRUE);
        MoveWindow(g_hMenuBtnCopyMail, x2 + 18, topY + areaH - 52, colW - 36, 34, TRUE);
        return;
    }

    const int wFull = 136, wAdmin = 78, wStop = 74, wPause = 92, wScan = 124, wBrowse = 92, gapTop = 6;
    const int editW = std::max(140, availW - (wFull + wAdmin + wStop + wPause + wScan + wBrowse + gapTop * 6));
    int tx = margin;
    MoveWindow(g_hEditPath, tx, 62, editW, 28, TRUE); tx += editW + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_BROWSE), tx, 62, wBrowse, 28, TRUE); tx += wBrowse + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_SCAN), tx, 62, wScan, 28, TRUE); tx += wScan + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_PAUSE), tx, 62, wPause, 28, TRUE); tx += wPause + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_STOP), tx, 62, wStop, 28, TRUE); tx += wStop + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_ADMIN), tx, 62, wAdmin, 28, TRUE); tx += wAdmin + gapTop;
    MoveWindow(GetDlgItem(hwnd, IDC_BTN_FULLSCREEN), tx, 62, wFull, 28, TRUE);

    MoveWindow(g_hTab, margin, 98, availW, 28, TRUE);
    TabCtrl_SetItemSize(g_hTab, std::max(80, availW / 5 - 2), 24);

    int lblW = 74;
    MoveWindow(g_hLblSearch, margin, 134, lblW, 26, TRUE);
    int filterW = std::min(320, std::max(180, availW / 3));
    MoveWindow(g_hFilter, margin + lblW + 6, 134, filterW, 26, TRUE);
    MoveWindow(g_hChkExt, margin + lblW + filterW + 18, 134, 165, 26, TRUE);

    const struct { int id; int bw; } rowBtns[] = {
        { IDC_BTN_DETAILS, 95 }, { IDC_BTN_KILL, 108 }, { IDC_BTN_QUAR, 108 }, { IDC_BTN_RESTORE, 118 },
        { IDC_BTN_ALLOW, 128 }, { IDC_BTN_REFRESH, 98 }, { IDC_BTN_LIVE, 98 }, { IDC_BTN_FOLDER, 88 },
        { IDC_BTN_PROPS, 96 }, { IDC_BTN_HOSTS, 100 }, { IDC_BTN_EXPORT, 102 }
    };
    int yRow = 166, x = margin;
    for (const auto& b : rowBtns) {
        if (x > margin && x + b.bw > w - margin) { yRow += 34; x = margin; }
        MoveWindow(GetDlgItem(hwnd, b.id), x, yRow, b.bw, 28, TRUE);
        x += b.bw + 6;
    }

    int listTop = yRow + 36;
    MoveWindow(g_hList, margin, listTop, availW, std::max(120, bottomBarY - listTop - 8), TRUE);
}

static void SwitchTab(HWND hwnd, int tab, bool showTape) {
    SetPageMode(hwnd, PAGE_TABLE);
    g_activeTab = tab; g_sortCol = -1; g_sortAsc = true;
    TabCtrl_SetCurSel(g_hTab, tab); InvalidateRect(g_hTab, nullptr, TRUE);
    ShowWindow(g_hChkExt, (g_activeTab == TAB_NET) ? SW_SHOW : SW_HIDE);
    SetListColumns(tab);
    if (showTape) SetLoadingTape(hwnd, true, T(L"ЗАГРУЗКА ТАБЛИЦЫ...", L"ЗАВАНТАЖЕННЯ ТАБЛИЦІ...", L"LOADING TABLE..."));
    uint64_t gen = ++g_gen;
    if (tab == TAB_PROC) SpawnWorker(std::thread(LoadProcesses, hwnd, gen));
    else if (tab == TAB_NET) SpawnWorker(std::thread(LoadNetwork, hwnd, gen, g_extOnly));
    else if (tab == TAB_STARTUP) SpawnWorker(std::thread(LoadStartup, hwnd, gen));
    else if (tab == TAB_QUAR) SpawnWorker(std::thread(LoadQuarantine, hwnd, gen));
    else SetLoadingTape(hwnd, false);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_GETMINMAXINFO: { auto* mmi = reinterpret_cast<MINMAXINFO*>(lp); mmi->ptMinTrackSize.x = 1040; mmi->ptMinTrackSize.y = 560; return 0; }
    case WM_CREATE: {
        InitTheme(reinterpret_cast<LPCREATESTRUCTW>(lp)->hInstance);
        std::wstring ini = GetIniPath();
        wchar_t savedPath[MAX_PATH]{};
        GetPrivateProfileStringW(L"General", L"ScanPath", L"C:\\Users", savedPath, _countof(savedPath), ini.c_str());

        g_hEditPath = CreateWindowExW(0, L"EDIT", savedPath, WS_CHILD | ES_AUTOHSCROLL, 0, 0, 100, 28, hwnd, (HMENU)IDC_EDIT_PATH, nullptr, nullptr);
        const struct { int id; const wchar_t* text; } btns[] = {
            { IDC_BTN_BROWSE, L"FOLDER..." }, { IDC_BTN_SCAN, L"SCAN" }, { IDC_BTN_PAUSE, L"PAUSE" },
            { IDC_BTN_STOP, L"STOP" }, { IDC_BTN_ADMIN, L"ADMIN" }, { IDC_BTN_FULLSCREEN, L"FULLSCREEN" },
            { IDC_BTN_DETAILS, L"DETAILS" }, { IDC_BTN_KILL, L"KILL" }, { IDC_BTN_QUAR, L"QUARANTINE" },
            { IDC_BTN_RESTORE, L"RESTORE" }, { IDC_BTN_ALLOW, L"ALLOWLIST" }, { IDC_BTN_REFRESH, L"REFRESH" },
            { IDC_BTN_LIVE, L"LIVE" }, { IDC_BTN_FOLDER, L"FOLDER" }, { IDC_BTN_PROPS, L"PROPERTIES" },
            { IDC_BTN_HOSTS, L"HOSTS" }, { IDC_BTN_EXPORT, L"EXPORT" }
        };
        for (const auto& b : btns) CreateWindowW(L"BUTTON", b.text, WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 28, hwnd, (HMENU)(INT_PTR)b.id, nullptr, nullptr);

        g_hTab = CreateWindowW(WC_TABCONTROLW, L"", WS_CHILD | TCS_FIXEDWIDTH | TCS_OWNERDRAWFIXED, 0, 0, 600, 28, hwnd, (HMENU)IDC_TAB_MAIN, nullptr, nullptr);
        const wchar_t* tabs[] = { L"PROCESSES", L"NETWORK", L"STARTUP", L"SCANNER", L"QUARANTINE" };
        for (int i = 0; i < 5; ++i) { TCITEMW ti{ TCIF_TEXT }; ti.pszText = const_cast<LPWSTR>(tabs[i]); TabCtrl_InsertItem(g_hTab, i, &ti); }

        g_hLblSearch = CreateWindowExW(0, L"STATIC", L"SEARCH:", WS_CHILD, 0, 0, 74, 26, hwnd, (HMENU)IDC_LBL_SEARCH, nullptr, nullptr);
        g_hFilter = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 0, 0, 220, 26, hwnd, (HMENU)IDC_EDIT_FILTER, nullptr, nullptr);
        g_hChkExt = CreateWindowW(L"BUTTON", L"EXT", WS_CHILD | BS_OWNERDRAW, 0, 0, 165, 26, hwnd, (HMENU)IDC_CHK_EXT, nullptr, nullptr);

        g_hList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHAREIMAGELISTS, 0, 0, 800, 400, hwnd, (HMENU)IDC_LIST_MAIN, nullptr, nullptr);
        ListView_SetExtendedListViewStyle(g_hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
        ListView_SetImageList(g_hList, g_hImgSmall, LVSIL_SMALL);
        ListView_SetBkColor(g_hList, CLR_PANEL); ListView_SetTextBkColor(g_hList, CLR_PANEL); ListView_SetTextColor(g_hList, g_clrText);
        SetListColumns(TAB_PROC);

        g_hSetupBox       = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_GROUPBOX, 0, 0, 100, 100, hwnd, (HMENU)IDC_SETUP_BOX, nullptr, nullptr);
        g_hSetupLblName   = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 100, 22, hwnd, (HMENU)IDC_SETUP_LBL_NAME, nullptr, nullptr);
        g_hSetupEditName  = CreateWindowExW(0, L"EDIT", g_minerName.c_str(), WS_CHILD | ES_AUTOHSCROLL, 0, 0, 100, 30, hwnd, (HMENU)IDC_SETUP_EDIT_NAME, nullptr, nullptr);
        g_hSetupLblLang   = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 100, 22, hwnd, (HMENU)IDC_SETUP_LBL_LANG, nullptr, nullptr);
        g_hSetupBtnRu     = CreateWindowW(L"BUTTON", L"РУССКИЙ", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 34, hwnd, (HMENU)IDC_SETUP_BTN_RU, nullptr, nullptr);
        g_hSetupBtnUk     = CreateWindowW(L"BUTTON", L"УКРАЇНСЬКА", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 34, hwnd, (HMENU)IDC_SETUP_BTN_UK, nullptr, nullptr);
        g_hSetupBtnEn     = CreateWindowW(L"BUTTON", L"ENGLISH", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 34, hwnd, (HMENU)IDC_SETUP_BTN_EN, nullptr, nullptr);
        g_hSetupLblTheme  = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 100, 22, hwnd, (HMENU)IDC_SETUP_LBL_THEME, nullptr, nullptr);
        g_hSetupBtnYellow = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 34, hwnd, (HMENU)IDC_SETUP_BTN_YELLOW, nullptr, nullptr);
        g_hSetupBtnGreen  = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 34, hwnd, (HMENU)IDC_SETUP_BTN_GREEN, nullptr, nullptr);
        g_hSetupBtnOrange = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 34, hwnd, (HMENU)IDC_SETUP_BTN_ORANGE, nullptr, nullptr);
        g_hSetupBtnApply  = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 38, hwnd, (HMENU)IDC_SETUP_BTN_APPLY, nullptr, nullptr);

        g_hMenuThemeBox  = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_GROUPBOX, 0, 0, 100, 100, hwnd, (HMENU)IDC_MENU_BOX_THEME, nullptr, nullptr);
        g_hMenuBtnYellow = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 36, hwnd, (HMENU)IDC_MENU_BTN_YELLOW, nullptr, nullptr);
        g_hMenuBtnGreen  = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 36, hwnd, (HMENU)IDC_MENU_BTN_GREEN, nullptr, nullptr);
        g_hMenuBtnOrange = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 36, hwnd, (HMENU)IDC_MENU_BTN_ORANGE, nullptr, nullptr);
        g_hMenuChkAuto   = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 34, hwnd, (HMENU)IDC_MENU_CHK_AUTO, nullptr, nullptr);

        g_hMenuDocsBox    = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_GROUPBOX, 0, 0, 100, 100, hwnd, (HMENU)IDC_MENU_BOX_DOCS, nullptr, nullptr);
        g_hMenuBtnLicense = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 42, hwnd, (HMENU)IDC_MENU_BTN_LICENSE, nullptr, nullptr);
        g_hMenuBtnReadme  = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 38, hwnd, (HMENU)IDC_MENU_BTN_README, nullptr, nullptr);
        g_hMenuBtnWizard  = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 38, hwnd, (HMENU)IDC_MENU_BTN_WIZARD, nullptr, nullptr);

        g_hMenuAboutBox    = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_GROUPBOX, 0, 0, 100, 100, hwnd, (HMENU)IDC_MENU_BOX_ABOUT, nullptr, nullptr);
        g_hMenuAboutText   = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_MULTILINE | ES_READONLY, 0, 0, 100, 100, hwnd, (HMENU)IDC_MENU_TEXT_ABOUT, nullptr, nullptr);
        g_hMenuContactText = CreateWindowExW(0, L"STATIC", L"", WS_CHILD, 0, 0, 100, 40, hwnd, (HMENU)IDC_MENU_TEXT_CONTACT, nullptr, nullptr);
        g_hMenuBtnCopyMail = CreateWindowW(L"BUTTON", L"", WS_CHILD | BS_OWNERDRAW, 0, 0, 100, 34, hwnd, (HMENU)IDC_MENU_BTN_COPY_MAIL, nullptr, nullptr);

        g_hBtnMenu = CreateWindowW(L"BUTTON", L"MENU", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 96, 26, hwnd, (HMENU)IDC_BTN_MENU, nullptr, nullptr);
        g_hStatus = CreateWindowW(L"STATIC", (L"[" + AuthTag() + L"] SchadgeInspector // " + g_fontTag).c_str(), WS_CHILD | WS_VISIBLE, 0, 0, 800, 22, hwnd, (HMENU)IDC_STATUS, nullptr, nullptr);
        g_hAuthor = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_RIGHT, 0, 0, 260, 22, hwnd, (HMENU)IDC_AUTHOR, nullptr, nullptr);

        ApplyWarfaceToAll(hwnd);
        ApplyLanguageUI(hwnd);
        SetPageMode(hwnd, g_firstRunDone ? PAGE_TABLE : PAGE_SETUP);

        int l = GetPrivateProfileIntW(L"Window", L"Left", CW_USEDEFAULT, ini.c_str());
        int t = GetPrivateProfileIntW(L"Window", L"Top", CW_USEDEFAULT, ini.c_str());
        int r = GetPrivateProfileIntW(L"Window", L"Right", 0, ini.c_str());
        int b = GetPrivateProfileIntW(L"Window", L"Bottom", 0, ini.c_str());
        if (l != CW_USEDEFAULT && r > l && b > t) {
            SetWindowPos(hwnd, nullptr, l, t, r - l, b - t, SWP_NOZORDER | SWP_NOACTIVATE);
        }

        if (g_firstRunDone) SetTimer(hwnd, 1, 50, nullptr);
        return 0;
    }
    case WM_TIMER:
        if (wp == 1) {
            KillTimer(hwnd, 1);
            SwitchTab(hwnd, TAB_PROC, true);
        } else if (wp == 2) {
            RECT rc{}; GetClientRect(hwnd, &rc);
            int tapeH = 68, tapeY = (rc.bottom - tapeH) / 2;
            RECT tapeRect{ 0, tapeY, rc.right, tapeY + tapeH };
            g_tapeOffset = (g_tapeOffset + 3) % 240;
            InvalidateRect(hwnd, &tapeRect, FALSE);
        } else if (wp == 3) {
            if (g_pageMode == PAGE_TABLE && !g_running.load()) {
                if (g_activeTab == TAB_PROC) SpawnWorker(std::thread(LoadProcesses, hwnd, ++g_gen));
                else if (g_activeTab == TAB_NET) SpawnWorker(std::thread(LoadNetwork, hwnd, ++g_gen, g_extOnly));
            }
        }
        return 0;
    case WM_FONTCHANGE: ApplyWarfaceToAll(hwnd); InvalidateRect(hwnd, nullptr, TRUE); return 0;
    case WM_KEYDOWN:
        if (wp == VK_F11) ToggleFullscreen(hwnd);
        else if (wp == VK_ESCAPE && g_pageMode == PAGE_MENU && g_firstRunDone) SetPageMode(hwnd, PAGE_TABLE);
        else if (wp == VK_ESCAPE && g_fullscreen) ToggleFullscreen(hwnd, true);
        else if (wp == VK_RETURN && GetFocus() == g_hList) ShowDetailsDialog(hwnd);
        return 0;
    case WM_SIZE: LayoutControls(hwnd, LOWORD(lp), HIWORD(lp)); InvalidateRect(hwnd, nullptr, FALSE); return 0;
    case WM_CTLCOLOREDIT: SetBkColor((HDC)wp, CLR_PANEL); SetTextColor((HDC)wp, ActiveAccentColor()); return (LRESULT)g_brPanel;
    case WM_CTLCOLORSTATIC: SetBkColor((HDC)wp, CLR_BLACK); SetTextColor((HDC)wp, ActiveAccentColor()); return (LRESULT)g_brBlack;
    case WM_CTLCOLORBTN: SetBkColor((HDC)wp, CLR_BLACK); SetTextColor((HDC)wp, ActiveAccentColor()); return (LRESULT)g_brBlack;

    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        COLORREF accent = ActiveAccentColor(), accentHi = ActiveAccentHiColor();
        if (dis->CtlType == ODT_TAB) {
            int idx = (int)dis->itemID; bool selected = (idx == TabCtrl_GetCurSel(g_hTab));
            HBRUSH br = CreateSolidBrush(selected ? accentHi : accent); FillRect(dis->hDC, &dis->rcItem, br); DeleteObject(br);
            HPEN pen = CreatePen(PS_SOLID, selected ? 2 : 1, CLR_BLACK); HPEN oldPen = (HPEN)SelectObject(dis->hDC, pen);
            HBRUSH oldBr = (HBRUSH)SelectObject(dis->hDC, GetStockObject(NULL_BRUSH));
            Rectangle(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom);
            SelectObject(dis->hDC, oldBr); SelectObject(dis->hDC, oldPen); DeleteObject(pen);
            wchar_t text[128]{}; TCITEMW ti{ TCIF_TEXT }; ti.pszText = text; ti.cchTextMax = _countof(text); TabCtrl_GetItem(g_hTab, idx, &ti);
            SetBkMode(dis->hDC, TRANSPARENT); SetTextColor(dis->hDC, CLR_BLACK);
            HFONT oldF = (HFONT)SelectObject(dis->hDC, g_hFontUI); DrawTextW(dis->hDC, text, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(dis->hDC, oldF);
            return TRUE;
        }
        if (dis->CtlType != ODT_BUTTON) break;
        bool danger = (dis->CtlID == IDC_BTN_STOP || dis->CtlID == IDC_BTN_KILL || dis->CtlID == IDC_BTN_QUAR);
        bool activeToggle = (dis->CtlID == IDC_CHK_EXT && g_extOnly) || (dis->CtlID == IDC_BTN_PAUSE && g_paused)
            || (dis->CtlID == IDC_BTN_LIVE && g_realtimeMode)
            || (dis->CtlID == IDC_BTN_MENU && g_pageMode == PAGE_MENU)
            || (dis->CtlID == IDC_SETUP_BTN_RU && g_setupLang == LANG_RU)
            || (dis->CtlID == IDC_SETUP_BTN_UK && g_setupLang == LANG_UK)
            || (dis->CtlID == IDC_SETUP_BTN_EN && g_setupLang == LANG_EN)
            || (dis->CtlID == IDC_SETUP_BTN_YELLOW && g_setupTheme == THEME_YELLOW)
            || (dis->CtlID == IDC_SETUP_BTN_GREEN && g_setupTheme == THEME_GREEN)
            || (dis->CtlID == IDC_SETUP_BTN_ORANGE && g_setupTheme == THEME_ORANGE)
            || (dis->CtlID == IDC_SETUP_BTN_APPLY)
            || (dis->CtlID == IDC_MENU_BTN_YELLOW && g_themeMode == THEME_YELLOW) || (dis->CtlID == IDC_MENU_BTN_GREEN && g_themeMode == THEME_GREEN)
            || (dis->CtlID == IDC_MENU_BTN_ORANGE && g_themeMode == THEME_ORANGE) || (dis->CtlID == IDC_MENU_CHK_AUTO && g_autoThreatTheme);
        COLORREF bg = (dis->itemState & ODS_SELECTED) ? CLR_PANEL_HI : (activeToggle ? CLR_PANEL_HI : CLR_BLACK);
        COLORREF fg = danger ? CLR_RED : accent;
        HBRUSH br = CreateSolidBrush(bg); FillRect(dis->hDC, &dis->rcItem, br); DeleteObject(br);
        HPEN pen = CreatePen(PS_SOLID, activeToggle ? 3 : 2, fg); HPEN oldPen = (HPEN)SelectObject(dis->hDC, pen);
        HBRUSH oldBr = (HBRUSH)SelectObject(dis->hDC, g_brBlack);
        Rectangle(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom);
        SelectObject(dis->hDC, oldBr); SelectObject(dis->hDC, oldPen); DeleteObject(pen);
        wchar_t text[128]{}; GetWindowTextW(dis->hwndItem, text, _countof(text));
        std::wstring label = text;
        if (dis->CtlID == IDC_MENU_CHK_AUTO) label = (g_autoThreatTheme ? L"[X] " : L"[ ] ") + label;
        SetBkMode(dis->hDC, TRANSPARENT); SetTextColor(dis->hDC, fg);
        HFONT oldF = (HFONT)SelectObject(dis->hDC, g_hFontUI); DrawTextW(dis->hDC, label.c_str(), -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(dis->hDC, oldF);
        return TRUE;
    }

    case WM_NOTIFY: {
        auto* nm = reinterpret_cast<NMHDR*>(lp);
        if (nm->idFrom == IDC_TAB_MAIN && nm->code == TCN_SELCHANGE) { SwitchTab(hwnd, TabCtrl_GetCurSel(g_hTab), true); return 0; }
        if (nm->hwndFrom == ListView_GetHeader(g_hList) && nm->code == HDN_ITEMCLICK) {
            auto* hdn = reinterpret_cast<NMHEADERW*>(lp);
            if (g_sortCol == hdn->iItem) g_sortAsc = !g_sortAsc; else { g_sortCol = hdn->iItem; g_sortAsc = true; }
            RebuildListView(); return 0;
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
                if (wcsncmp(c0, L"Высокий", 7) == 0 || wcsncmp(c0, L"Високий", 7) == 0 || _wcsnicmp(c0, L"HIGH", 4) == 0
                    || wcsncmp(c2, L"Подозрительный путь", 19) == 0 || wcsncmp(c2, L"Підозрілий шлях", 15) == 0 || _wcsnicmp(c2, L"Suspicious path", 15) == 0
                    || wcsncmp(c3, L"Высокий", 7) == 0 || wcsncmp(c3, L"Високий", 7) == 0 || _wcsnicmp(c3, L"HIGH", 4) == 0) cd->clrText = CLR_RED;
                else if (wcsncmp(c0, L"Карантин", 8) == 0 || _wcsnicmp(c0, L"QUARANTINE", 10) == 0
                    || wcsncmp(c0, L"Средний", 7) == 0 || wcsncmp(c0, L"Середній", 8) == 0 || _wcsnicmp(c0, L"MEDIUM", 6) == 0
                    || wcsncmp(c2, L"Средний", 7) == 0 || wcsncmp(c2, L"Середній", 8) == 0
                    || wcsncmp(c2, L"App", 3) == 0 || wcsncmp(c2, L"Приложение", 10) == 0 || wcsncmp(c2, L"Програма", 8) == 0) cd->clrText = ActiveAccentColor();
                else cd->clrText = g_clrMuted;
                return CDRF_NEWFONT;
            }
        }
        if (nm->hwndFrom == g_hList && nm->code == NM_DBLCLK) { ShowDetailsDialog(hwnd); return 0; }
        if (nm->hwndFrom == g_hList && nm->code == NM_RCLICK) {
            POINT pt; GetCursorPos(&pt); HMENU hMenu = CreatePopupMenu();
            AppendMenuW(hMenu, MF_STRING, IDM_DETAILS, T(L"Детали", L"Деталі", L"Details"));
            if (g_activeTab == TAB_PROC) {
                AppendMenuW(hMenu, MF_STRING, IDM_KILL_PROC, T(L"Завершить", L"Завершити", L"Kill"));
                AppendMenuW(hMenu, MF_STRING, IDM_KILL_TREE, T(L"Завершить ветку", L"Завершити гілку", L"Kill Tree"));
                AppendMenuW(hMenu, MF_STRING, IDM_OPEN_FOLDER, T(L"Открыть папку", L"Відкрити теку", L"Folder"));
            } else if (g_activeTab == TAB_SCAN) {
                AppendMenuW(hMenu, MF_STRING, IDM_QUAR, T(L"В карантин", L"У карантин", L"Quarantine"));
                AppendMenuW(hMenu, MF_STRING, IDM_ADD_ALLOW, T(L"В белый список", L"У білий список", L"Allowlist"));
            } else if (g_activeTab == TAB_STARTUP) {
                AppendMenuW(hMenu, MF_STRING, IDM_DEL_STARTUP, T(L"Удалить из реестра", L"Видалити з реєстру", L"Delete Reg"));
                AppendMenuW(hMenu, MF_STRING, IDM_STOP_SERVICE, T(L"Остановить службу", L"Зупинити службу", L"Stop Service"));
            } else if (g_activeTab == TAB_QUAR) {
                AppendMenuW(hMenu, MF_STRING, IDM_RESTORE, T(L"Восстановить", L"Відновити", L"Restore"));
                AppendMenuW(hMenu, MF_STRING, IDM_DELETE_QUAR, T(L"Удалить", L"Видалити", L"Delete"));
            }
            TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr); DestroyMenu(hMenu);
            return 0;
        }
        break;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps; HDC hdc = BeginPaint(hwnd, &ps); RECT rc; GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, g_brBlack); DrawHazardStripe(hdc, 0, 0, rc.right, 10); DrawHazardStripe(hdc, 0, std::max<LONG>(14L, rc.bottom - 10), rc.right, 10);
        SetBkMode(hdc, TRANSPARENT); SetTextColor(hdc, ActiveAccentColor());
        HFONT oldF = (HFONT)SelectObject(hdc, g_hFontTitle);
        const wchar_t* title = (g_pageMode == PAGE_SETUP) ? T(L"SchadgeInspector // СЕТАП", L"SchadgeInspector // СЕТАП", L"SchadgeInspector // SETUP")
            : (g_pageMode == PAGE_MENU) ? T(L"SchadgeInspector // МЕНЮ", L"SchadgeInspector // МЕНЮ", L"SchadgeInspector // MENU")
            : L"SchadgeInspector //";
        SIZE textSz{}; GetTextExtentPoint32W(hdc, title, (int)wcslen(title), &textSz);
        TextOutW(hdc, 16, 20, title, (int)wcslen(title)); SelectObject(hdc, oldF);
        if (g_hHeaderIcon) DrawIconEx(hdc, 16 + textSz.cx + 8, 20 + (textSz.cy - 28) / 2, g_hHeaderIcon, 28, 28, 0, g_brBlack, DI_NORMAL);
        DrawLoadingTapeOverlay(hdc, rc);
        EndPaint(hwnd, &ps); return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_SETUP_BTN_RU) { g_setupLang = LANG_RU; g_langMode = LANG_RU; ApplyLanguageUI(hwnd); return 0; }
        if (id == IDC_SETUP_BTN_UK) { g_setupLang = LANG_UK; g_langMode = LANG_UK; ApplyLanguageUI(hwnd); return 0; }
        if (id == IDC_SETUP_BTN_EN) { g_setupLang = LANG_EN; g_langMode = LANG_EN; ApplyLanguageUI(hwnd); return 0; }
        if (id == IDC_SETUP_BTN_YELLOW) { g_setupTheme = THEME_YELLOW; ApplyColorTheme(hwnd, THEME_YELLOW, false); return 0; }
        if (id == IDC_SETUP_BTN_GREEN)  { g_setupTheme = THEME_GREEN;  ApplyColorTheme(hwnd, THEME_GREEN, false); return 0; }
        if (id == IDC_SETUP_BTN_ORANGE) { g_setupTheme = THEME_ORANGE; ApplyColorTheme(hwnd, THEME_ORANGE, false); return 0; }
        if (id == IDC_SETUP_BTN_APPLY) {
            wchar_t buf[128]{};
            GetWindowTextW(g_hSetupEditName, buf, _countof(buf));
            std::wstring trimmed = Trim(buf);
            g_minerName = trimmed.empty() ? L"Miner" : trimmed;
            g_langMode = g_setupLang;
            g_firstRunDone = true;
            ApplyLanguageUI(hwnd);
            ApplyColorTheme(hwnd, g_setupTheme, true);
            SwitchTab(hwnd, TAB_PROC, true);
            return 0;
        }

        if (id == IDC_EDIT_FILTER && HIWORD(wp) == EN_CHANGE) { wchar_t buf[256]{}; GetWindowTextW(g_hFilter, buf, _countof(buf)); g_filterText = buf; RebuildListView(); return 0; }
        if (id == IDC_CHK_EXT) { g_extOnly = !g_extOnly; InvalidateRect(g_hChkExt, nullptr, TRUE); if (g_activeTab == TAB_NET) { SetLoadingTape(hwnd, true, T(L"ЗАГРУЗКА СЕТИ...", L"ЗАВАНТАЖЕННЯ МЕРЕЖІ...", L"LOADING NETWORK...")); SpawnWorker(std::thread(LoadNetwork, hwnd, ++g_gen, g_extOnly)); } return 0; }
        if (id == IDC_BTN_MENU) {
            if (!g_firstRunDone) { SetPageMode(hwnd, PAGE_SETUP); return 0; }
            SetPageMode(hwnd, (g_pageMode == PAGE_MENU) ? PAGE_TABLE : PAGE_MENU);
            return 0;
        }
        if (id == IDC_MENU_BTN_YELLOW) { ApplyColorTheme(hwnd, THEME_YELLOW); return 0; }
        if (id == IDC_MENU_BTN_GREEN)  { ApplyColorTheme(hwnd, THEME_GREEN); return 0; }
        if (id == IDC_MENU_BTN_ORANGE) { ApplyColorTheme(hwnd, THEME_ORANGE); return 0; }
        if (id == IDC_MENU_CHK_AUTO) { g_autoThreatTheme = !g_autoThreatTheme; ApplyColorTheme(hwnd, g_themeMode); return 0; }
        if (id == IDC_MENU_BTN_LICENSE) { OpenLicenseFile(hwnd); return 0; }
        if (id == IDC_MENU_BTN_README)  { OpenReadmeFile(hwnd); return 0; }
        if (id == IDC_MENU_BTN_WIZARD)  { SetPageMode(hwnd, PAGE_SETUP); return 0; }
        if (id == IDC_MENU_BTN_COPY_MAIL) { CopyToClipboard(hwnd, L"axelltseymet@gmail.com"); SetWindowTextW(g_hStatus, L"axelltseymet@gmail.com"); return 0; }

        if (id == IDC_BTN_BROWSE) {
            BROWSEINFOW bi{}; bi.hwndOwner = hwnd; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            if (PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi)) { wchar_t p[MAX_PATH]{}; if (SHGetPathFromIDListW(pidl, p)) { SetWindowTextW(g_hEditPath, p); SaveSettings(hwnd); } CoTaskMemFree(pidl); }
        } else if (id == IDC_BTN_SCAN) {
            if (g_running) break; SetThreatState(hwnd, false); g_activeTab = TAB_SCAN; TabCtrl_SetCurSel(g_hTab, TAB_SCAN);
            SetListColumns(TAB_SCAN); ListView_DeleteAllItems(g_hList); { std::lock_guard<std::mutex> lk(g_mtx); g_rows.clear(); }
            SetLoadingTape(hwnd, true, T(L"СКАНИРОВАНИЕ ФАЙЛОВ...", L"СКАНУВАННЯ ФАЙЛІВ...", L"SCANNING FILES..."));
            uint64_t gen = ++g_gen; wchar_t p[MAX_PATH]{}; GetWindowTextW(g_hEditPath, p, _countof(p)); SaveSettings(hwnd);
            SpawnWorker(std::thread(ScanWorker, hwnd, gen, std::wstring(p)));
        } else if (id == IDC_BTN_PAUSE) { if (g_running) { g_paused = !g_paused; InvalidateRect(GetDlgItem(hwnd, IDC_BTN_PAUSE), nullptr, TRUE); } }
        else if (id == IDC_BTN_STOP) { g_stop = true; g_paused = false; g_running = false; SetLoadingTape(hwnd, false); }
        else if (id == IDC_BTN_ADMIN) RelaunchAsAdmin(hwnd);
        else if (id == IDC_BTN_FULLSCREEN) ToggleFullscreen(hwnd);
        else if (id == IDC_BTN_DETAILS || id == IDM_DETAILS) ShowDetailsDialog(hwnd);
        else if (id == IDC_BTN_KILL) KillSelectedProcess(hwnd, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
        else if (id == IDC_BTN_QUAR) QuarantineSelected(hwnd);
        else if (id == IDC_BTN_RESTORE) RestoreQuarantineRow(hwnd, ListView_GetNextItem(g_hList, -1, LVNI_SELECTED));
        else if (id == IDC_BTN_ALLOW) AddSelectedToAllowlist();
        else if (id == IDC_BTN_REFRESH) SwitchTab(hwnd, g_activeTab, true);
        else if (id == IDC_BTN_LIVE) {
            g_realtimeMode = !g_realtimeMode;
            if (g_realtimeMode) SetTimer(hwnd, 3, 2000, nullptr);
            else KillTimer(hwnd, 3);
            InvalidateRect(GetDlgItem(hwnd, IDC_BTN_LIVE), nullptr, TRUE);
        }
        else if (id == IDC_BTN_FOLDER) OpenSelectedFolder();
        else if (id == IDC_BTN_PROPS) OpenSelectedProperties(hwnd);
        else if (id == IDC_BTN_HOSTS) CheckHostsPopup(hwnd);
        else if (id == IDC_BTN_EXPORT) ExportReport();
        else if (id == IDM_KILL_PROC) KillSelectedProcess(hwnd, false);
        else if (id == IDM_KILL_TREE) KillSelectedProcess(hwnd, true);
        else if (id == IDM_QUAR) QuarantineSelected(hwnd);
        else if (id == IDM_ADD_ALLOW) AddSelectedToAllowlist();
        else if (id == IDM_DEL_STARTUP) DeleteSelectedStartup(hwnd);
        else if (id == IDM_STOP_SERVICE) StopSelectedService(hwnd);
        else if (id == IDM_OPEN_FOLDER) OpenSelectedFolder();
        else if (id == IDM_COPY_COL1) CopySelectedText(1);
        else if (id == IDM_COPY_COL3) CopySelectedText(3);
        else if (id == IDM_RESTORE) RestoreQuarantineRow(hwnd, ListView_GetNextItem(g_hList, -1, LVNI_SELECTED));
        else if (id == IDM_DELETE_QUAR) DeleteQuarantineRow(hwnd, ListView_GetNextItem(g_hList, -1, LVNI_SELECTED));
        return 0;
    }

    case WM_APP_BATCH: {
        auto* p = reinterpret_cast<BatchPayload*>(lp); if (!p) return 0;
        if (p->gen == g_gen.load() && p->tab == g_activeTab) {
            if (p->done) SetLoadingTape(hwnd, false);
            if (p->tab == TAB_SCAN) for (const auto& r : p->rows) if (r.c0 == L"Высокий" || r.c0 == L"Високий" || r.c0 == L"High") { SetThreatState(hwnd, true); break; }
            if (p->clearFirst) { { std::lock_guard<std::mutex> lk(g_mtx); g_rows = std::move(p->rows); } RebuildListView(); }
            else if (!p->rows.empty()) {
                { std::lock_guard<std::mutex> lk(g_mtx); g_rows.insert(g_rows.end(), p->rows.begin(), p->rows.end()); }
                std::wstring needle = ToLower(Trim(g_filterText));
                SendMessageW(g_hList, WM_SETREDRAW, FALSE, 0);
                for (const auto& r : p->rows) {
                    if (!needle.empty() && ToLower(r.c0 + L" " + r.c1 + L" " + r.c2 + L" " + r.c3 + L" " + r.meta).find(needle) == std::wstring::npos) continue;
                    int idx = ListView_GetItemCount(g_hList); LVITEMW item{ LVIF_TEXT | LVIF_IMAGE }; item.iItem = idx; item.pszText = const_cast<LPWSTR>(r.c0.c_str()); item.iImage = GetFileIconIndex(r.iconPath, r.fallbackIcon);
                    ListView_InsertItem(g_hList, &item); ListView_SetItemText(g_hList, idx, 1, const_cast<LPWSTR>(r.c1.c_str())); ListView_SetItemText(g_hList, idx, 2, const_cast<LPWSTR>(r.c2.c_str())); ListView_SetItemText(g_hList, idx, 3, const_cast<LPWSTR>(r.c3.c_str()));
                }
                SendMessageW(g_hList, WM_SETREDRAW, TRUE, 0); InvalidateRect(g_hList, nullptr, TRUE);
            }
        }
        delete p; return 0;
    }
    case WM_APP_STATUS: { auto* s = reinterpret_cast<std::wstring*>(lp); if (s) { SetWindowTextW(g_hStatus, s->c_str()); delete s; } return 0; }
    case WM_APP_DONE: g_running = false; g_paused = false; SetLoadingTape(hwnd, false); InvalidateRect(GetDlgItem(hwnd, IDC_BTN_PAUSE), nullptr, TRUE); InvalidateRect(g_hList, nullptr, TRUE); return 0;
    case WM_DESTROY: KillTimer(hwnd, 1); KillTimer(hwnd, 2); KillTimer(hwnd, 3); SaveSettings(hwnd); g_closing = true; g_stop = true; g_paused = false; g_gen++; CleanupTheme(); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES }; InitCommonControlsEx(&icc);
    WNDCLASSEXW wc{}; wc.cbSize = sizeof(wc); wc.lpfnWndProc = WndProc; wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(101)); wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(CLR_BLACK); wc.lpszClassName = L"SchadgeInspectorWindow"; RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"SchadgeInspector", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720, nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, nCmdShow); UpdateWindow(hwnd);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (g_hDetails && IsWindow(g_hDetails) && IsDialogMessageW(g_hDetails, &msg)) continue;
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}

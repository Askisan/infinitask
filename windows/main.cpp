// InfiniTask 2.0 (безкінечні задачі) — утиліта-нагадувалка для Windows. Чистий Win32 + GDI+, один exe без залежностей.
#ifndef UNICODE
#define UNICODE
#endif
#define NOMINMAX
#define _WIN32_WINNT 0x0601
#define _WIN32_IE 0x0600
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <dwmapi.h>
#include <algorithm>
#include <vector>
#include <string>
#include <cstdio>
#include <cwchar>
using std::min; using std::max;
#include <gdiplus.h>
#include "resource.h"
using namespace Gdiplus;

#define APP_CLASS L"InfiniTaskMainWnd"
#define APP_NAME  L"InfiniTask"
#define RUN_KEY   L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
#define RUN_VALUE L"InfiniTask"
#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_SHOW (WM_APP + 2)

// ============================================================ дані
enum { T_ONCE, T_DAILY, T_WEEKLY, T_MONTHLY, T_YEARLY, T_COUNT };
struct Sub { std::wstring text; int doneOcc = 0; };
struct Task {
    int id = 0, type = T_ONCE, param = 0, due = 0, lastDone = 0, created = 0, tFrom = -1, tTo = -1;
    std::wstring text; std::vector<Sub> subs;
};
static std::vector<Task> g_tasks; static int g_nextId = 1;
struct Undo { bool active = false, removed = false; Task copy; } g_undo;

static const wchar_t *DOW_S[7] = { L"пн", L"вт", L"ср", L"чт", L"пт", L"сб", L"нд" };
static const wchar_t *DOW_C[7] = { L"Пн", L"Вт", L"Ср", L"Чт", L"Пт", L"Сб", L"Нд" };
static const wchar_t *DOW_F[7] = { L"Понеділок", L"Вівторок", L"Середа", L"Четвер", L"П'ятниця", L"Субота", L"Неділя" };
static const wchar_t *MON_G[12] = { L"січня", L"лютого", L"березня", L"квітня", L"травня", L"червня", L"липня", L"серпня", L"вересня", L"жовтня", L"листопада", L"грудня" };
static const int REMIND_MIN[] = { 0, 5, 15, 30, 60, 120 };
static const wchar_t *REMIND_TXT[] = { L"Вимк", L"5 хв", L"15 хв", L"30 хв", L"1 год", L"2 год" };
#define REMIND_N 6

// налаштування
static int g_remindIdx = 3, g_popup = 1, g_topmost = 0, g_theme = 2 /*0 світла 1 темна 2 системна*/, g_opacity = 100, g_widget = 0;
static RECT g_rc[2] = { { 0, 0, 0, 0 }, { 0, 0, 0, 0 } };   // [0] звичайне вікно, [1] віджет
static wchar_t g_dataPath[MAX_PATH];

// ============================================================ дати
static int DaysFromCivil(int y, int m, int d) {
    y -= m <= 2; int era = (y >= 0 ? y : y - 399) / 400; int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static void CivilFromDays(int z, int *py, int *pm, int *pd) {
    z += 719468; int era = (z >= 0 ? z : z - 146096) / 146097; int doe = z - era * 146097;
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; int y = yoe + era * 400;
    int doy = doe - (365 * yoe + yoe / 4 - yoe / 100); int mp = (5 * doy + 2) / 153;
    int d = doy - (153 * mp + 2) / 5 + 1; int m = mp + (mp < 10 ? 3 : -9);
    *py = y + (m <= 2); *pm = m; *pd = d;
}
static int Dow(int z) { return ((z % 7) + 7 + 3) % 7; }
static int DaysInMonth(int y, int m) {
    static const int t[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
    return t[m - 1];
}
static int g_today, g_nowMin;
static void UpdateNow() { SYSTEMTIME st; GetLocalTime(&st); g_today = DaysFromCivil(st.wYear, st.wMonth, st.wDay); g_nowMin = st.wHour * 60 + st.wMinute; }

static int PrevOcc(const Task &t, int day) {
    int y, m, d; CivilFromDays(day, &y, &m, &d);
    switch (t.type) {
    case T_DAILY: return day;
    case T_WEEKLY: { int mask = t.param & 127; if (!mask) mask = 127;
        for (int i = 0; i < 7; i++) if ((mask >> Dow(day - i)) & 1) return day - i; return day; }
    case T_MONTHLY: {
        int dd = min(t.param, DaysInMonth(y, m)); int occ = DaysFromCivil(y, m, dd);
        if (occ > day) { if (--m < 1) { m = 12; y--; } dd = min(t.param, DaysInMonth(y, m)); occ = DaysFromCivil(y, m, dd); }
        return occ; }
    case T_YEARLY: {
        int mm = t.param / 100, pd = t.param % 100; if (mm < 1 || mm > 12) mm = 1;
        int occ = DaysFromCivil(y, mm, min(pd, DaysInMonth(y, mm)));
        if (occ > day) { y--; occ = DaysFromCivil(y, mm, min(pd, DaysInMonth(y, mm))); }
        return occ; }
    }
    return day;
}
static int NextOcc(const Task &t, int day) { for (int z = day + 1; z < day + 800; z++) if (PrevOcc(t, z) == z) return z; return day; }
static int Occ(const Task &t) { return t.type == T_ONCE ? 1 : PrevOcc(t, g_today); }
static bool IsActive(const Task &t) { return t.type == T_ONCE || t.lastDone < PrevOcc(t, g_today); }
static bool SubDone(const Task &t, const Sub &s) { return s.doneOcc && s.doneOcc == Occ(t); }
static int SubsDone(const Task &t) { int n = 0; for (auto &s : t.subs) n += SubDone(t, s); return n; }

enum { ST_OVERDUE, ST_NOW, ST_TODAY, ST_LATER, ST_NODATE };
static int TaskDay(const Task &t) {   // день, до якого "прив'язана" активна задача
    if (t.type != T_ONCE) return PrevOcc(t, g_today);
    if (t.due) return t.due;
    return (t.tFrom >= 0 || t.tTo >= 0) ? g_today : 0;
}
static int TStatus(const Task &t) {
    int day = TaskDay(t);
    if (!day) return ST_NODATE;
    if (day < g_today) return ST_OVERDUE;
    if (day > g_today) return ST_LATER;
    if (t.tTo >= 0 && g_nowMin >= t.tTo) return ST_OVERDUE;
    if (t.tFrom >= 0 && g_nowMin >= t.tFrom) return ST_NOW;
    return ST_TODAY;
}
static std::wstring Fmt(const wchar_t *f, ...) { wchar_t b[1024]; va_list a; va_start(a, f); vswprintf(b, 1024, f, a); va_end(a); return b; }
static std::wstring DateShort(int z) { int y, m, d; CivilFromDays(z, &y, &m, &d); return Fmt(L"%ls, %02d.%02d", DOW_S[Dow(z)], d, m); }
static std::wstring TimeStr(int m) { return Fmt(L"%02d:%02d", m / 60, m % 60); }
static std::wstring TimeRange(const Task &t) {
    if (t.tFrom >= 0 && t.tTo >= 0) return TimeStr(t.tFrom) + L"–" + TimeStr(t.tTo);
    if (t.tFrom >= 0) return L"з " + TimeStr(t.tFrom);
    if (t.tTo >= 0) return L"до " + TimeStr(t.tTo);
    return L"";
}
static std::wstring RepeatDesc(const Task &t) {
    switch (t.type) {
    case T_ONCE: return L"один раз";
    case T_DAILY: return L"щодня";
    case T_WEEKLY: {
        int m = t.param & 127;
        if (m == 127) return L"щодня"; if (m == 31) return L"по буднях"; if (m == 96) return L"по вихідних";
        std::wstring s; for (int i = 0; i < 7; i++) if ((m >> i) & 1) { if (!s.empty()) s += L", "; s += DOW_S[i]; }
        return L"щотижня: " + s; }
    case T_MONTHLY: return Fmt(L"щомісяця, %d-го", t.param);
    case T_YEARLY: return Fmt(L"щороку, %d %ls", t.param % 100, MON_G[(t.param / 100 + 11) % 12]);
    }
    return L"";
}

// ============================================================ збереження
static void InitDataPath() {
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(NULL, exe, MAX_PATH);
    wchar_t *s = wcsrchr(exe, L'\\'); if (s) s[1] = 0;
    swprintf(g_dataPath, MAX_PATH, L"%lstasks.txt", exe);
    if (GetFileAttributesW(g_dataPath) != INVALID_FILE_ATTRIBUTES) return;   // портативний режим
    swprintf(g_dataPath, MAX_PATH, L"%lsZadachnyk.txt", exe);
    if (GetFileAttributesW(g_dataPath) != INVALID_FILE_ATTRIBUTES) return;   // портативний режим старої версії
    wchar_t ad[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, ad))) {
        swprintf(g_dataPath, MAX_PATH, L"%ls\\InfiniTask", ad); CreateDirectoryW(g_dataPath, NULL);
        wcscat(g_dataPath, L"\\tasks.txt");
        if (GetFileAttributesW(g_dataPath) == INVALID_FILE_ATTRIBUTES) {   // перенесення задач зі старої версії «Задачник»
            wchar_t old[MAX_PATH]; swprintf(old, MAX_PATH, L"%ls\\Zadachnyk\\Zadachnyk.txt", ad);
            CopyFileW(old, g_dataPath, TRUE);
        }
    }
}
static std::wstring Clean(std::wstring s) {
    for (auto &c : s) if (c == L'\t' || c == L'\r' || c == L'\n') c = L' ';
    size_t a = s.find_first_not_of(L' '), b = s.find_last_not_of(L' ');
    return a == std::wstring::npos ? L"" : s.substr(a, b - a + 1);
}
static HWND g_wnd;
static void SaveData() {
    std::wstring w = Fmt(L"CFG2\t%d\t%d\t%d\t%d\t%d\t%d", g_remindIdx, g_popup, g_topmost, g_theme, g_opacity, g_widget);
    for (int i = 0; i < 2; i++) w += Fmt(L"\t%ld\t%ld\t%ld\t%ld", g_rc[i].left, g_rc[i].top, g_rc[i].right, g_rc[i].bottom);
    w += L"\r\n";
    for (auto &t : g_tasks) {
        w += Fmt(L"T2\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t", t.id, t.type, t.param, t.due, t.lastDone, t.created, t.tFrom, t.tTo) + Clean(t.text) + L"\r\n";
        for (auto &s : t.subs) w += Fmt(L"S\t%d\t", s.doneOcc) + Clean(s.text) + L"\r\n";
    }
    int bytes = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string u(3 + bytes, '\0'); u[0] = (char)0xEF; u[1] = (char)0xBB; u[2] = (char)0xBF;
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &u[3], bytes, NULL, NULL);
    std::wstring tmp = std::wstring(g_dataPath) + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD wr; BOOL ok = WriteFile(h, u.data(), (DWORD)u.size(), &wr, NULL) && wr == u.size();
    FlushFileBuffers(h); CloseHandle(h);
    if (ok) MoveFileExW(tmp.c_str(), g_dataPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
static const wchar_t *SkipTabs(const wchar_t *q, int n) { while (*q && n) if (*q++ == L'\t') n--; return q; }
static void LoadData() {
    HANDLE h = CreateFileW(g_dataPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD sz = GetFileSize(h, NULL), rd = 0; std::string u(sz, '\0');
    ReadFile(h, &u[0], sz, &rd, NULL); CloseHandle(h); u.resize(rd);
    size_t off = (u.size() >= 3 && (unsigned char)u[0] == 0xEF) ? 3 : 0;
    int wl = MultiByteToWideChar(CP_UTF8, 0, u.data() + off, (int)(u.size() - off), NULL, 0);
    std::wstring w(wl, L'\0'); MultiByteToWideChar(CP_UTF8, 0, u.data() + off, (int)(u.size() - off), &w[0], wl);
    size_t pos = 0;
    while (pos < w.size()) {
        size_t e = w.find_first_of(L"\r\n", pos); if (e == std::wstring::npos) e = w.size();
        std::wstring line = w.substr(pos, e - pos); pos = e + 1;
        const wchar_t *l = line.c_str();
        if (!wcsncmp(l, L"CFG2\t", 5)) {
            swscanf(l + 5, L"%d\t%d\t%d\t%d\t%d\t%d\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld\t%ld", &g_remindIdx, &g_popup, &g_topmost, &g_theme, &g_opacity, &g_widget,
                    &g_rc[0].left, &g_rc[0].top, &g_rc[0].right, &g_rc[0].bottom, &g_rc[1].left, &g_rc[1].top, &g_rc[1].right, &g_rc[1].bottom);
        } else if (!wcsncmp(l, L"CFG\t", 4)) {   // формат версії 1
            int x, y, ww, hh; swscanf(l + 4, L"%d\t%d\t%d\t%d\t%d\t%d\t%d", &g_remindIdx, &g_popup, &g_topmost, &x, &y, &ww, &hh);
            g_remindIdx = min(max(g_remindIdx, 0), 5);   // старий список мав інші пункти
        } else if (!wcsncmp(l, L"T2\t", 3)) {
            Task t; if (swscanf(l + 3, L"%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d", &t.id, &t.type, &t.param, &t.due, &t.lastDone, &t.created, &t.tFrom, &t.tTo) != 8) continue;
            if (t.type < 0 || t.type >= T_COUNT) continue;
            t.text = SkipTabs(l + 3, 8); g_tasks.push_back(t); g_nextId = max(g_nextId, t.id + 1);
        } else if (!wcsncmp(l, L"S\t", 2) && !g_tasks.empty()) {
            Sub s; swscanf(l + 2, L"%d", &s.doneOcc); s.text = SkipTabs(l + 2, 1); g_tasks.back().subs.push_back(s);
        } else if (!wcsncmp(l, L"T\t", 2)) {   // формат версії 1
            Task t; int ot;
            if (swscanf(l + 2, L"%d\t%d\t%d\t%d\t%d\t%d", &t.id, &ot, &t.param, &t.due, &t.lastDone, &t.created) != 6) continue;
            switch (ot) { case 0: t.type = T_ONCE; break; case 1: t.type = T_DAILY; break;
                case 2: t.type = T_WEEKLY; t.param = 31; break; case 3: t.type = T_WEEKLY; t.param = 1 << (t.param % 7); break;
                case 4: t.type = T_MONTHLY; break; case 5: t.type = T_YEARLY; break; default: continue; }
            t.text = SkipTabs(l + 2, 6); g_tasks.push_back(t); g_nextId = max(g_nextId, t.id + 1);
        }
    }
    g_remindIdx = min(max(g_remindIdx, 0), REMIND_N - 1); g_theme = min(max(g_theme, 0), 2); g_opacity = min(max(g_opacity, 30), 100);
}
static Task *FindTask(int id) { for (auto &t : g_tasks) if (t.id == id) return &t; return NULL; }
static void RemoveTask(int id) { for (size_t i = 0; i < g_tasks.size(); i++) if (g_tasks[i].id == id) { g_tasks.erase(g_tasks.begin() + i); return; } }

// ============================================================ автозапуск і ярлики
static std::wstring ExePath() { wchar_t b[MAX_PATH]; GetModuleFileNameW(NULL, b, MAX_PATH); return b; }
static std::wstring FolderPath(int csidl) { wchar_t b[MAX_PATH] = L""; SHGetFolderPathW(NULL, csidl, NULL, 0, b); return b; }
static bool MakeShortcut(const std::wstring &lnk, const wchar_t *args) {
    IShellLinkW *sl = NULL; bool ok = false;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void **)&sl))) return false;
    std::wstring exe = ExePath(), dir = exe.substr(0, exe.find_last_of(L'\\'));
    sl->SetPath(exe.c_str()); sl->SetArguments(args); sl->SetWorkingDirectory(dir.c_str());
    sl->SetDescription(L"InfiniTask — безкінечні задачі"); sl->SetIconLocation(exe.c_str(), 0);
    IPersistFile *pf = NULL;
    if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, (void **)&pf))) { ok = SUCCEEDED(pf->Save(lnk.c_str(), TRUE)); pf->Release(); }
    sl->Release(); return ok;
}
static std::wstring StartupLnk() { return FolderPath(CSIDL_STARTUP) + L"\\InfiniTask.lnk"; }
static bool RegAutorun() {
    HKEY k; bool r = false;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_READ, &k) == ERROR_SUCCESS) { r = RegQueryValueExW(k, RUN_VALUE, NULL, NULL, NULL, NULL) == ERROR_SUCCESS; RegCloseKey(k); }
    return r;
}
static bool AutorunEnabled() { return GetFileAttributesW(StartupLnk().c_str()) != INVALID_FILE_ATTRIBUTES || RegAutorun(); }
static bool SetAutorun(bool on) {
    if (on) {
        if (MakeShortcut(StartupLnk(), L"/autostart")) return true;
        HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) != ERROR_SUCCESS) return false;
        std::wstring cmd = L"\"" + ExePath() + L"\" /autostart";
        LONG e = RegSetValueExW(k, RUN_VALUE, 0, REG_SZ, (const BYTE *)cmd.c_str(), (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(k); return e == ERROR_SUCCESS;
    }
    DeleteFileW(StartupLnk().c_str());
    HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, RUN_KEY, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) { RegDeleteValueW(k, RUN_VALUE); RegCloseKey(k); }
    return !AutorunEnabled();
}

// ============================================================ тема
struct Theme { Color bg, surface, hover, border, text, muted, accent, accentHover, onAccent, danger, warn, success, chip, input, inputBorder, toastBg, toastText, titleHover; bool dark; } T;
static Color Hex(DWORD v, BYTE a = 255) { return Color(a, (v >> 16) & 255, (v >> 8) & 255, v & 255); }
static Color A(Color c, BYTE a) { return Color(a, c.GetR(), c.GetG(), c.GetB()); }
static bool SystemDark() {
    DWORD v = 1, sz = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &v, &sz) != ERROR_SUCCESS) return false;
    return v == 0;
}
static HBRUSH g_inputBrush;
static void LoadTheme() {
    bool dark = g_theme == 1 || (g_theme == 2 && SystemDark());
    if (!dark) T = Theme{ Hex(0xF3F4F7), Hex(0xFFFFFF), Hex(0xF7F8FB), Hex(0xE3E5EA), Hex(0x1C1E22), Hex(0x6B7280), Hex(0x2F6FEB), Hex(0x2560D6), Hex(0xFFFFFF),
                          Hex(0xD93A3A), Hex(0xC97A00), Hex(0x1E9E5A), Hex(0xECEEF2), Hex(0xFFFFFF), Hex(0xD5D8DE), Hex(0x2A2C31), Hex(0xFFFFFF), Hex(0xE6E8EC), false };
    else T = Theme{ Hex(0x18191C), Hex(0x232529), Hex(0x2A2D32), Hex(0x30333A), Hex(0xECEDEF), Hex(0x9AA0A8), Hex(0x4C8DFF), Hex(0x6AA0FF), Hex(0xFFFFFF),
                    Hex(0xFF6B6B), Hex(0xF0A830), Hex(0x3FC27A), Hex(0x2C2F35), Hex(0x1F2125), Hex(0x3A3D44), Hex(0xECEDEF), Hex(0x18191C), Hex(0x2A2D32), true };
    if (g_inputBrush) DeleteObject(g_inputBrush);
    g_inputBrush = CreateSolidBrush(T.input.ToCOLORREF());
}

// ============================================================ UI-стан
static HINSTANCE g_inst; static int g_dpi = 96;
static REAL S(REAL v) { return v * g_dpi / 96.0f; }
static int Si(int v) { return MulDiv(v, g_dpi, 96); }
enum { P_LIST, P_EDIT, P_SETTINGS };
static int g_page = P_LIST, g_tab = 0;
static REAL g_scroll[3], g_contentH[3], g_viewH[3], g_viewTop[3];
static HFONT g_hfont; static Font *fTitle, *fH1, *fSubt, *fBody, *fBodyB, *fSmall, *fSmallB, *fStrike, *fSubItem, *fCaption;
static HBITMAP g_dib; static void *g_bits; static HDC g_memdc; static int g_dibW, g_dibH;
static DWORD g_toastUntil; static std::wstring g_toastText;
static int g_lastAbsMin, g_minutes;
static UINT g_msgTaskbarCreated; static NOTIFYICONDATAW g_nid; static HICON g_trayIcon; static bool g_trayHintShown;
static bool g_exiting;

enum { A_NONE, A_CLOSE, A_MIN, A_PIN, A_SETTINGS, A_ADD, A_TAB, A_CHECK, A_SUB, A_CARD, A_UNDO, A_THUMB, A_BACK,
       A_SAVE, A_CANCEL, A_DELETE, A_TYPE, A_DCHIP, A_DOW, A_WORKDAYS, A_NOW, A_THEME, A_SLIDER, A_REMIND, A_TOGGLE, A_SHORTCUT, A_FIELD };
struct Hit { RectF r; int act, a, b; };
static std::vector<Hit> g_hits; static int g_hAct, g_hA, g_hB;   // наведення
static bool g_dragThumb, g_dragSlider; static REAL g_dragY0, g_dragS0; static RectF g_sliderTrack;
static void AddHit(RectF r, int act, int a = 0, int b = 0) { g_hits.push_back({ r, act, a, b }); }
static bool Hov(int act, int a = 0, int b = 0) { return g_hAct == act && g_hA == a && g_hB == b; }
static const Hit *HitAt(REAL x, REAL y) { for (size_t i = g_hits.size(); i-- > 0;) if (g_hits[i].r.Contains(x, y)) return &g_hits[i]; return NULL; }

// редактор
enum { E_TITLE, E_DATE, E_DAY, E_YDATE, E_FROM, E_TO, E_SUBS, E_COUNT };
static HWND g_edits[E_COUNT]; static int g_focusEdit = -1;
struct EditorState { int id = 0, type = T_ONCE, mask = 0, showNow = 0; std::wstring error; } g_ed;
struct EdLayout { RectF header, lTitle, bTitle, lType, seg, lCtx, bCtx, chips[8], lTime, bFrom, bTo, lblFrom, lblTo, lSubs, bSubs, now, err, save, cancel, del; int nChips; } EL;

// ============================================================ малювання — примітиви
static void RoundPath(GraphicsPath &p, RectF r, REAL rad) {
    rad = min(rad, min(r.Width, r.Height) / 2); REAL d = rad * 2;
    if (d <= 0.5f) { p.AddRectangle(r); return; }
    p.AddArc(r.X, r.Y, d, d, 180, 90); p.AddArc(r.X + r.Width - d, r.Y, d, d, 270, 90);
    p.AddArc(r.X + r.Width - d, r.Y + r.Height - d, d, d, 0, 90); p.AddArc(r.X, r.Y + r.Height - d, d, d, 90, 90); p.CloseFigure();
}
static void FillRR(Graphics &g, RectF r, REAL rad, Color c) { GraphicsPath p; RoundPath(p, r, rad); SolidBrush b(c); g.FillPath(&b, &p); }
static void StrokeRR(Graphics &g, RectF r, REAL rad, Color c, REAL w = 1) {
    r.X += w / 2; r.Y += w / 2; r.Width -= w; r.Height -= w; GraphicsPath p; RoundPath(p, r, rad); Pen pen(c, w); g.DrawPath(&pen, &p);
}
enum { AL_L, AL_C, AL_R };
static void Text(Graphics &g, const std::wstring &s, Font *f, Color c, RectF r, int al = AL_L, bool wrap = false) {
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(wrap ? 0 : StringFormatFlagsNoWrap);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    fmt.SetAlignment(al == AL_C ? StringAlignmentCenter : al == AL_R ? StringAlignmentFar : StringAlignmentNear);
    fmt.SetLineAlignment(wrap ? StringAlignmentNear : StringAlignmentCenter);
    SolidBrush b(c); g.DrawString(s.c_str(), (INT)s.size(), f, r, &fmt, &b);
}
static REAL TextW(Graphics &g, const std::wstring &s, Font *f) {
    StringFormat fmt(StringFormat::GenericTypographic()); fmt.SetFormatFlags(StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
    RectF out; g.MeasureString(s.c_str(), (INT)s.size(), f, PointF(0, 0), &fmt, &out); return out.Width;
}
enum { I_PLUS, I_CLOSE, I_MIN, I_CHECK, I_BACK, I_GEAR, I_PIN, I_CLOCK, I_REPEAT, I_CAL, I_LIST, I_UNDO, I_LINK, I_INF };
static void Icon(Graphics &g, int k, REAL cx, REAL cy, REAL s, Color c, REAL w = 0, bool filled = false) {
    if (w <= 0) w = max(1.2f, s / 11);
    Pen p(c, w); p.SetLineCap(LineCapRound, LineCapRound, DashCapRound); p.SetLineJoin(LineJoinRound);
    REAL h = s / 2;
    switch (k) {
    case I_PLUS: g.DrawLine(&p, cx - h * .8f, cy, cx + h * .8f, cy); g.DrawLine(&p, cx, cy - h * .8f, cx, cy + h * .8f); break;
    case I_CLOSE: g.DrawLine(&p, cx - h * .7f, cy - h * .7f, cx + h * .7f, cy + h * .7f); g.DrawLine(&p, cx + h * .7f, cy - h * .7f, cx - h * .7f, cy + h * .7f); break;
    case I_MIN: g.DrawLine(&p, cx - h * .75f, cy, cx + h * .75f, cy); break;
    case I_CHECK: { PointF pts[3] = { PointF(cx - h * .7f, cy + h * .02f), PointF(cx - h * .2f, cy + h * .5f), PointF(cx + h * .75f, cy - h * .5f) }; g.DrawLines(&p, pts, 3); break; }
    case I_BACK: { PointF pts[3] = { PointF(cx + h * .3f, cy - h * .7f), PointF(cx - h * .4f, cy), PointF(cx + h * .3f, cy + h * .7f) }; g.DrawLines(&p, pts, 3); break; }
    case I_GEAR: {
        std::vector<PointF> pts; const REAL PI = 3.14159265f;
        for (int k = 0; k < 8; k++) {
            REAL c = k * PI / 4, tw = 0.21f, gap = 0.17f;
            REAL ang[4] = { c - tw - gap, c - tw, c + tw, c + tw + gap }; REAL rad[4] = { .64f, .92f, .92f, .64f };
            for (int i = 0; i < 4; i++) pts.push_back(PointF(cx + cosf(ang[i]) * h * rad[i], cy + sinf(ang[i]) * h * rad[i]));
        }
        g.DrawPolygon(&p, pts.data(), (INT)pts.size());
        g.DrawEllipse(&p, cx - h * .3f, cy - h * .3f, h * .6f, h * .6f); break; }
    case I_PIN: {
        GraphicsPath pp; RectF head(cx - h * .38f, cy - h * .9f, h * .76f, h * .72f); RoundPath(pp, head, h * .12f);
        if (filled) { SolidBrush b(c); g.FillPath(&b, &pp); } g.DrawPath(&p, &pp);
        g.DrawLine(&p, cx - h * .7f, cy - h * .12f, cx + h * .7f, cy - h * .12f); g.DrawLine(&p, cx, cy - h * .12f, cx, cy + h * .9f); break; }
    case I_CLOCK: g.DrawEllipse(&p, cx - h * .85f, cy - h * .85f, h * 1.7f, h * 1.7f); g.DrawLine(&p, cx, cy, cx, cy - h * .5f); g.DrawLine(&p, cx, cy, cx + h * .38f, cy + h * .2f); break;
    case I_REPEAT: {
        g.DrawArc(&p, cx - h * .75f, cy - h * .75f, h * 1.5f, h * 1.5f, 60, 300);
        REAL ex = cx + cosf(0.0f) * h * .75f, ey = cy - sinf(0.0f) * h * .75f;
        PointF pts[3] = { PointF(ex - h * .45f, ey - h * .35f), PointF(ex, ey + h * .05f), PointF(ex + h * .35f, ey - h * .45f) }; (void)pts;
        REAL a = 60 * 3.14159265f / 180; REAL px = cx + cosf(a) * h * .75f, py = cy + sinf(a) * h * .75f;
        PointF ar[3] = { PointF(px - h * .55f, py - h * .05f), PointF(px, py), PointF(px - h * .1f, py - h * .55f) }; g.DrawLines(&p, ar, 3); break; }
    case I_CAL: { RectF r(cx - h * .8f, cy - h * .65f, h * 1.6f, h * 1.5f); GraphicsPath pp; RoundPath(pp, r, h * .2f); g.DrawPath(&p, &pp);
        g.DrawLine(&p, cx - h * .8f, cy - h * .2f, cx + h * .8f, cy - h * .2f); g.DrawLine(&p, cx - h * .4f, cy - h * .9f, cx - h * .4f, cy - h * .5f); g.DrawLine(&p, cx + h * .4f, cy - h * .9f, cx + h * .4f, cy - h * .5f); break; }
    case I_LIST: for (int i = -1; i <= 1; i++) { g.DrawLine(&p, cx - h * .2f, cy + i * h * .55f, cx + h * .8f, cy + i * h * .55f); SolidBrush b(c); g.FillEllipse(&b, cx - h * .8f - w / 2, cy + i * h * .55f - w / 2 - h * .05f, w * 1.3f, w * 1.3f); } break;
    case I_UNDO: { g.DrawArc(&p, cx - h * .7f, cy - h * .5f, h * 1.4f, h * 1.3f, 200, 250);
        PointF ar[3] = { PointF(cx - h * .9f, cy - h * .65f), PointF(cx - h * .62f, cy - h * .05f), PointF(cx - h * .05f, cy - h * .3f) }; g.DrawLines(&p, ar, 3); break; }
    case I_INF: {
        std::vector<PointF> pts;
        for (int i = 0; i <= 64; i++) { REAL t = i * 6.2831853f / 64, sn = sinf(t), d = 1 + sn * sn;
            pts.push_back(PointF(cx + h * .95f * cosf(t) / d, cy + h * 1.1f * sn * cosf(t) / d)); }
        g.DrawLines(&p, pts.data(), (INT)pts.size()); break; }
    case I_LINK: { g.DrawLine(&p, cx - h * .6f, cy + h * .6f, cx + h * .6f, cy - h * .6f); PointF ar[3] = { PointF(cx - h * .05f, cy - h * .6f), PointF(cx + h * .6f, cy - h * .6f), PointF(cx + h * .6f, cy + h * .05f) }; g.DrawLines(&p, ar, 3); break; }
    }
}
static void CheckCircle(Graphics &g, REAL cx, REAL cy, REAL r, bool done, bool hover, Color ring) {
    if (done) { SolidBrush b(T.success); g.FillEllipse(&b, cx - r, cy - r, r * 2, r * 2); Icon(g, I_CHECK, cx, cy, r * 1.15f, Hex(0xFFFFFF), max(1.6f, r / 5)); return; }
    if (hover) { SolidBrush b(A(T.success, 40)); g.FillEllipse(&b, cx - r, cy - r, r * 2, r * 2); Icon(g, I_CHECK, cx, cy, r * 1.15f, T.success, max(1.6f, r / 5)); ring = T.success; }
    Pen p(ring, S(1.7f)); g.DrawEllipse(&p, cx - r, cy - r, r * 2, r * 2);
}
static void Toggle(Graphics &g, RectF r, bool on, bool hover, bool enabled = true) {
    Color c = on ? (hover ? T.accentHover : T.accent) : T.chip;
    if (!enabled) c = A(c, 90);
    FillRR(g, r, r.Height / 2, c);
    if (!on) StrokeRR(g, r, r.Height / 2, hover ? T.muted : T.inputBorder, S(1.2f));
    REAL k = r.Height - S(8), kx = on ? r.X + r.Width - k - S(4) : r.X + S(4);
    SolidBrush b(on ? T.onAccent : T.muted); g.FillEllipse(&b, kx, r.Y + S(4), k, k);
}
static void Segmented(Graphics &g, RectF r, const std::vector<std::wstring> &items, int sel, int act, Font *f) {
    FillRR(g, r, S(9), T.chip);
    REAL w = r.Width / items.size();
    for (size_t i = 0; i < items.size(); i++) {
        RectF c(r.X + w * i + S(3), r.Y + S(3), w - S(6), r.Height - S(6));
        if ((int)i == sel) { FillRR(g, c, S(7), T.surface); if (!T.dark) StrokeRR(g, c, S(7), T.border); }
        else if (Hov(act, (int)i)) FillRR(g, c, S(7), A(T.surface, T.dark ? 90 : 140));
        Text(g, items[i], f, (int)i == sel ? T.text : T.muted, c, AL_C);
        AddHit(c, act, (int)i);
    }
}
static void Button(Graphics &g, RectF r, const std::wstring &s, int act, int kind /*0 accent 1 neutral 2 danger-text*/, int icon = -1) {
    bool hv = Hov(act);
    Color fg;
    if (kind == 0) { FillRR(g, r, r.Height / 2, hv ? T.accentHover : T.accent); fg = T.onAccent; }
    else if (kind == 1) { FillRR(g, r, r.Height / 2, hv ? T.hover : T.chip); if (hv) StrokeRR(g, r, r.Height / 2, T.border); fg = T.text; }
    else { if (hv) FillRR(g, r, r.Height / 2, A(T.danger, 28)); fg = T.danger; }
    if (icon >= 0) {
        REAL tw = TextW(g, s, fBodyB), total = S(14) + S(8) + tw, x0 = r.X + (r.Width - total) / 2;
        Icon(g, icon, x0 + S(7), r.Y + r.Height / 2, S(14), fg, S(2));
        Text(g, s, fBodyB, fg, RectF(x0 + S(22), r.Y, tw + S(4), r.Height));
    } else Text(g, s, fBodyB, fg, r, AL_C);
    AddHit(r, act);
}
struct Chip { int icon; std::wstring text; Color c; bool tint; };
static REAL DrawChips(Graphics &g, const std::vector<Chip> &chips, REAL x, REAL y, REAL maxX) {
    REAL h = S(22);
    for (auto &c : chips) {
        REAL tw = TextW(g, c.text, fSmall), w = S(8) + S(12) + S(5) + tw + S(9);
        if (x + w > maxX) { w = maxX - x; if (w < S(40)) break; }
        RectF r(x, y, w, h);
        FillRR(g, r, h / 2, c.tint ? A(c.c, T.dark ? 40 : 26) : T.chip);
        Icon(g, c.icon, x + S(8) + S(6), y + h / 2, S(11.5f), c.c, S(1.4f));
        Text(g, c.text, fSmall, c.c, RectF(x + S(25), y, w - S(30), h));
        x += w + S(6);
    }
    return x;
}

// ============================================================ логіка задач
static void Refresh();
static void ShowToast(const std::wstring &s) { g_toastText = s; g_toastUntil = GetTickCount() + 8000; SetTimer(g_wnd, 2, 8100, NULL); Refresh(); }
static void CompleteTask(int id) {
    Task *t = FindTask(id); if (!t) return;
    UpdateNow(); g_undo.active = true; g_undo.copy = *t;
    if (t->type == T_ONCE) { g_undo.removed = true; RemoveTask(id); }
    else { g_undo.removed = false; int occ = PrevOcc(*t, g_today); t->lastDone = occ; for (auto &s : t->subs) s.doneOcc = occ; }
    SaveData(); ShowToast(L"Виконано: " + g_undo.copy.text);
}
static void ToggleSub(int id, int idx) {
    Task *t = FindTask(id); if (!t || idx < 0 || idx >= (int)t->subs.size()) return;
    UpdateNow(); Task before = *t; Sub &s = t->subs[idx];
    s.doneOcc = SubDone(*t, s) ? 0 : Occ(*t);
    if (SubsDone(*t) == (int)t->subs.size()) {   // усі підзадачі готові — закриваємо головну
        CompleteTask(id); g_undo.copy = before; return;
    }
    SaveData(); Refresh();
}
static void DoUndo() {
    if (!g_undo.active) return;
    if (g_undo.removed) g_tasks.push_back(g_undo.copy);
    else if (Task *t = FindTask(g_undo.copy.id)) *t = g_undo.copy;
    g_undo.active = false; g_toastUntil = 0; SaveData(); Refresh();
}
static void DeleteTask(int id) {
    Task *t = FindTask(id); if (!t) return;
    std::wstring q = L"Видалити задачу назавжди?\n\n" + t->text;
    if (MessageBoxW(g_wnd, q.c_str(), APP_NAME, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;
    g_undo.active = true; g_undo.removed = true; g_undo.copy = *t; RemoveTask(id); SaveData();
    if (g_page == P_EDIT) { g_page = P_LIST; }
    ShowToast(L"Видалено: " + g_undo.copy.text);
}
static int ActiveCount() { int n = 0; for (auto &t : g_tasks) n += IsActive(t); return n; }
static int OverdueCount() { int n = 0; for (auto &t : g_tasks) n += IsActive(t) && TStatus(t) == ST_OVERDUE; return n; }

// ============================================================ трей
static HICON MakeTrayIcon(int n, bool overdue) {
    int cx = GetSystemMetrics(SM_CXSMICON), cy = GetSystemMetrics(SM_CYSMICON);
    Bitmap bmp(cx, cy, PixelFormat32bppARGB); Graphics g(&bmp);
    g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit); g.Clear(Color(0, 0, 0, 0));
    Color c = n ? (overdue ? Hex(0xD93A3A) : Hex(0xE07B00)) : Hex(0x2F6FEB);
    FillRR(g, RectF(0, 0, (REAL)cx, (REAL)cy), cx * .28f, c);
    if (n) {
        std::wstring s = n > 99 ? L"99" : Fmt(L"%d", n);
        FontFamily ff(L"Segoe UI"); Font f(&ff, (REAL)(s.size() > 1 ? cy * .62 : cy * .78), FontStyleBold, UnitPixel);
        StringFormat fmt(StringFormat::GenericTypographic()); fmt.SetAlignment(StringAlignmentCenter); fmt.SetLineAlignment(StringAlignmentCenter);
        SolidBrush b(Hex(0xFFFFFF)); g.DrawString(s.c_str(), -1, &f, RectF(0, (REAL)cy * .02f, (REAL)cx, (REAL)cy), &fmt, &b);
    } else Icon(g, I_CHECK, cx / 2.f, cy / 2.f, cx * .62f, Hex(0xFFFFFF), max(1.5f, cx / 9.f));
    HICON ic = NULL; bmp.GetHICON(&ic); return ic;
}
static void TrayUpdate(bool add) {
    int n = ActiveCount(), od = OverdueCount();
    HICON old = g_trayIcon; g_trayIcon = MakeTrayIcon(n, od > 0);
    g_nid.cbSize = sizeof g_nid; g_nid.hWnd = g_wnd; g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE; g_nid.uCallbackMessage = WM_APP_TRAY; g_nid.hIcon = g_trayIcon;
    std::wstring tip = n ? L"InfiniTask — треба виконати: " + Fmt(L"%d", n) + (od ? Fmt(L" (прострочено: %d)", od) : L"") : L"InfiniTask — усе виконано";
    lstrcpynW(g_nid.szTip, tip.c_str(), 128);
    if (!Shell_NotifyIconW(add ? NIM_ADD : NIM_MODIFY, &g_nid) && !add) Shell_NotifyIconW(NIM_ADD, &g_nid);
    if (old) DestroyIcon(old);
}
static void Balloon(const std::wstring &title, const std::wstring &text) {
    NOTIFYICONDATAW n = g_nid; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_INFO;
    lstrcpynW(n.szInfoTitle, title.c_str(), 64); lstrcpynW(n.szInfo, text.c_str(), 256);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

// ============================================================ вікно: режими
static void SetWindowTitle() {
    int n = ActiveCount(); std::wstring t = n ? Fmt(L"%ls (%d)", APP_NAME, n) : std::wstring(APP_NAME);
    SetWindowTextW(g_wnd, t.c_str());
}
static void Refresh() {
    UpdateNow(); SetWindowTitle(); TrayUpdate(false);
    if (g_wnd) InvalidateRect(g_wnd, NULL, FALSE);
}
static void ApplyOpacity() {
    LONG ex = GetWindowLongW(g_wnd, GWL_EXSTYLE);
    if (g_opacity < 100) { SetWindowLongW(g_wnd, GWL_EXSTYLE, ex | WS_EX_LAYERED); SetLayeredWindowAttributes(g_wnd, 0, (BYTE)(g_opacity * 255 / 100), LWA_ALPHA); }
    else if (ex & WS_EX_LAYERED) { SetWindowLongW(g_wnd, GWL_EXSTYLE, ex & ~WS_EX_LAYERED); RedrawWindow(g_wnd, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN); }
}
static void ApplyDwm() {
    BOOL dark = T.dark; DwmSetWindowAttribute(g_wnd, 20, &dark, sizeof dark);
    int corner = 2; DwmSetWindowAttribute(g_wnd, 33, &corner, sizeof corner);
    MARGINS m = { 0, 0, 1, 0 }; DwmExtendFrameIntoClientArea(g_wnd, &m);
}
static void SaveRect() {
    if (!g_wnd || !IsWindowVisible(g_wnd) || IsIconic(g_wnd)) return;
    GetWindowRect(g_wnd, &g_rc[g_widget ? 1 : 0]);
}
static void ApplyZOrder() {
    if (g_widget) SetWindowPos(g_wnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    else SetWindowPos(g_wnd, g_topmost ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
static void PlaceWindow(int mode) {
    RECT r = g_rc[mode];
    if (r.right - r.left < 200 || !MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) {
        RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        int w = Si(mode ? 400 : 460), h = Si(mode ? 600 : 680);
        h = min(h, (int)(wa.bottom - wa.top - Si(40)));
        if (mode) r = { wa.right - w - Si(24), wa.top + Si(24), wa.right - Si(24), wa.top + Si(24) + h };
        else r = { (wa.left + wa.right - w) / 2, (wa.top + wa.bottom - h) / 2, (wa.left + wa.right + w) / 2, (wa.top + wa.bottom + h) / 2 };
    }
    SetWindowPos(g_wnd, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
}
static void ApplyWidget(bool first) {
    bool vis = IsWindowVisible(g_wnd);
    if (vis && !first) ShowWindow(g_wnd, SW_HIDE);
    LONG ex = GetWindowLongW(g_wnd, GWL_EXSTYLE);
    if (g_widget) { ex = (ex | WS_EX_TOOLWINDOW) & ~WS_EX_APPWINDOW; SetWindowLongPtrW(g_wnd, GWLP_HWNDPARENT, (LONG_PTR)FindWindowW(L"Progman", NULL)); }
    else { ex = (ex & ~WS_EX_TOOLWINDOW) | WS_EX_APPWINDOW; SetWindowLongPtrW(g_wnd, GWLP_HWNDPARENT, 0); }
    SetWindowLongW(g_wnd, GWL_EXSTYLE, ex);
    PlaceWindow(g_widget);
    ApplyZOrder();
    if (vis && !first) ShowWindow(g_wnd, SW_SHOWNOACTIVATE);
    InvalidateRect(g_wnd, NULL, FALSE);
}
static void ShowMain(bool activate = true) {
    if (IsIconic(g_wnd)) ShowWindow(g_wnd, SW_RESTORE); else ShowWindow(g_wnd, activate ? SW_SHOW : SW_SHOWNOACTIVATE);
    ApplyZOrder();
    if (activate) {
        SetForegroundWindow(g_wnd);
        if (GetForegroundWindow() != g_wnd) { FLASHWINFO f = { sizeof f, g_wnd, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0 }; FlashWindowEx(&f); }
    }
}

// ============================================================ редактор
static std::wstring GetEditText(int i) { int n = GetWindowTextLengthW(g_edits[i]); std::wstring s(n, L'\0'); if (n) GetWindowTextW(g_edits[i], &s[0], n + 1); return s; }
static void SetEditText(int i, const std::wstring &s) { SetWindowTextW(g_edits[i], s.c_str()); }
static bool ParseTime(std::wstring s, int *out) {
    s = Clean(s); if (s.empty()) { *out = -1; return true; }
    int h = -1, m = 0; wchar_t sep;
    if (swscanf(s.c_str(), L"%d%lc%d", &h, &sep, &m) == 3) {}
    else if (swscanf(s.c_str(), L"%d", &h) == 1) { if (h >= 100) { m = h % 100; h /= 100; } else m = 0; }
    else return false;
    if (h < 0 || h > 24 || m < 0 || m > 59 || (h == 24 && m)) return false;
    *out = h * 60 + m; return true;
}
static bool ParseDate(std::wstring s, int *out, bool needYear) {
    s = Clean(s); if (s.empty()) { *out = 0; return true; }
    int d = 0, m = 0, y = 0; wchar_t a, b;
    int n = swscanf(s.c_str(), L"%d%lc%d%lc%d", &d, &a, &m, &b, &y);
    if (n < 3) return false;
    int ty, tm, td; CivilFromDays(g_today, &ty, &tm, &td);
    if (n < 5) { y = ty; if (needYear && DaysFromCivil(y, max(1, min(m, 12)), 1) + d - 1 < g_today - 0 && m < tm) y++; }
    else if (y < 100) y += 2000;
    if (m < 1 || m > 12 || d < 1 || d > (needYear ? DaysInMonth(y, m) : (m == 2 ? 29 : DaysInMonth(2001, m)))) return false;
    *out = needYear ? DaysFromCivil(y, m, d) : m * 100 + d; return true;
}
static std::wstring DateStr(int z) { int y, m, d; CivilFromDays(z, &y, &m, &d); return Fmt(L"%02d.%02d.%04d", d, m, y); }
static void LayoutEditor();
static void OpenEditor(int id) {
    UpdateNow(); Task t; Task *src = id ? FindTask(id) : NULL;
    if (id && !src) return; if (src) t = *src;
    g_ed = EditorState(); g_ed.id = id; g_ed.type = t.type;
    g_ed.mask = t.type == T_WEEKLY ? (t.param & 127) : (1 << Dow(g_today));
    SetEditText(E_TITLE, t.text);
    SetEditText(E_DATE, t.type == T_ONCE && t.due ? DateStr(t.due) : L"");
    int y, m, d; CivilFromDays(g_today, &y, &m, &d);
    SetEditText(E_DAY, Fmt(L"%d", t.type == T_MONTHLY ? t.param : d));
    SetEditText(E_YDATE, t.type == T_YEARLY ? Fmt(L"%02d.%02d", t.param % 100, t.param / 100) : Fmt(L"%02d.%02d", d, m));
    SetEditText(E_FROM, t.tFrom >= 0 ? TimeStr(t.tFrom) : L"");
    SetEditText(E_TO, t.tTo >= 0 ? TimeStr(t.tTo) : L"");
    std::wstring subs; for (auto &s : t.subs) { if (!subs.empty()) subs += L"\r\n"; subs += s.text; }
    SetEditText(E_SUBS, subs);
    g_page = P_EDIT; LayoutEditor(); InvalidateRect(g_wnd, NULL, FALSE);
    SetFocus(g_edits[E_TITLE]); SendMessageW(g_edits[E_TITLE], EM_SETSEL, 0, -1);
}
static void CloseEditor() {
    g_page = P_LIST; for (auto e : g_edits) ShowWindow(e, SW_HIDE);
    SetFocus(g_wnd); InvalidateRect(g_wnd, NULL, FALSE);
}
static void SaveEditor() {
    UpdateNow();
    Task t; Task *src = g_ed.id ? FindTask(g_ed.id) : NULL; if (src) t = *src;
    std::wstring title = Clean(GetEditText(E_TITLE));
    auto fail = [&](const wchar_t *msg, int focus) { g_ed.error = msg; InvalidateRect(g_wnd, NULL, FALSE); if (focus >= 0) SetFocus(g_edits[focus]); };
    if (title.empty()) return fail(L"Напиши, що треба зробити", E_TITLE);
    int type = g_ed.type, param = 0, due = 0;
    if (type == T_ONCE) { if (!ParseDate(GetEditText(E_DATE), &due, true)) return fail(L"Невірна дата. Формат: дд.мм.рррр, напр. 05.12.2026", E_DATE); }
    else if (type == T_WEEKLY) { param = g_ed.mask; if (!param) return fail(L"Обери хоча б один день тижня", -1); }
    else if (type == T_MONTHLY) { param = _wtoi(GetEditText(E_DAY).c_str()); if (param < 1 || param > 31) return fail(L"Число місяця має бути від 1 до 31", E_DAY); }
    else if (type == T_YEARLY) { if (!ParseDate(GetEditText(E_YDATE), &param, false) || !param) return fail(L"Невірна дата. Формат: дд.мм, напр. 25.12", E_YDATE); }
    int tf, tt;
    if (!ParseTime(GetEditText(E_FROM), &tf)) return fail(L"Невірний час. Формат: гг:хв, напр. 11:00", E_FROM);
    if (!ParseTime(GetEditText(E_TO), &tt)) return fail(L"Невірний час. Формат: гг:хв, напр. 12:00", E_TO);
    if (tf >= 0 && tt >= 0 && tt <= tf) return fail(L"Час «до» має бути пізніше, ніж «з»", E_TO);
    // підзадачі: зберігаємо відмітки для тих, що не змінились
    std::vector<Sub> subs; std::wstring all = GetEditText(E_SUBS); size_t p = 0;
    while (p <= all.size()) {
        size_t e = all.find(L'\n', p); if (e == std::wstring::npos) e = all.size();
        std::wstring line = Clean(all.substr(p, e - p)); p = e + 1;
        while (!line.empty() && (line[0] == L'-' || line[0] == L'•' || line[0] == L'*')) line = Clean(line.substr(1));
        if (line.empty()) continue;
        Sub s; s.text = line; for (auto &o : t.subs) if (o.text == line) { s.doneOcc = o.doneOcc; break; }
        subs.push_back(s);
    }
    bool changed = !src || type != t.type || param != t.param;
    t.text = title; t.type = type; t.param = param; t.due = due; t.tFrom = tf; t.tTo = tt; t.subs = subs;
    if (type != T_ONCE) {
        if (g_ed.showNow) t.lastDone = 0;
        else if (changed) { int occ = PrevOcc(t, g_today); t.lastDone = occ == g_today ? 0 : occ; }
    }
    if (src) *src = t; else { t.id = g_nextId++; t.created = g_today; g_tasks.push_back(t); }
    SaveData(); CloseEditor(); Refresh();
}
static void LayoutEditor() {
    RECT rc; GetClientRect(g_wnd, &rc); REAL W = (REAL)rc.right, H = (REAL)rc.bottom;
    REAL pad = S(18), x = pad, w = W - 2 * pad, y = S(42);
    EL.header = RectF(x, y, w, S(36)); y += S(46);
    EL.lTitle = RectF(x, y, w, S(18)); y += S(22);
    EL.bTitle = RectF(x, y, w, S(42)); y += S(54);
    EL.lType = RectF(x, y, w, S(18)); y += S(22);
    EL.seg = RectF(x, y, w, S(38)); y += S(50);
    EL.nChips = 0; EL.lCtx = EL.bCtx = RectF();
    int t = g_ed.type;
    if (t != T_DAILY) {
        EL.lCtx = RectF(x, y, w, S(18)); y += S(22);
        if (t == T_ONCE) {
            EL.bCtx = RectF(x, y, S(150), S(40)); REAL cx = x + S(160), cw = (w - S(160) - S(12)) / 3;
            for (int i = 0; i < 3; i++) EL.chips[i] = RectF(cx + i * (cw + S(6)), y + S(4), cw, S(32));
            EL.nChips = 3;
        } else if (t == T_WEEKLY) {
            REAL bw = S(74), cw = (w - bw - S(8) - 6 * S(5)) / 7;
            for (int i = 0; i < 7; i++) EL.chips[i] = RectF(x + i * (cw + S(5)), y + S(2), cw, S(36));
            EL.chips[7] = RectF(x + w - bw, y + S(2), bw, S(36)); EL.nChips = 8;
        } else if (t == T_MONTHLY) EL.bCtx = RectF(x, y, S(90), S(40));
        else EL.bCtx = RectF(x, y, S(120), S(40));
        y += S(52);
    }
    EL.lTime = RectF(x, y, w, S(18)); y += S(22);
    EL.lblFrom = RectF(x, y, S(18), S(40)); EL.bFrom = RectF(x + S(20), y, S(96), S(40));
    EL.lblTo = RectF(x + S(128), y, S(26), S(40)); EL.bTo = RectF(x + S(156), y, S(96), S(40)); y += S(52);
    EL.lSubs = RectF(x, y, w, S(18)); y += S(22);
    REAL by = H - pad - S(40);
    EL.save = RectF(x + w - S(130), by, S(130), S(40)); EL.cancel = RectF(x + w - S(130) - S(10) - S(116), by, S(116), S(40));
    EL.del = g_ed.id ? RectF(x, by, S(100), S(40)) : RectF();
    REAL bottom = by - S(10);
    EL.err = RectF(x, bottom - S(22), w, S(22)); bottom -= S(26);
    if (t != T_ONCE) { EL.now = RectF(x, bottom - S(34), w, S(34)); bottom -= S(40); } else EL.now = RectF();
    EL.bSubs = RectF(x, y, w, max(S(64), bottom - y));
    // нативні поля
    auto place = [&](int e, RectF b, bool show, bool multi = false) {
        if (!show || g_page != P_EDIT) { ShowWindow(g_edits[e], SW_HIDE); return; }
        int eh = Si(22);
        RECT r = multi ? RECT{ (LONG)(b.X + S(12)), (LONG)(b.Y + S(9)), (LONG)(b.GetRight() - S(8)), (LONG)(b.GetBottom() - S(8)) }
                       : RECT{ (LONG)(b.X + S(12)), (LONG)(b.Y + (b.Height - eh) / 2), (LONG)(b.GetRight() - S(10)), (LONG)(b.Y + (b.Height - eh) / 2 + eh) };
        SetWindowPos(g_edits[e], NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    };
    place(E_TITLE, EL.bTitle, true);
    place(E_DATE, EL.bCtx, t == T_ONCE); place(E_DAY, EL.bCtx, t == T_MONTHLY); place(E_YDATE, EL.bCtx, t == T_YEARLY);
    place(E_FROM, EL.bFrom, true); place(E_TO, EL.bTo, true); place(E_SUBS, EL.bSubs, true, true);
}
static void DrawField(Graphics &g, RectF r, int e) {
    bool f = g_focusEdit == e;
    FillRR(g, r, S(9), T.input); StrokeRR(g, r, S(9), f ? T.accent : T.inputBorder, f ? S(1.6f) : S(1));
    AddHit(r, A_FIELD, e);
}
static void PaintEditor(Graphics &g, REAL W, REAL H) {
    (void)W; (void)H;
    RectF back(EL.header.X - S(6), EL.header.Y, S(36), S(36));
    if (Hov(A_CANCEL, 1)) FillRR(g, back, S(8), T.titleHover);
    Icon(g, I_BACK, back.X + S(18), back.Y + S(18), S(16), T.text, S(2)); AddHit(back, A_CANCEL, 1);
    Text(g, g_ed.id ? L"Редагування задачі" : L"Нова задача", fH1, T.text, RectF(EL.header.X + S(36), EL.header.Y, EL.header.Width - S(36), S(36)));
    auto label = [&](RectF r, const wchar_t *s) { Text(g, s, fSmallB, T.muted, r); };
    label(EL.lTitle, L"ЩО ТРЕБА ЗРОБИТИ"); DrawField(g, EL.bTitle, E_TITLE);
    label(EL.lType, L"ПОВТОРЕННЯ");
    Segmented(g, EL.seg, { L"Один раз", L"Щодня", L"Щотижня", L"Щомісяця", L"Щороку" }, g_ed.type, A_TYPE, fSmallB);
    int t = g_ed.type;
    if (t == T_ONCE) {
        label(EL.lCtx, L"ДАТА (НЕОБОВ'ЯЗКОВО)"); DrawField(g, EL.bCtx, E_DATE);
        const wchar_t *cn[3] = { L"Сьогодні", L"Завтра", L"Без дати" };
        for (int i = 0; i < 3; i++) { FillRR(g, EL.chips[i], S(16), Hov(A_DCHIP, i) ? T.hover : T.chip); if (Hov(A_DCHIP, i)) StrokeRR(g, EL.chips[i], S(16), T.border);
            Text(g, cn[i], fSmall, T.text, EL.chips[i], AL_C); AddHit(EL.chips[i], A_DCHIP, i); }
    } else if (t == T_WEEKLY) {
        label(EL.lCtx, L"ДНІ ТИЖНЯ");
        for (int i = 0; i < 7; i++) {
            bool on = (g_ed.mask >> i) & 1; RectF r = EL.chips[i];
            FillRR(g, r, S(9), on ? (Hov(A_DOW, i) ? T.accentHover : T.accent) : (Hov(A_DOW, i) ? T.hover : T.chip));
            if (!on && Hov(A_DOW, i)) StrokeRR(g, r, S(9), T.border);
            Text(g, DOW_C[i], fSmallB, on ? T.onAccent : (i >= 5 ? T.danger : T.text), r, AL_C); AddHit(r, A_DOW, i);
        }
        RectF r = EL.chips[7]; FillRR(g, r, S(9), Hov(A_WORKDAYS) ? T.hover : T.chip); StrokeRR(g, r, S(9), T.border);
        Text(g, L"Будні", fSmallB, T.text, r, AL_C); AddHit(r, A_WORKDAYS);
    } else if (t == T_MONTHLY) {
        label(EL.lCtx, L"ЧИСЛО МІСЯЦЯ (1–31)"); DrawField(g, EL.bCtx, E_DAY);
        Text(g, L"якщо в місяці менше днів — в останній день", fSmall, T.muted, RectF(EL.bCtx.GetRight() + S(12), EL.bCtx.Y, EL.lCtx.Width - EL.bCtx.Width - S(12), EL.bCtx.Height));
    } else if (t == T_YEARLY) {
        label(EL.lCtx, L"ДАТА (ДД.ММ)"); DrawField(g, EL.bCtx, E_YDATE);
        Text(g, L"дні народження, річниці, щорічні звіти", fSmall, T.muted, RectF(EL.bCtx.GetRight() + S(12), EL.bCtx.Y, EL.lCtx.Width - EL.bCtx.Width - S(12), EL.bCtx.Height));
    }
    label(EL.lTime, L"ЧАС (НЕОБОВ'ЯЗКОВО)");
    Text(g, L"з", fBody, T.muted, EL.lblFrom); DrawField(g, EL.bFrom, E_FROM);
    Text(g, L"до", fBody, T.muted, EL.lblTo, AL_C); DrawField(g, EL.bTo, E_TO);
    Text(g, L"нагадаю в цей час", fSmall, T.muted, RectF(EL.bTo.GetRight() + S(12), EL.bTo.Y, EL.lTime.GetRight() - EL.bTo.GetRight() - S(12), EL.bTo.Height));
    label(EL.lSubs, L"ПІДЗАДАЧІ — КОЖНА З НОВОГО РЯДКА (НЕОБОВ'ЯЗКОВО)"); DrawField(g, EL.bSubs, E_SUBS);
    if (EL.now.Width > 0) {
        RectF tg(EL.now.X, EL.now.Y + S(6), S(42), S(24)); Toggle(g, tg, g_ed.showNow, Hov(A_NOW));
        Text(g, L"Показати вже зараз, не чекати наступного разу", fBody, T.text, RectF(tg.GetRight() + S(10), EL.now.Y, EL.now.Width - S(52), EL.now.Height));
        AddHit(EL.now, A_NOW);
    }
    if (!g_ed.error.empty()) Text(g, g_ed.error, fSmallB, T.danger, EL.err);
    Button(g, EL.save, g_ed.id ? L"Зберегти" : L"Додати", A_SAVE, 0, I_CHECK);
    Button(g, EL.cancel, L"Скасувати", A_CANCEL, 1);
    if (EL.del.Width > 0) Button(g, EL.del, L"Видалити", A_DELETE, 2);
}

// ============================================================ список задач
struct Row { bool header; int st; Task *t; std::wstring label; Color col; REAL h; };
static std::vector<Chip> TaskChips(const Task &t, int st, bool allView) {
    std::vector<Chip> c; bool act = IsActive(t);
    std::wstring tr = TimeRange(t);
    if (!tr.empty()) {
        Color col = T.muted; bool tint = false;
        if (act && st == ST_NOW) { col = T.accent; tint = true; } else if (act && st == ST_OVERDUE && TaskDay(t) == g_today) { col = T.danger; tint = true; }
        c.push_back({ I_CLOCK, tr, col, tint });
    }
    if (t.type == T_ONCE) {
        if (t.due) {
            std::wstring s; Color col = T.muted; bool tint = false;
            if (t.due < g_today) { s = L"прострочено, " + DateShort(t.due); col = T.danger; tint = true; }
            else if (t.due == g_today) { s = L"сьогодні"; col = T.warn; tint = true; }
            else if (t.due == g_today + 1) s = L"завтра";
            else s = L"до " + DateShort(t.due);
            c.push_back({ I_CAL, s, col, tint });
        }
    } else {
        c.push_back({ I_REPEAT, RepeatDesc(t), T.muted, false });
        if (act) { int occ = PrevOcc(t, g_today); if (occ < g_today) c.push_back({ I_CAL, L"з " + DateShort(occ), T.danger, true }); }
        else if (allView) c.push_back({ I_CAL, L"наступна: " + DateShort(NextOcc(t, g_today)), T.muted, false });
    }
    if (!t.subs.empty()) { int d = act ? SubsDone(t) : 0; c.push_back({ I_LIST, Fmt(L"%d/%d", d, (int)t.subs.size()), d == (int)t.subs.size() ? T.success : T.muted, false }); }
    return c;
}
static REAL CardH(const Task &t, bool hasChips) { return (hasChips ? S(70) : S(50)) + (t.subs.empty() ? 0 : t.subs.size() * S(30) + S(4)); }
static void BuildRows(std::vector<Row> &rows) {
    rows.clear();
    std::vector<Task *> v; for (auto &t : g_tasks) if (g_tab == 1 || IsActive(t)) v.push_back(&t);
    if (g_tab == 0) {
        auto key = [](Task *t) { int tf = t->tFrom >= 0 ? t->tFrom : (t->tTo >= 0 ? t->tTo : 2000); return (long long)TaskDay(*t) * 4000 + tf; };
        std::stable_sort(v.begin(), v.end(), [&](Task *a, Task *b) { long long ka = key(a), kb = key(b); return ka != kb ? ka < kb : a->id < b->id; });
        const wchar_t *names[5] = { L"ПРОСТРОЧЕНО", L"ЗАРАЗ", L"СЬОГОДНІ", L"ЗГОДОМ", L"БЕЗ ТЕРМІНУ" };
        Color cols[5] = { T.danger, T.accent, T.muted, T.muted, T.muted };
        for (int st = 0; st < 5; st++) {
            int cnt = 0; for (auto t : v) cnt += TStatus(*t) == st;
            if (!cnt) continue;
            rows.push_back({ true, st, NULL, Fmt(L"%ls  ·  %d", names[st], cnt), cols[st], S(34) });
            for (auto t : v) if (TStatus(*t) == st) rows.push_back({ false, st, t, L"", Color(), CardH(*t, !TaskChips(*t, st, false).empty()) + S(8) });
        }
    } else {
        std::stable_sort(v.begin(), v.end(), [](Task *a, Task *b) { return a->type != b->type ? a->type < b->type : lstrcmpiW(a->text.c_str(), b->text.c_str()) < 0; });
        const wchar_t *names[T_COUNT] = { L"ОДНОРАЗОВІ", L"ЩОДНЯ", L"ЩОТИЖНЯ", L"ЩОМІСЯЦЯ", L"ЩОРОКУ" };
        for (int ty = 0; ty < T_COUNT; ty++) {
            int cnt = 0; for (auto t : v) cnt += t->type == ty;
            if (!cnt) continue;
            rows.push_back({ true, ty, NULL, Fmt(L"%ls  ·  %d", names[ty], cnt), T.muted, S(34) });
            for (auto t : v) if (t->type == ty) rows.push_back({ false, TStatus(*t), t, L"", Color(), CardH(*t, !TaskChips(*t, TStatus(*t), true).empty()) + S(8) });
        }
    }
}
static void PaintCard(Graphics &g, Task &t, int st, RectF r, RectF clip) {
    bool act = IsActive(t), hv = (g_hAct == A_CARD || g_hAct == A_CHECK || g_hAct == A_SUB) && g_hA == t.id;
    FillRR(g, r, S(12), hv ? T.hover : T.surface);
    if (!T.dark) StrokeRR(g, r, S(12), T.border);
    if (act && g_tab == 0 && (st == ST_OVERDUE || st == ST_NOW)) FillRR(g, RectF(r.X + S(1), r.Y + S(14), S(3.5f), r.Height - S(28)), S(2), st == ST_OVERDUE ? T.danger : T.accent);
    auto addHit = [&](RectF h, int act2, int a, int b) { RectF i; if (RectF::Intersect(i, h, clip)) AddHit(i, act2, a, b); };
    addHit(r, A_CARD, t.id, 0);
    REAL cy = r.Y + S(25), cx = r.X + S(26);
    if (act) {
        CheckCircle(g, cx, cy, S(10.5f), false, Hov(A_CHECK, t.id), act && st == ST_OVERDUE && g_tab == 0 ? T.danger : T.muted);
        addHit(RectF(cx - S(18), cy - S(18), S(36), S(36)), A_CHECK, t.id, 0);
    } else Icon(g, I_REPEAT, cx, cy, S(16), A(T.muted, 160), S(1.6f));
    std::vector<Chip> chips = TaskChips(t, st, g_tab == 1);
    Text(g, t.text, fBody, act ? T.text : T.muted, RectF(r.X + S(48), r.Y + S(13), r.Width - S(62), S(24)));
    REAL y = r.Y + S(50);
    if (!chips.empty()) { DrawChips(g, chips, r.X + S(48), r.Y + S(40), r.GetRight() - S(12)); y = r.Y + S(70); }
    for (size_t i = 0; i < t.subs.size(); i++) {
        Sub &s = t.subs[i]; bool done = act && SubDone(t, s);
        REAL sy = y + i * S(30) + S(15), sx = r.X + S(58);
        RectF row(r.X + S(40), sy - S(14), r.Width - S(52), S(28));
        if (act && Hov(A_SUB, t.id, (int)i)) FillRR(g, row, S(7), T.dark ? A(T.chip, 200) : T.chip);
        if (act) { CheckCircle(g, sx, sy, S(8), done, Hov(A_SUB, t.id, (int)i), T.muted); addHit(row, A_SUB, t.id, (int)i); }
        else { SolidBrush b(T.muted); g.FillEllipse(&b, sx - S(2.5f), sy - S(2.5f), S(5), S(5)); }
        Text(g, s.text, done ? fStrike : fSubItem, done ? T.muted : T.text, RectF(sx + S(16), sy - S(12), r.GetRight() - sx - S(30), S(24)));
    }
}
static void PaintList(Graphics &g, REAL W, REAL H) {
    REAL pad = S(16), y0 = S(44);
    // заголовок з датою
    int yy, mm, dd; CivilFromDays(g_today, &yy, &mm, &dd);
    Text(g, Fmt(L"%ls, %d %ls", DOW_F[Dow(g_today)], dd, MON_G[mm - 1]), fH1, T.text, RectF(pad + S(2), y0, W - 2 * pad - S(130), S(32)));
    int n = ActiveCount(), od = OverdueCount();
    std::wstring sub = n ? Fmt(L"До виконання: %d", n) : L"Усе виконано — так тримати!";
    Text(g, sub, fSubt, T.muted, RectF(pad + S(2), y0 + S(32), W - 2 * pad - S(130) - (od ? S(0) : 0), S(20)));
    if (od) {
        REAL sw = TextW(g, sub, fSubt);
        Text(g, Fmt(L"  ·  прострочено: %d", od), fSubt, T.danger, RectF(pad + S(2) + sw, y0 + S(32), W - 2 * pad - S(130) - sw, S(20)));
    }
    Button(g, RectF(W - pad - S(118), y0 + S(8), S(118), S(38)), L"Задача", A_ADD, 0, I_PLUS);
    Segmented(g, RectF(pad, y0 + S(64), W - 2 * pad, S(36)), { Fmt(L"Поточні  %d", n), Fmt(L"Усі задачі  %d", (int)g_tasks.size()) }, g_tab, A_TAB, fSmallB);
    // список
    REAL top = y0 + S(112), bottom = H - S(6);
    g_viewTop[P_LIST] = top; g_viewH[P_LIST] = bottom - top;
    std::vector<Row> rows; BuildRows(rows);
    REAL total = S(8); for (auto &r : rows) total += r.h;
    g_contentH[P_LIST] = total;
    g_scroll[P_LIST] = max(0.0f, min(g_scroll[P_LIST], total - (bottom - top)));
    RectF clip(0, top, W, bottom - top);
    g.SetClip(clip);
    REAL y = top - g_scroll[P_LIST];
    if (rows.empty()) {
        REAL cy = top + (bottom - top) * 0.36f;
        SolidBrush b(A(T.success, T.dark ? 40 : 28)); g.FillEllipse(&b, W / 2 - S(36), cy - S(36), S(72), S(72));
        Icon(g, I_CHECK, W / 2, cy, S(34), T.success, S(3.5f));
        Text(g, g_tab == 0 ? L"Усе виконано!" : L"Задач ще немає", fH1, T.text, RectF(0, cy + S(50), W, S(32)), AL_C);
        Text(g, L"Натисни «+ Задача», щоб додати нову", fSubt, T.muted, RectF(0, cy + S(84), W, S(22)), AL_C);
    }
    for (auto &r : rows) {
        if (y + r.h >= top && y <= bottom) {
            if (r.header) {
                if (r.col.GetValue() != T.muted.GetValue()) { SolidBrush b(r.col); g.FillEllipse(&b, pad + S(3), y + S(18) - S(3.5f), S(7), S(7)); }
                Text(g, r.label, fSmallB, r.col, RectF(pad + (r.col.GetValue() != T.muted.GetValue() ? S(16) : S(3)), y + S(8), W - 2 * pad, S(20)));
            } else PaintCard(g, *r.t, r.st, RectF(pad, y, W - 2 * pad, r.h - S(8)), clip);
        }
        y += r.h;
    }
    g.ResetClip();
    // тонкий скролбар
    if (total > bottom - top) {
        REAL vh = bottom - top, th = max(S(36), vh * vh / total), ty = top + (vh - th) * g_scroll[P_LIST] / (total - vh);
        RectF tr(W - S(9), ty, S(Hov(A_THUMB) || g_dragThumb ? 6 : 4), th);
        FillRR(g, tr, S(3), A(T.muted, Hov(A_THUMB) || g_dragThumb ? 200 : 110));
        AddHit(RectF(W - S(14), ty, S(14), th), A_THUMB);
    }
}

// ============================================================ налаштування
static void PaintSettings(Graphics &g, REAL W, REAL H) {
    REAL pad = S(16), y0 = S(44);
    RectF back(pad - S(6), y0, S(36), S(36));
    if (Hov(A_BACK)) FillRR(g, back, S(8), T.titleHover);
    Icon(g, I_BACK, back.X + S(18), back.Y + S(18), S(16), T.text, S(2)); AddHit(back, A_BACK);
    Text(g, L"Налаштування", fH1, T.text, RectF(pad + S(34), y0, W - 2 * pad, S(36)));
    REAL top = y0 + S(46), bottom = H - S(4);
    g_viewTop[P_SETTINGS] = top; g_viewH[P_SETTINGS] = bottom - top;
    g_scroll[P_SETTINGS] = max(0.0f, min(g_scroll[P_SETTINGS], g_contentH[P_SETTINGS] - (bottom - top)));
    RectF clip(0, top, W, bottom - top); g.SetClip(clip);
    size_t hitStart = g_hits.size();
    REAL y = top + S(4) - g_scroll[P_SETTINGS], cw = W - 2 * pad, ix = pad + S(16), iw = cw - S(32);
    auto section = [&](const wchar_t *title, REAL h) { Text(g, title, fSmallB, T.muted, RectF(pad + S(4), y, cw, S(22))); y += S(26);
        RectF r(pad, y, cw, h); FillRR(g, r, S(12), T.surface); if (!T.dark) StrokeRR(g, r, S(12), T.border); return r; };
    auto sep = [&](REAL yy) { SolidBrush b(T.border); g.FillRectangle(&b, ix, yy, iw, S(1)); };
    auto toggleRow = [&](RectF row, const wchar_t *t1, const wchar_t *t2, bool on, int idx, bool enabled = true) {
        RectF tg(row.GetRight() - S(46), row.Y + (row.Height - S(24)) / 2, S(46), S(24));
        Toggle(g, tg, on, Hov(A_TOGGLE, idx), enabled);
        Color tc = enabled ? T.text : T.muted;
        if (t2) { Text(g, t1, fBody, tc, RectF(row.X, row.Y + S(9), row.Width - S(56), S(22))); Text(g, t2, fSmall, T.muted, RectF(row.X, row.Y + S(31), row.Width - S(56), S(18))); }
        else Text(g, t1, fBody, tc, RectF(row.X, row.Y, row.Width - S(56), row.Height));
        if (enabled) AddHit(row, A_TOGGLE, idx);
    };
    // Вигляд
    RectF c = section(L"ВИГЛЯД", S(150));
    Text(g, L"Тема", fBody, T.text, RectF(ix, c.Y + S(12), iw, S(22)));
    Segmented(g, RectF(ix, c.Y + S(38), iw, S(36)), { L"Світла", L"Темна", L"Системна" }, g_theme, A_THEME, fSmallB);
    sep(c.Y + S(86));
    Text(g, L"Прозорість вікна", fBody, T.text, RectF(ix, c.Y + S(96), iw - S(60), S(22)));
    Text(g, Fmt(L"%d%%", g_opacity), fBodyB, T.accent, RectF(ix, c.Y + S(96), iw, S(22)), AL_R);
    RectF track(ix + S(4), c.Y + S(128), iw - S(8), S(4)); g_sliderTrack = track;
    REAL f = (g_opacity - 30) / 70.0f, kx = track.X + track.Width * f;
    FillRR(g, track, S(2), T.chip); FillRR(g, RectF(track.X, track.Y, kx - track.X, track.Height), S(2), T.accent);
    { SolidBrush kb(T.surface); Pen kp(T.accent, S(2.5f)); REAL kr = (Hov(A_SLIDER) || g_dragSlider) ? S(9) : S(8);
      g.FillEllipse(&kb, kx - kr, track.Y + S(2) - kr, kr * 2, kr * 2); g.DrawEllipse(&kp, kx - kr, track.Y + S(2) - kr, kr * 2, kr * 2); }
    AddHit(RectF(ix - S(4), c.Y + S(114), iw + S(8), S(30)), A_SLIDER);
    y = c.GetBottom() + S(18);
    // Нагадування
    c = section(L"НАГАДУВАННЯ", S(156));
    Text(g, L"Нагадувати про невиконані задачі", fBody, T.text, RectF(ix, c.Y + S(12), iw, S(22)));
    std::vector<std::wstring> ri(REMIND_TXT, REMIND_TXT + REMIND_N);
    Segmented(g, RectF(ix, c.Y + S(38), iw, S(36)), ri, g_remindIdx, A_REMIND, fSmallB);
    sep(c.Y + S(86));
    toggleRow(RectF(ix, c.Y + S(90), iw, S(60)), L"Виводити вікно на передній план", L"під час нагадування (не у режимі віджета)", g_popup, 0);
    y = c.GetBottom() + S(18);
    // Розміщення
    c = section(L"РОЗМІЩЕННЯ ТА ЗАПУСК", S(60 * 3 + 56 + 3));
    toggleRow(RectF(ix, c.Y, iw, S(60)), L"Закріпити на робочому столі", L"віджет під усіма вікнами, без кнопки на панелі задач", g_widget, 1);
    sep(c.Y + S(60));
    toggleRow(RectF(ix, c.Y + S(61), iw, S(60)), L"Завжди поверх інших вікон", g_widget ? L"недоступно в режимі віджета" : L"вікно не ховається за іншими", g_topmost && !g_widget, 2, !g_widget);
    sep(c.Y + S(121));
    toggleRow(RectF(ix, c.Y + S(122), iw, S(60)), L"Запускати разом з Windows", L"автозавантаження при вході в систему", AutorunEnabled(), 3);
    sep(c.Y + S(182));
    RectF sc(ix - S(8), c.Y + S(189), iw + S(16), S(44));
    if (Hov(A_SHORTCUT)) FillRR(g, sc, S(8), T.hover);
    Icon(g, I_LINK, sc.X + S(18), sc.Y + S(22), S(14), T.accent, S(1.8f));
    Text(g, L"Створити ярлик на робочому столі", fBody, T.accent, RectF(sc.X + S(36), sc.Y, sc.Width - S(40), sc.Height));
    AddHit(sc, A_SHORTCUT);
    y = c.GetBottom() + S(16);
    Text(g, std::wstring(L"Файл із задачами: ") + g_dataPath, fSmall, T.muted, RectF(pad + S(4), y, cw - S(8), S(36)), AL_L, true);
    y += S(44);
    Text(g, L"InfiniTask 2.0  ·  Ctrl+N — нова задача, Ctrl+Z — повернути", fSmall, T.muted, RectF(pad + S(4), y, cw, S(18)));
    y += S(30);
    g_contentH[P_SETTINGS] = y + g_scroll[P_SETTINGS] - top;
    g.ResetClip();
    for (size_t i = hitStart; i < g_hits.size(); i++) { RectF r; if (!RectF::Intersect(r, g_hits[i].r, clip)) g_hits[i].r = RectF(); else g_hits[i].r = r; }
}

// ============================================================ кадр
static void PaintTitleBar(Graphics &g, REAL W) {
    REAL h = S(40);
    // логотип
    RectF logo(S(14), S(11), S(18), S(18));
    { LinearGradientBrush lg(PointF(logo.X, logo.Y), PointF(logo.GetRight(), logo.GetBottom()), Hex(0x2F6FEB), Hex(0x7C4DFF));
      GraphicsPath lp; RoundPath(lp, logo, S(5)); g.FillPath(&lg, &lp); }
    Icon(g, I_INF, logo.X + S(9), logo.Y + S(9), S(14), T.onAccent, S(1.9f));
    Text(g, APP_NAME, fCaption, T.muted, RectF(S(40), 0, S(200), h));
    REAL bw = S(44), x = W - bw;
    struct B { int act, icon; } bs[4] = { { A_CLOSE, I_CLOSE }, { A_MIN, I_MIN }, { A_PIN, I_PIN }, { A_SETTINGS, I_GEAR } };
    for (auto &b : bs) {
        if (b.act == A_MIN && g_widget) continue;
        RectF r(x, 0, bw, h);
        bool hv = Hov(b.act);
        if (hv) { if (b.act == A_CLOSE) { SolidBrush br(Hex(0xE81123)); g.FillRectangle(&br, r); } else FillRR(g, RectF(r.X + S(4), r.Y + S(4), r.Width - S(8), r.Height - S(8)), S(8), T.titleHover); }
        bool active = (b.act == A_PIN && g_widget) || (b.act == A_SETTINGS && g_page == P_SETTINGS);
        Color c = b.act == A_CLOSE && hv ? Hex(0xFFFFFF) : active ? T.accent : T.muted;
        Icon(g, b.icon, r.X + bw / 2, h / 2, b.icon == I_GEAR ? S(17) : S(14), c, S(1.5f), active && b.act == A_PIN);
        AddHit(r, b.act);
        x -= bw;
    }
}
static void PaintToast(Graphics &g, REAL W, REAL H) {
    if (!g_toastUntil || GetTickCount() > g_toastUntil) { g_toastUntil = 0; return; }
    REAL w = min(W - S(24), S(430)), h = S(46), x = (W - w) / 2, y = H - h - S(14);
    FillRR(g, RectF(x, y + S(2), w, h), S(12), Color(T.dark ? 0 : 40, 0, 0, 0));
    FillRR(g, RectF(x, y, w, h), S(12), T.toastBg);
    REAL uw = g_undo.active ? S(116) : 0;
    Text(g, g_toastText, fBody, T.toastText, RectF(x + S(16), y, w - S(28) - uw, h));
    if (g_undo.active) {
        RectF ur(x + w - uw - S(6), y + S(6), uw, h - S(12));
        if (Hov(A_UNDO)) FillRR(g, ur, S(8), A(T.accent, 50));
        Color uc = T.dark ? Hex(0x2F6FEB) : Hex(0x7FB0FF);
        Icon(g, I_UNDO, ur.X + S(18), ur.Y + ur.Height / 2, S(14), uc, S(1.8f));
        Text(g, L"Повернути", fBodyB, uc, RectF(ur.X + S(32), ur.Y, uw - S(34), ur.Height));
        AddHit(ur, A_UNDO);
    }
}
static void Paint(HDC hdc) {
    RECT rc; GetClientRect(g_wnd, &rc); int W = rc.right, H = rc.bottom; if (W <= 0 || H <= 0) return;
    if (!g_dib || g_dibW != W || g_dibH != H) {
        if (g_dib) DeleteObject(g_dib);
        BITMAPINFO bi = {}; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
        g_dib = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, &g_bits, NULL, 0); g_dibW = W; g_dibH = H;
        if (!g_memdc) g_memdc = CreateCompatibleDC(hdc);
        SelectObject(g_memdc, g_dib);
    }
    UpdateNow();
    g_hits.clear();
    {
        Bitmap bmp(W, H, W * 4, PixelFormat32bppPARGB, (BYTE *)g_bits);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias); g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.Clear(T.bg);
        PaintTitleBar(g, (REAL)W);
        if (g_page == P_LIST) PaintList(g, (REAL)W, (REAL)H);
        else if (g_page == P_EDIT) PaintEditor(g, (REAL)W, (REAL)H);
        else PaintSettings(g, (REAL)W, (REAL)H);
        PaintToast(g, (REAL)W, (REAL)H);
        if (g_widget || !T.dark) { }
    }
    BitBlt(hdc, 0, 0, W, H, g_memdc, 0, 0, SRCCOPY);
}

// ============================================================ дії
static void SetPage(int p) { if (g_page == P_EDIT && p != P_EDIT) { for (auto e : g_edits) ShowWindow(e, SW_HIDE); SetFocus(g_wnd); } g_page = p; InvalidateRect(g_wnd, NULL, FALSE); }
static void ApplyThemeAll() { LoadTheme(); ApplyDwm(); for (auto e : g_edits) InvalidateRect(e, NULL, TRUE); InvalidateRect(g_wnd, NULL, FALSE); }
static void SetWidget(bool on) { SaveRect(); g_widget = on; ApplyWidget(false); SaveData(); }
static void OnAction(const Hit &h) {
    switch (h.act) {
    case A_CLOSE: SendMessageW(g_wnd, WM_CLOSE, 0, 0); break;
    case A_MIN: ShowWindow(g_wnd, SW_MINIMIZE); break;
    case A_PIN: SetWidget(!g_widget); break;
    case A_SETTINGS: SetPage(g_page == P_SETTINGS ? P_LIST : P_SETTINGS); break;
    case A_BACK: SetPage(P_LIST); break;
    case A_ADD: OpenEditor(0); break;
    case A_TAB: g_tab = h.a; g_scroll[P_LIST] = 0; InvalidateRect(g_wnd, NULL, FALSE); break;
    case A_CHECK: CompleteTask(h.a); break;
    case A_SUB: ToggleSub(h.a, h.b); break;
    case A_CARD: OpenEditor(h.a); break;
    case A_UNDO: DoUndo(); break;
    case A_SAVE: SaveEditor(); break;
    case A_CANCEL: CloseEditor(); break;
    case A_DELETE: DeleteTask(g_ed.id); if (g_page == P_LIST) CloseEditor(); break;
    case A_TYPE: g_ed.type = h.a; g_ed.error.clear(); LayoutEditor(); InvalidateRect(g_wnd, NULL, FALSE); break;
    case A_DOW: g_ed.mask ^= 1 << h.a; InvalidateRect(g_wnd, NULL, FALSE); break;
    case A_WORKDAYS: g_ed.mask = g_ed.mask == 31 ? 127 : 31; InvalidateRect(g_wnd, NULL, FALSE); break;
    case A_NOW: g_ed.showNow = !g_ed.showNow; InvalidateRect(g_wnd, NULL, FALSE); break;
    case A_DCHIP: SetEditText(E_DATE, h.a == 0 ? DateStr(g_today) : h.a == 1 ? DateStr(g_today + 1) : L""); g_ed.error.clear(); InvalidateRect(g_wnd, NULL, FALSE); break;
    case A_FIELD: SetFocus(g_edits[h.a]); break;
    case A_THEME: g_theme = h.a; ApplyThemeAll(); SaveData(); break;
    case A_REMIND: g_remindIdx = h.a; g_minutes = 0; SaveData(); InvalidateRect(g_wnd, NULL, FALSE); break;
    case A_TOGGLE:
        if (h.a == 0) g_popup = !g_popup;
        else if (h.a == 1) { SetWidget(!g_widget); return; }
        else if (h.a == 2) { g_topmost = !g_topmost; ApplyZOrder(); }
        else if (h.a == 3) {
            bool on = !AutorunEnabled();
            if (!SetAutorun(on)) MessageBoxW(g_wnd, L"Не вдалося змінити автозапуск — можливо, це заборонено політикою безпеки.\n\n"
                L"Можна вручну покласти ярлик програми в папку «Автозавантаження».", APP_NAME, MB_ICONWARNING);
        }
        SaveData(); InvalidateRect(g_wnd, NULL, FALSE); break;
    case A_SHORTCUT: {
        std::wstring lnk = FolderPath(CSIDL_DESKTOPDIRECTORY) + L"\\InfiniTask.lnk";
        if (MakeShortcut(lnk, L"")) ShowToast(L"Ярлик створено на робочому столі");
        else MessageBoxW(g_wnd, L"Не вдалося створити ярлик на робочому столі.", APP_NAME, MB_ICONWARNING);
        break; }
    }
}
static void SetOpacityFromX(REAL x) {
    REAL f = (x - g_sliderTrack.X) / g_sliderTrack.Width; f = max(0.0f, min(1.0f, f));
    int v = (int)(30 + f * 70 + 0.5f); v = (v + 2) / 5 * 5; v = max(30, min(100, v));
    if (v != g_opacity) { g_opacity = v; ApplyOpacity(); InvalidateRect(g_wnd, NULL, FALSE); }
}
static void Remind(bool startup) {
    Refresh(); int n = ActiveCount();
    if (!n) return;
    std::vector<Task *> v; for (auto &t : g_tasks) if (IsActive(t)) v.push_back(&t);
    std::stable_sort(v.begin(), v.end(), [](Task *a, Task *b) { int sa = TStatus(*a), sb = TStatus(*b); return sa != sb ? sa < sb : TaskDay(*a) < TaskDay(*b); });
    std::wstring txt; int shown = 0;
    for (auto t : v) { if (shown == 5 || txt.size() > 200) break; std::wstring tr = TimeRange(*t);
        txt += L"• " + t->text.substr(0, 60) + (tr.empty() ? L"" : L"  (" + tr + L")") + L"\n"; shown++; }
    if ((int)v.size() > shown) txt += Fmt(L"…і ще %d", (int)v.size() - shown);
    int od = OverdueCount();
    Balloon(od ? Fmt(L"Невиконаних задач: %d (прострочено: %d)", n, od) : Fmt(L"Невиконаних задач: %d", n), txt);
    if (g_popup && !startup && !g_widget) ShowMain();
}
static void OnTick() {
    int prevDay = g_today; UpdateNow();
    int abs = g_today * 1440 + g_nowMin;
    if (!g_lastAbsMin) g_lastAbsMin = abs;
    if (abs == g_lastAbsMin && prevDay == g_today) { if (g_toastUntil && GetTickCount() > g_toastUntil) { g_toastUntil = 0; InvalidateRect(g_wnd, NULL, FALSE); } return; }
    int from = g_lastAbsMin, delta = abs - from; g_lastAbsMin = abs;
    bool timed = false;
    if (delta > 0 && delta < 180) {
        for (auto &t : g_tasks) {
            if (!IsActive(t) || TaskDay(t) != g_today) continue;
            int s = g_today * 1440;
            if (t.tFrom >= 0 && from < s + t.tFrom && s + t.tFrom <= abs) { Balloon(L"Час для задачі  " + TimeRange(t), t.text); timed = true; }
            else if (t.tTo >= 0 && from < s + t.tTo && s + t.tTo <= abs) { Balloon(L"Час вийшов — задача не виконана", t.text + L"  (" + TimeRange(t) + L")"); timed = true; }
        }
    }
    Refresh();
    if (timed) { g_minutes = 0; if (g_popup && !g_widget) ShowMain(); return; }
    if (prevDay != g_today) { g_minutes = 0; Remind(false); return; }
    g_minutes += max(1, delta);
    if (REMIND_MIN[g_remindIdx] && g_minutes >= REMIND_MIN[g_remindIdx]) { g_minutes = 0; Remind(false); }
}

// ============================================================ віконна процедура
static WNDPROC g_editProc;
static LRESULT CALLBACK EditSub(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_SETFOCUS || m == WM_KILLFOCUS) {
        int id = GetDlgCtrlID(h) - 100; g_focusEdit = m == WM_SETFOCUS ? id : -1; InvalidateRect(g_wnd, NULL, FALSE);
    }
    if (m == WM_KEYDOWN && wp == 'A' && GetKeyState(VK_CONTROL) < 0) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
    return CallWindowProcW(g_editProc, h, m, wp, lp);
}
static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (g_msgTaskbarCreated && msg == g_msgTaskbarCreated) { TrayUpdate(true); return 0; }
    switch (msg) {
    case WM_CREATE: {
        g_wnd = h; ApplyDwm();
        g_hfont = CreateFontW(-Si(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        const wchar_t *cues[E_COUNT] = { L"Напр.: Відправити звіт", L"дд.мм.рррр", L"10", L"дд.мм", L"гг:хв", L"гг:хв", L"" };
        for (int i = 0; i < E_COUNT; i++) {
            DWORD st = WS_CHILD | WS_TABSTOP | ES_AUTOHSCROLL;
            if (i == E_SUBS) st = WS_CHILD | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN;
            if (i == E_DAY) st |= ES_NUMBER;
            g_edits[i] = CreateWindowExW(0, L"EDIT", L"", st, 0, 0, 10, 10, h, (HMENU)(INT_PTR)(100 + i), g_inst, NULL);
            SendMessageW(g_edits[i], WM_SETFONT, (WPARAM)g_hfont, FALSE);
            SendMessageW(g_edits[i], EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
            if (*cues[i]) SendMessageW(g_edits[i], 0x1501 /*EM_SETCUEBANNER*/, TRUE, (LPARAM)cues[i]);
            g_editProc = (WNDPROC)SetWindowLongPtrW(g_edits[i], GWLP_WNDPROC, (LONG_PTR)EditSub);
        }
        SendMessageW(g_edits[E_TITLE], EM_LIMITTEXT, 300, 0);
        SendMessageW(g_edits[E_SUBS], EM_LIMITTEXT, 6000, 0);
        TrayUpdate(true);
        SetTimer(h, 1, 15000, NULL);
        return 0; }
    case WM_NCCALCSIZE: if (wp) return 0; break;
    case WM_NCACTIVATE: return DefWindowProcW(h, msg, wp, -1);
    case WM_NCHITTEST: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; ScreenToClient(h, &p);
        RECT rc; GetClientRect(h, &rc); int b = Si(6);
        bool L = p.x < b, R = p.x >= rc.right - b, Tp = p.y < b, Bt = p.y >= rc.bottom - b;
        if (Tp && L) return HTTOPLEFT; if (Tp && R) return HTTOPRIGHT; if (Bt && L) return HTBOTTOMLEFT; if (Bt && R) return HTBOTTOMRIGHT;
        if (L) return HTLEFT; if (R) return HTRIGHT; if (Tp) return HTTOP; if (Bt) return HTBOTTOM;
        if (p.y < Si(40)) {
            const Hit *ht = HitAt((REAL)p.x, (REAL)p.y);
            return ht ? HTCLIENT : HTCAPTION;
        }
        return HTCLIENT; }
    case WM_GETMINMAXINFO: { MINMAXINFO *mm = (MINMAXINFO *)lp; mm->ptMinTrackSize.x = Si(400); mm->ptMinTrackSize.y = Si(560); return 0; }
    case WM_SIZE: if (g_page == P_EDIT) LayoutEditor(); InvalidateRect(h, NULL, FALSE); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); Paint(dc); EndPaint(h, &ps); return 0; }
    case WM_CTLCOLOREDIT: { HDC dc = (HDC)wp; SetTextColor(dc, T.text.ToCOLORREF()); SetBkColor(dc, T.input.ToCOLORREF()); return (LRESULT)g_inputBrush; }
    case WM_MOUSEMOVE: {
        REAL x = (REAL)GET_X_LPARAM(lp), y = (REAL)GET_Y_LPARAM(lp);
        if (g_dragThumb) {
            REAL vh = g_viewH[g_page], tot = g_contentH[g_page], th = max(S(36), vh * vh / tot);
            g_scroll[g_page] = g_dragS0 + (y - g_dragY0) * (tot - vh) / max(1.0f, vh - th); InvalidateRect(h, NULL, FALSE); return 0;
        }
        if (g_dragSlider) { SetOpacityFromX(x); return 0; }
        const Hit *ht = HitAt(x, y); int a = ht ? ht->act : 0, b = ht ? ht->a : 0, c = ht ? ht->b : 0;
        if (a != g_hAct || b != g_hA || c != g_hB) { g_hAct = a; g_hA = b; g_hB = c; InvalidateRect(h, NULL, FALSE); }
        TRACKMOUSEEVENT tme = { sizeof tme, TME_LEAVE, h, 0 }; TrackMouseEvent(&tme);
        return 0; }
    case WM_MOUSELEAVE: if (g_hAct) { g_hAct = g_hA = g_hB = 0; InvalidateRect(h, NULL, FALSE); } return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && (HWND)wp == h) {
            POINT p; GetCursorPos(&p); ScreenToClient(h, &p); const Hit *ht = HitAt((REAL)p.x, (REAL)p.y);
            SetCursor(LoadCursorW(NULL, ht && ht->act != A_FIELD && ht->act != A_THUMB ? IDC_HAND : (ht && ht->act == A_FIELD ? IDC_IBEAM : IDC_ARROW))); return TRUE;
        }
        break;
    case WM_LBUTTONDOWN: {
        REAL x = (REAL)GET_X_LPARAM(lp), y = (REAL)GET_Y_LPARAM(lp);
        const Hit *ht = HitAt(x, y);
        if (ht && ht->act == A_THUMB) { g_dragThumb = true; g_dragY0 = y; g_dragS0 = g_scroll[g_page]; SetCapture(h); return 0; }
        if (ht && ht->act == A_SLIDER) { g_dragSlider = true; SetCapture(h); SetOpacityFromX(x); return 0; }
        if (g_page != P_EDIT || !ht || ht->act != A_FIELD) SetFocus(h);
        if (ht) { Hit copy = *ht; OnAction(copy); }
        return 0; }
    case WM_LBUTTONUP: if (g_dragThumb || g_dragSlider) { g_dragThumb = g_dragSlider = false; ReleaseCapture(); SaveData(); InvalidateRect(h, NULL, FALSE); } return 0;
    case WM_RBUTTONUP: {
        const Hit *ht = HitAt((REAL)GET_X_LPARAM(lp), (REAL)GET_Y_LPARAM(lp));
        int id = 0; if (ht && (ht->act == A_CARD || ht->act == A_CHECK || ht->act == A_SUB)) id = ht->a;
        if (!id || g_page != P_LIST) return 0;
        Task *t = FindTask(id); if (!t) return 0;
        HMENU m = CreatePopupMenu();
        if (IsActive(*t)) AppendMenuW(m, MF_STRING, 1, L"Виконано");
        AppendMenuW(m, MF_STRING, 2, L"Редагувати…"); AppendMenuW(m, MF_STRING, 3, L"Видалити…");
        POINT p; GetCursorPos(&p);
        int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, h, NULL); DestroyMenu(m);
        if (cmd == 1) CompleteTask(id); else if (cmd == 2) OpenEditor(id); else if (cmd == 3) DeleteTask(id);
        return 0; }
    case WM_MOUSEWHEEL:
        if (g_page != P_EDIT) { g_scroll[g_page] -= GET_WHEEL_DELTA_WPARAM(wp) * S(64) / 120; if (g_scroll[g_page] < 0) g_scroll[g_page] = 0; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_KEYDOWN: {
        bool ctrl = GetKeyState(VK_CONTROL) < 0;
        if ((ctrl && wp == 'N') || wp == VK_INSERT) OpenEditor(0);
        else if (ctrl && wp == 'Z') DoUndo();
        else if (wp == VK_ESCAPE && g_page != P_LIST) SetPage(P_LIST);
        return 0; }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK && g_page == P_EDIT) { if (GetFocus() != g_edits[E_SUBS]) SaveEditor(); return 0; }
        if (LOWORD(wp) == IDCANCEL && g_page == P_EDIT) { CloseEditor(); return 0; }
        if (HIWORD(wp) == EN_CHANGE && !g_ed.error.empty()) { g_ed.error.clear(); InvalidateRect(h, NULL, FALSE); }
        switch (LOWORD(wp)) {
        case 901: ShowMain(); break;
        case 902: ShowMain(); OpenEditor(0); break;
        case 903: ShowMain(); SetWidget(!g_widget); break;
        case 904: g_exiting = true; SaveRect(); SaveData(); DestroyWindow(h); break;
        }
        return 0;
    case WM_TIMER:
        if (wp == 1) OnTick();
        else if (wp == 2) { KillTimer(h, 2); g_toastUntil = 0; InvalidateRect(h, NULL, FALSE); }
        return 0;
    case WM_WINDOWPOSCHANGING:
        if (g_widget) { WINDOWPOS *wp2 = (WINDOWPOS *)lp; wp2->hwndInsertAfter = HWND_BOTTOM; wp2->flags &= ~SWP_NOZORDER; }
        break;
    case WM_EXITSIZEMOVE: SaveRect(); SaveData(); return 0;
    case WM_SETTINGCHANGE:
        if (g_theme == 2 && lp && !lstrcmpW((LPCWSTR)lp, L"ImmersiveColorSet")) ApplyThemeAll();
        break;
    case WM_APP_TRAY:
        switch (LOWORD(lp)) {
        case WM_LBUTTONUP: case NIN_BALLOONUSERCLICK: ShowMain(); break;
        case WM_RBUTTONUP: case WM_CONTEXTMENU: {
            POINT pt; GetCursorPos(&pt); HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING | MF_DEFAULT, 901, L"Відкрити задачник");
            AppendMenuW(m, MF_STRING, 902, L"Нова задача…");
            AppendMenuW(m, MF_STRING | (g_widget ? MF_CHECKED : 0), 903, L"Закріпити на робочому столі");
            AppendMenuW(m, MF_SEPARATOR, 0, NULL);
            AppendMenuW(m, MF_STRING, 904, L"Вийти повністю");
            SetForegroundWindow(h); TrackPopupMenu(m, TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, NULL);
            PostMessageW(h, WM_NULL, 0, 0); DestroyMenu(m); break; }
        }
        return 0;
    case WM_APP_SHOW: ShowMain(); return 0;
    case WM_CLOSE:
        SaveRect(); SaveData();
        if (g_page == P_EDIT) CloseEditor();
        ShowWindow(h, SW_HIDE);
        if (!g_trayHintShown) { g_trayHintShown = true; Balloon(APP_NAME, L"Я працюю у треї біля годинника і нагадуватиму про задачі. Вийти — правий клік по значку."); }
        return 0;
    case WM_QUERYENDSESSION: SaveRect(); SaveData(); return TRUE;
    case WM_DESTROY: KillTimer(h, 1); Shell_NotifyIconW(NIM_DELETE, &g_nid); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR cmd, int show) {
    HANDLE mtx = CreateMutexW(NULL, TRUE, L"InfiniTask_SingleInstance_Mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) { HWND w = FindWindowW(APP_CLASS, NULL); if (w) PostMessageW(w, WM_APP_SHOW, 0, 0); return 0; }
    g_inst = hi;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES }; InitCommonControlsEx(&icc);
    GdiplusStartupInput gsi; ULONG_PTR gtok; GdiplusStartup(&gtok, &gsi, NULL);
    HDC sdc = GetDC(NULL); g_dpi = GetDeviceCaps(sdc, LOGPIXELSY); ReleaseDC(NULL, sdc);
    UpdateNow(); InitDataPath(); LoadData(); LoadTheme();
    g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    FontFamily ffr(L"Segoe UI"), ffs(L"Segoe UI Semibold");
    FontFamily *fr = ffr.IsAvailable() ? &ffr : NULL, *fs = ffs.IsAvailable() ? &ffs : fr;
    FontFamily *gen = const_cast<FontFamily *>(FontFamily::GenericSansSerif());
    if (!fr) { fr = gen; fs = gen; }
    fCaption = new Font(fr, S(13), FontStyleRegular, UnitPixel);
    fH1 = new Font(fs, S(21), FontStyleRegular, UnitPixel);
    fSubt = new Font(fr, S(13.5f), FontStyleRegular, UnitPixel);
    fBody = new Font(fr, S(15), FontStyleRegular, UnitPixel);
    fBodyB = new Font(fs, S(14.5f), FontStyleRegular, UnitPixel);
    fSmall = new Font(fr, S(12.5f), FontStyleRegular, UnitPixel);
    fSmallB = new Font(fs, S(12.5f), FontStyleRegular, UnitPixel);
    fSubItem = new Font(fr, S(14), FontStyleRegular, UnitPixel);
    fStrike = new Font(fr, S(14), FontStyleStrikeout, UnitPixel);
    fTitle = fCaption;

    WNDCLASSEXW wc = { sizeof wc };
    wc.style = CS_DBLCLKS; wc.lpfnWndProc = WndProc; wc.hInstance = hi; wc.lpszClassName = APP_CLASS;
    wc.hIcon = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    wc.hIconSm = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    RegisterClassExW(&wc);
    HWND h = CreateWindowExW(WS_EX_APPWINDOW, APP_CLASS, APP_NAME, (WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX) | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, Si(460), Si(680), NULL, NULL, hi, NULL);
    if (!h) return 1;
    ApplyWidget(true); ApplyOpacity(); Refresh();
    bool autostart = cmd && wcsstr(cmd, L"/autostart");
    if (!autostart || g_widget || ActiveCount()) { ShowWindow(h, autostart || g_widget ? SW_SHOWNOACTIVATE : show); ApplyZOrder(); UpdateWindow(h); }
    if (ActiveCount()) Remind(true);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (g_page == P_EDIT && IsDialogMessageW(h, &m)) continue;
        TranslateMessage(&m); DispatchMessageW(&m);
    }
    if (g_trayIcon) DestroyIcon(g_trayIcon);
    GdiplusShutdown(gtok); CoUninitialize();
    ReleaseMutex(mtx); CloseHandle(mtx);
    return 0;
}

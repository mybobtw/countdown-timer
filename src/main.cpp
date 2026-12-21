// main.cpp - 多組倒數計時器（Win32 / GDI，MSVC x64，/MT）
// 作者：嘸用  GitHub: https://github.com/mybobtw
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#include <windows.h>
#include <commdlg.h>
#include <cstdio>
#include <cwchar>
#include <string>
#include "timer_core.h"
#include "contrast.h"
#include "xmlcfg.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comdlg32.lib")

enum {
    ID_ADD = 100, ID_DEL, ID_FG, ID_BG, ID_MUTE, ID_FULL, ID_SEL, ID_SAVE,
    ID_CTR_BASE = 200,  // 每組 10 個 ID：+0 標籤 +1 時 +2 分 +3 秒 +4 開始 +5 暫停 +6 重設
    TIMER_ID = 1, TIMER_SAVED = 2
};
enum { K_LABEL, K_H, K_M, K_S, K_START, K_PAUSE, K_RESET, K_N };
static const int kUiPx = 18;  // 介面字型 18px

struct App {
    Config cfg;
    CounterState st[3];
    tick_t shown[3] = {~0ULL, ~0ULL, ~0ULL};
    HWND hwnd = nullptr;
    HWND ctl[3][K_N] = {};
    HWND gb[6] = {};
    HWND save = nullptr;  // 儲存按鈕
    HWND sel = nullptr;  // 組別下拉選單
    HFONT ui = nullptr;
    int dpi = 96;
    bool ready = false, busy = false;
    std::wstring cfgPath;
    const wchar_t* mono = L"Consolas";
} A;

static bool g_full = false;
static WINDOWPLACEMENT g_prev = {sizeof g_prev};
static void SetFullscreen(bool on);

static int S(int v) { return MulDiv(v, A.dpi, 96); }
static const wchar_t* kBtnText[6] = {L"新增", L"移除", L"數字色", L"背景色", L"", L""};

// ---------- 環境檢查：確認等寬字型存在，缺少則提示並退回 ----------
static int CALLBACK FontProbe(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) { *(bool*)p = true; return 0; }
static void CheckEnv() {
    HDC dc = GetDC(nullptr);
    LOGFONTW lf = {};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(lf.lfFaceName, L"Consolas");
    bool found = false;
    EnumFontFamiliesExW(dc, &lf, FontProbe, (LPARAM)&found, 0);
    ReleaseDC(nullptr, dc);
    if (!found) {
        A.mono = L"Courier New";
        MessageBoxW(nullptr,
            L"找不到 Consolas 字型，已改用 Courier New。\n\n"
            L"Consolas 屬於 Windows 內建字型，可執行以下指令修復系統檔案：\n    sfc /scannow",
            L"環境檢查", MB_OK | MB_ICONWARNING);
    }
}

// ---------- 版面 ----------
struct PanelRects { RECT digits, edit[4], chip[3], btn[3]; int rowY; };

static void ClientSize(int& w, int& h) {
    RECT rc; GetClientRect(A.hwnd, &rc); w = rc.right; h = rc.bottom;
}
static int ToolbarH() { return g_full ? S(54) : S(100); }  // 全螢幕時只留第一列
static int Cur() { return A.cfg.active; }

static PanelRects Layout() {
    int W, H; ClientSize(W, H);
    PanelRects r = {};
    int top = ToolbarH(), ph = H - top;
    int rowH = S(36), btnH = S(48), gap = S(4), m = S(8), eW = S(44), cW = S(26), bW = S(84);
    int y = top + ph - btnH - S(6), ey = y + (btnH - rowH) / 2;
    r.rowY = y;
    r.digits = {m, top + S(4), W - m, y - S(4)};
    int rowW = 3 * (eW + cW + gap) + 3 * (bW + gap) - gap;
    int x = (W - rowW) / 2; if (x < m) x = m;  // 控制列置中；名稱改在上方下拉選單編輯
    r.edit[0] = {0, 0, 0, 0};
    for (int k = 0; k < 3; k++) {
        r.edit[k + 1] = {x, ey, x + eW, ey + rowH}; x += eW;
        r.chip[k] = {x, ey, x + cW, ey + rowH}; x += cW + gap;
    }
    for (int k = 0; k < 3; k++) { r.btn[k] = {x, y, x + bW, y + btnH}; x += bW + gap; }
    return r;
}

static void Place(HWND h, const RECT& r) {
    SetWindowPos(h, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

static void DoLayout() {
    if (!A.ready) return;
    int W, H; ClientSize(W, H);
    int m = S(8), bh = S(38), y1 = S(8), y2 = S(54);
    // 第一列：[組別下拉選單][新增][移除]；第二列：[數字色][背景色][靜音][全螢幕]
    int bw1 = S(88), selW = W - m * 5 - bw1 * 3;
    RECT rs = {m, y1, m + selW, y1 + S(260)};  // 高度含下拉清單
    Place(A.sel, rs);
    Place(A.gb[0], RECT{m * 2 + selW, y1, m * 2 + selW + bw1, y1 + bh});
    Place(A.gb[1], RECT{m * 3 + selW + bw1, y1, m * 3 + selW + bw1 * 2, y1 + bh});
    Place(A.save, RECT{m * 4 + selW + bw1 * 2, y1, m * 4 + selW + bw1 * 3, y1 + bh});
    int n = 4, bw = (W - m * (n + 1)) / n;
    for (int k = 0; k < n; k++) {
        ShowWindow(A.gb[2 + k], g_full ? SW_HIDE : SW_SHOWNA);  // 全螢幕時隱藏：數字色、背景色、靜音、全螢幕
        Place(A.gb[2 + k], RECT{m + k * (bw + m), y2, m + k * (bw + m) + bw, y2 + bh});
    }
    PanelRects p = Layout();
    for (int i = 0; i < 3; i++) {
        bool vis = i == Cur() && i < A.cfg.count;  // 一次只顯示選取的一組
        for (int k = 0; k < K_N; k++) {
            ShowWindow(A.ctl[i][k], vis && k != K_LABEL ? SW_SHOWNA : SW_HIDE);  // 標籤輸入框隱藏，僅作資料儲存
            if (vis && k != K_LABEL) Place(A.ctl[i][k], k <= K_S ? p.edit[k] : p.btn[k - K_START]);
        }
    }
    InvalidateRect(A.hwnd, nullptr, FALSE);
}

static void MakeFont() {
    if (A.ui) DeleteObject(A.ui);
    A.ui = CreateFontW(-MulDiv(kUiPx, A.dpi, 96), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    for (int k = 0; k < 6; k++) if (A.gb[k]) SendMessageW(A.gb[k], WM_SETFONT, (WPARAM)A.ui, TRUE);
    if (A.save) SendMessageW(A.save, WM_SETFONT, (WPARAM)A.ui, TRUE);
    if (A.sel) {
        SendMessageW(A.sel, CB_LIMITTEXT, 12, 0);
        SendMessageW(A.sel, WM_SETFONT, (WPARAM)A.ui, TRUE);
        SendMessageW(A.sel, CB_SETITEMHEIGHT, (WPARAM)-1, S(32));
        SendMessageW(A.sel, CB_SETITEMHEIGHT, 0, S(32));
    }
    for (int i = 0; i < 3; i++) for (int k = 0; k < K_N; k++) if (A.ctl[i][k]) SendMessageW(A.ctl[i][k], WM_SETFONT, (WPARAM)A.ui, TRUE);
}

// ---------- 狀態 ----------
static int ReadEdit(int i, int k, int mx) {
    wchar_t b[8] = {}; GetWindowTextW(A.ctl[i][k], b, 8);
    int v = _wtoi(b);
    return v < 0 ? 0 : (v > mx ? mx : v);
}
static void ReadTime(int i) {
    CtrSetTime(A.st[i], HmsToMs(ReadEdit(i, K_H, 99), ReadEdit(i, K_M, 59), ReadEdit(i, K_S, 59)));
}
static void SetNum(int i, int k, int v) {
    wchar_t b[8]; swprintf_s(b, L"%d", v); SetWindowTextW(A.ctl[i][k], b);
}
static std::wstring Label(int i) {
    wchar_t b[64] = {}; GetWindowTextW(A.ctl[i][K_LABEL], b, 64);
    return b;
}
static std::wstring Norm(const std::wstring& s) {  // 比對用：忽略空白與大小寫（「計時器2」=「計時器 2」）
    std::wstring o;
    for (wchar_t c : s) if (c != L' ' && c != L'\t' && c != 0x3000) o += (wchar_t)towlower(c);
    return o;
}
static bool LabelUsed(const std::wstring& lab, int except) {
    for (int j = 0; j < A.cfg.count; j++) if (j != except && Norm(Label(j)) == Norm(lab)) return true;
    return false;
}
static bool InCombo() {
    HWND f = GetFocus();
    return f && (f == A.sel || GetParent(f) == A.sel);
}
static void RefreshCombo(bool force = false) {  // 重建下拉清單（名稱＋執行中標記）並維持選取
    if (!A.sel || (!force && InCombo())) return;  // 使用者正在輸入名稱時不重建，避免打斷
    SendMessageW(A.sel, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < A.cfg.count; i++) {
        std::wstring t = Label(i);
        if (A.st[i].running) t += L"  \u25B6";
        SendMessageW(A.sel, CB_ADDSTRING, 0, (LPARAM)t.c_str());
    }
    SendMessageW(A.sel, CB_SETCURSEL, Cur(), 0);
}
static void MakeUnique(int i) {  // 名稱不可空白、不可重複，重複時自動加 (2)、(3)
    std::wstring s = Label(i);
    size_t b = s.find_first_not_of(L" \t"), e = s.find_last_not_of(L" \t");
    s = b == std::wstring::npos ? L"" : s.substr(b, e - b + 1);
    if (s.empty()) s = L"計時器 " + std::to_wstring(i + 1);
    std::wstring base = s;
    for (int n = 2; LabelUsed(s, i) && n < 100; n++) s = base + L" (" + std::to_wstring(n) + L")";
    if (s != Label(i)) SetWindowTextW(A.ctl[i][K_LABEL], s.c_str());
}
static void UpdateToggleText() {
    SetWindowTextW(A.gb[4], A.cfg.mute ? L"靜音:開" : L"靜音:關");
    SetWindowTextW(A.gb[5], g_full ? L"全螢幕:開 (F11)" : L"全螢幕:關 (F11)");
}
static void SetFullscreen(bool on) {
    if (on == g_full) return;
    LONG_PTR st = GetWindowLongPtrW(A.hwnd, GWL_STYLE);
    if (on) {
        MONITORINFO mi = {sizeof mi};
        GetWindowPlacement(A.hwnd, &g_prev);
        if (!GetMonitorInfoW(MonitorFromWindow(A.hwnd, MONITOR_DEFAULTTONEAREST), &mi)) return;
        SetWindowLongPtrW(A.hwnd, GWL_STYLE, st & ~(LONG_PTR)WS_OVERLAPPEDWINDOW);
        SetWindowPos(A.hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        SetWindowLongPtrW(A.hwnd, GWL_STYLE, st | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(A.hwnd, &g_prev);
        SetWindowPos(A.hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    g_full = on;
    A.cfg.fullscreen = on;
    UpdateToggleText();
    DoLayout();
}

// 套用顏色前依 WCAG 檢查 >= 4.5:1；不足時提示，可一鍵切換另一色或取消
static void TryColors(COLORREF nf, COLORREF nb, bool changedFg) {
    double r = WcagContrast(nf, nb);
    if (r < 4.5) {
        wchar_t msg[256];
        swprintf_s(msg, L"對比度 %.2f:1，低於 WCAG 要求的 4.5:1。\n\n是：自動切換%s為黑/白並套用\n否：取消套用", r,
                   changedFg ? L"背景色" : L"數字色");
        if (MessageBoxW(A.hwnd, msg, L"對比度過低", MB_YESNO | MB_ICONWARNING) != IDYES) return;
        if (changedFg) nb = BestBlackOrWhite(nf); else nf = BestBlackOrWhite(nb);
    }
    A.cfg.fg = nf; A.cfg.bg = nb;
    InvalidateRect(A.hwnd, nullptr, FALSE);
}
static bool PickColor(COLORREF& c) {
    static COLORREF custom[16];
    CHOOSECOLORW cc = {sizeof cc};
    cc.hwndOwner = A.hwnd; cc.rgbResult = c; cc.lpCustColors = custom; cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return false;
    c = cc.rgbResult;
    return true;
}

static bool SaveAll() {
    Config& g = A.cfg;
    WINDOWPLACEMENT wp = {sizeof wp};
    if (g_full) wp = g_prev;  // 全螢幕時儲存還原後的視窗位置
    if (g_full || GetWindowPlacement(A.hwnd, &wp)) {
        g.hasPos = true; g.x = wp.rcNormalPosition.left; g.y = wp.rcNormalPosition.top;
        g.w = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
        g.h = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
    }
    for (int i = 0; i < 3; i++) {
        if (i < g.count) MakeUnique(i);
        g.c[i].label = Label(i);
        g.c[i].h = ReadEdit(i, K_H, 99); g.c[i].m = ReadEdit(i, K_M, 59); g.c[i].s = ReadEdit(i, K_S, 59);
    }
    return SaveConfigFile(A.cfgPath, g);
}

// ---------- 繪製（雙重緩衝）----------
static void Paint() {
    PAINTSTRUCT ps; HDC dc = BeginPaint(A.hwnd, &ps);
    int W, H; ClientSize(W, H);
    HDC m = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, W, H);
    HGDIOBJ oldBmp = SelectObject(m, bmp);

    HBRUSH bgB = CreateSolidBrush(A.cfg.bg), tbB = CreateSolidBrush(RGB(40, 44, 56));
    RECT all = {0, 0, W, H}, tb = {0, 0, W, ToolbarH()};
    FillRect(m, &all, bgB);
    FillRect(m, &tb, tbB);
    SetBkMode(m, TRANSPARENT);

    tick_t now = GetTickCount64();
    HBRUSH chipB = CreateSolidBrush(RGB(0, 110, 150)), sepB = CreateSolidBrush(RGB(110, 110, 110));
    {
        int i = Cur();
        PanelRects p = Layout();
        tick_t t = CtrDisplaySec(A.st[i], now);
        wchar_t txt[16];
        swprintf_s(txt, L"%02d:%02d:%02d", (int)(t / 3600 > 99 ? 99 : t / 3600), (int)(t / 60 % 60), (int)(t % 60));
        int aw = p.digits.right - p.digits.left, ah = p.digits.bottom - p.digits.top;
        if (aw > 0 && ah > 0) {
            // 以 100px 量測字寬，依可用寬高等比例縮放
            HFONT f0 = CreateFontW(-100, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, A.mono);
            HGDIOBJ o0 = SelectObject(m, f0);
            SIZE sz; GetTextExtentPoint32W(m, txt, 8, &sz);
            SelectObject(m, o0); DeleteObject(f0);
            int fh = (int)(sz.cx > 0 ? (double)aw * 100.0 / sz.cx : ah);
            if (fh > ah) fh = ah;
            fh = fh * 92 / 100;
            if (fh < 8) fh = 8;
            HFONT f = CreateFontW(-fh, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, A.mono);
            HGDIOBJ o = SelectObject(m, f);
            SetTextColor(m, A.cfg.fg);
            DrawTextW(m, txt, -1, &p.digits, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(m, o); DeleteObject(f);
        }
        // 「時 分 秒」標籤：固定藍綠底白字，與按鈕/數字區分
        HGDIOBJ ou = SelectObject(m, A.ui);
        SetTextColor(m, RGB(255, 255, 255));
        static const wchar_t* u[3] = {L"時", L"分", L"秒"};
        for (int k = 0; k < 3; k++) {
            FillRect(m, &p.chip[k], chipB);
            DrawTextW(m, u[k], -1, &p.chip[k], DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        SelectObject(m, ou);
        A.shown[i] = t;
    }
    BitBlt(dc, 0, 0, W, H, m, 0, 0, SRCCOPY);
    DeleteObject(bgB); DeleteObject(tbB); DeleteObject(chipB); DeleteObject(sepB);
    SelectObject(m, oldBmp); DeleteObject(bmp); DeleteDC(m);
    EndPaint(A.hwnd, &ps);
}

static COLORREF BtnColor(int id) {
    if (id == ID_ADD || id == ID_DEL) return RGB(30, 90, 180);
    if (id == ID_FG || id == ID_BG) return RGB(110, 60, 160);
    if (id == ID_MUTE || id == ID_FULL) return RGB(150, 90, 20);
    if (id == ID_SAVE) return RGB(0, 120, 120);
    int k = (id - ID_CTR_BASE) % 10;
    if (k == K_START) return RGB(30, 130, 60);
    if (k == K_PAUSE) return RGB(170, 115, 0);
    return RGB(170, 40, 40);
}
static void DrawBtn(const DRAWITEMSTRUCT* d) {
    COLORREF c = BtnColor((int)d->CtlID);
    if (d->itemState & ODS_SELECTED) c = RGB(GetRValue(c) / 2, GetGValue(c) / 2, GetBValue(c) / 2);
    HBRUSH b = CreateSolidBrush(c);
    FillRect(d->hDC, &d->rcItem, b); DeleteObject(b);
    wchar_t t[32]; GetWindowTextW(d->hwndItem, t, 32);
    SetBkMode(d->hDC, TRANSPARENT); SetTextColor(d->hDC, RGB(255, 255, 255));
    HGDIOBJ o = SelectObject(d->hDC, A.ui);
    RECT r = d->rcItem;
    DrawTextW(d->hDC, t, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, o);
    if (d->itemState & ODS_FOCUS) { InflateRect(&r, -3, -3); DrawFocusRect(d->hDC, &r); }
}

// ---------- 視窗程序 ----------
static void Create(HWND h) {
    A.hwnd = h;
    A.dpi = GetDpiForWindow(h);
    for (int k = 0; k < 6; k++)
        A.gb[k] = CreateWindowW(L"BUTTON", kBtnText[k], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, h, (HMENU)(INT_PTR)(ID_ADD + k), nullptr, nullptr);
    A.save = CreateWindowW(L"BUTTON", L"儲存", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, h, (HMENU)(INT_PTR)ID_SAVE, nullptr, nullptr);
    A.sel = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_DROPDOWN | CBS_AUTOHSCROLL, 0, 0, 10, 10, h, (HMENU)(INT_PTR)ID_SEL, nullptr, nullptr);
    for (int i = 0; i < 3; i++) {
        int base = ID_CTR_BASE + i * 10;
        for (int k = 0; k < K_N; k++) {
            HMENU id = (HMENU)(INT_PTR)(base + k);
            if (k <= K_S) {
                DWORD st = WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | (k == K_LABEL ? 0 : (ES_NUMBER | ES_CENTER));
                A.ctl[i][k] = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", st, 0, 0, 10, 10, h, id, nullptr, nullptr);
                SendMessageW(A.ctl[i][k], EM_SETLIMITTEXT, k == K_LABEL ? 12 : 2, 0);
            } else {
                static const wchar_t* t[3] = {L"開始", L"暫停", L"重設"};
                A.ctl[i][k] = CreateWindowW(L"BUTTON", t[k - K_START], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, h, id, nullptr, nullptr);
            }
        }
        SetWindowTextW(A.ctl[i][K_LABEL], A.cfg.c[i].label.c_str());
        SetNum(i, K_H, A.cfg.c[i].h); SetNum(i, K_M, A.cfg.c[i].m); SetNum(i, K_S, A.cfg.c[i].s);
    }
    for (int i = 0; i < A.cfg.count; i++) MakeUnique(i);
    if (A.cfg.active >= A.cfg.count) A.cfg.active = 0;
    MakeFont();
    UpdateToggleText();
    for (int i = 0; i < 3; i++) { ReadTime(i); CtrReset(A.st[i]); }
    A.ready = true;
    RefreshCombo(true);
    DoLayout();
    SetTimer(h, TIMER_ID, 100, nullptr);
}

static void DefaultTimeEdits(int i) {
    A.busy = true;
    SetNum(i, K_H, 0); SetNum(i, K_M, 5); SetNum(i, K_S, 0);
    A.busy = false;
    ReadTime(i); CtrReset(A.st[i]);
}
static void AddCounter() {
    if (A.cfg.count >= 3) return;
    int n = A.cfg.count;
    std::wstring lab;
    for (int k = 1; k <= 3; k++) {  // 取第一個未被使用的預設名稱
        lab = L"計時器 " + std::to_wstring(k);
        if (!LabelUsed(lab, -1)) break;
    }
    A.busy = true; SetWindowTextW(A.ctl[n][K_LABEL], lab.c_str()); A.busy = false;
    A.st[n] = CounterState();
    DefaultTimeEdits(n);
    A.cfg.count++;
    A.cfg.active = n;
    RefreshCombo(true); DoLayout();
}
static void RemoveCurrent() {
    int c = Cur(), n = A.cfg.count;
    if (n <= 1) return;
    std::wstring msg = L"移除「" + Label(c) + L"」？";
    if (MessageBoxW(A.hwnd, msg.c_str(), L"移除計時器", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    A.busy = true;
    for (int k = c; k < n - 1; k++) {  // 後面的組別依序往前移
        SetWindowTextW(A.ctl[k][K_LABEL], Label(k + 1).c_str());
        for (int e = K_H; e <= K_S; e++) { wchar_t b[8] = {}; GetWindowTextW(A.ctl[k + 1][e], b, 8); SetWindowTextW(A.ctl[k][e], b); }
        A.st[k] = A.st[k + 1];
    }
    std::wstring dflt = L"計時器 " + std::to_wstring(n);
    SetWindowTextW(A.ctl[n - 1][K_LABEL], dflt.c_str());
    A.busy = false;
    A.st[n - 1] = CounterState();
    DefaultTimeEdits(n - 1);
    A.cfg.count = n - 1;
    if (A.cfg.active >= A.cfg.count) A.cfg.active = A.cfg.count - 1;
    RefreshCombo(true); DoLayout();
}

static void OnCommand(int id, int code) {
    if (id == ID_SEL) {
        if (code == CBN_EDITCHANGE) {  // 在下拉選單直接改名：同步到該組名稱
            wchar_t b[64] = {}; GetWindowTextW(A.sel, b, 64);
            std::wstring t = b;
            const std::wstring mark = L"  \u25B6";
            if (t.size() >= mark.size() && t.compare(t.size() - mark.size(), mark.size(), mark) == 0) t.erase(t.size() - mark.size());
            A.busy = true; SetWindowTextW(A.ctl[Cur()][K_LABEL], t.c_str()); A.busy = false;
        } else if (code == CBN_KILLFOCUS) {
            MakeUnique(Cur()); RefreshCombo(true);
        } else if (code == CBN_SELCHANGE) {
            int s = (int)SendMessageW(A.sel, CB_GETCURSEL, 0, 0);
            if (s >= 0 && s < A.cfg.count) { MakeUnique(Cur()); A.cfg.active = s; RefreshCombo(true); DoLayout(); }
        }
        return;
    }
    if (id >= ID_CTR_BASE && id < ID_CTR_BASE + 30) {
        int i = (id - ID_CTR_BASE) / 10, k = (id - ID_CTR_BASE) % 10;
        if (k == K_LABEL) {
            if (code == EN_CHANGE && A.ready && !A.busy) RefreshCombo();
        } else if (code == EN_CHANGE && A.ready && !A.busy && k >= K_H && k <= K_S) {
            A.busy = true;
            int mx = k == K_H ? 99 : 59;
            wchar_t b[8] = {}; GetWindowTextW(A.ctl[i][k], b, 8);
            if (_wtoi(b) > mx) SetNum(i, k, mx);
            A.busy = false;
            ReadTime(i);
            InvalidateRect(A.hwnd, nullptr, FALSE);
        } else if (code == BN_CLICKED && k >= K_START) {
            tick_t now = GetTickCount64();
            if (k == K_START) CtrStart(A.st[i], now);
            else if (k == K_PAUSE) CtrPause(A.st[i], now);
            else { ReadTime(i); CtrReset(A.st[i]); }
            RefreshCombo();
            InvalidateRect(A.hwnd, nullptr, FALSE);
        }
        return;
    }
    if (code != BN_CLICKED) return;
    switch (id) {
    case ID_SAVE:
        if (SaveAll()) {  // 儲存全部組別的名稱與預設時間、顏色等設定，按鈕短暫顯示「已儲存」
            SetWindowTextW(A.save, L"已儲存");
            SetTimer(A.hwnd, TIMER_SAVED, 1500, nullptr);
        } else MessageBoxW(A.hwnd, L"無法寫入 config.xml，請確認資料夾可寫入。", L"儲存失敗", MB_OK | MB_ICONERROR);
        break;
    case ID_ADD: AddCounter(); break;
    case ID_DEL: RemoveCurrent(); break;
    case ID_FG: { COLORREF c = A.cfg.fg; if (PickColor(c)) TryColors(c, A.cfg.bg, true); break; }
    case ID_BG: { COLORREF c = A.cfg.bg; if (PickColor(c)) TryColors(A.cfg.fg, c, false); break; }
    case ID_MUTE: A.cfg.mute = !A.cfg.mute; UpdateToggleText(); break;
    case ID_FULL: SetFullscreen(!g_full); break;
    }
}

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_CREATE: Create(h); return 0;
    case WM_COMMAND: OnCommand(LOWORD(w), HIWORD(w)); return 0;
    case WM_DRAWITEM: DrawBtn((const DRAWITEMSTRUCT*)l); return TRUE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: Paint(); return 0;
    case WM_SIZE: DoLayout(); return 0;
    case WM_TIMER: {
        if (w == TIMER_SAVED) { KillTimer(h, TIMER_SAVED); SetWindowTextW(A.save, L"儲存"); return 0; }
        tick_t now = GetTickCount64();
        for (int i = 0; i < 3; i++) {
            if (CtrTick(A.st[i], now)) {  // 每次歸零只響一次（含背景執行中的組別）
                if (!A.cfg.mute) MessageBeep(MB_ICONEXCLAMATION);
                RefreshCombo();
            }
            if (i == Cur() && CtrDisplaySec(A.st[i], now) != A.shown[i]) InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    }
    case WM_GETMINMAXINFO: {
        RECT r = {0, 0, S(660), S(100) + S(220)};
        AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, A.dpi);
        MINMAXINFO* mi = (MINMAXINFO*)l;
        mi->ptMinTrackSize.x = r.right - r.left;
        mi->ptMinTrackSize.y = r.bottom - r.top;
        return 0;
    }
    case WM_DPICHANGED: {
        A.dpi = HIWORD(w);
        const RECT* r = (const RECT*)l;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        MakeFont(); DoLayout();
        return 0;
    }
    case WM_CLOSE: SaveAll(); DestroyWindow(h); return 0;
    case WM_DESTROY: KillTimer(h, TIMER_ID); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CheckEnv();

    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe;
    dir.erase(dir.find_last_of(L'\\') + 1);
    A.cfgPath = dir + L"config.xml";
    if (!LoadConfigFile(A.cfgPath, A.cfg)) {  // 不存在或損毀：回退預設值並重建
        A.cfg = Config();
        SaveConfigFile(A.cfgPath, A.cfg);
    }

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc; wc.hInstance = inst; wc.lpszClassName = L"TimerMainWnd";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    RegisterClassW(&wc);

    int x = CW_USEDEFAULT, y = CW_USEDEFAULT, w = A.cfg.w, hgt = A.cfg.h;
    if (A.cfg.hasPos) {
        RECT r = {A.cfg.x, A.cfg.y, A.cfg.x + A.cfg.w, A.cfg.y + A.cfg.h};
        if (MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) { x = A.cfg.x; y = A.cfg.y; }
    }
    HWND h = CreateWindowExW(0, wc.lpszClassName, L"倒數計時器", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w, hgt, nullptr, nullptr, inst, nullptr);
    if (!h) return 1;
    SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    ShowWindow(h, show);
    UpdateWindow(h);
    if (A.cfg.fullscreen) SetFullscreen(true);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && (m.wParam == VK_F11 || (m.wParam == VK_ESCAPE && g_full))) {  // F11 切換、Esc 離開
            SetFullscreen(m.wParam == VK_F11 ? !g_full : false);
            continue;
        } TranslateMessage(&m); DispatchMessageW(&m); }
    return (int)m.wParam;
}

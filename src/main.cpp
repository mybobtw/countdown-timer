// main.cpp - 多組倒數計時器（Win32 / GDI，MSVC x64，/MT）
// 作者：嘸用  GitHub: https://github.com/mybobtw
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#include <windows.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <cstdio>
#include <cwchar>
#include <string>
#include "timer_core.h"
#include "contrast.h"
#include "theme.h"
#include "xmlcfg.h"
#include "gdip_util.h"
#include "digit_render.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "gdiplus.lib")

enum {
    ID_ADD = 100, ID_DEL, ID_FG, ID_BG, ID_MUTE, ID_FULL, ID_SEL, ID_SAVE, ID_THEME, ID_DIGIT,
    ID_CTR_BASE = 200,  // 每組 10 個 ID：+0 標籤 +1 時 +2 分 +3 秒 +4 開始 +5 暫停 +6 重設
    TIMER_ID = 1, TIMER_SAVED = 2, TIMER_INTRO = 3
};
enum { K_LABEL, K_H, K_M, K_S, K_START, K_PAUSE, K_RESET, K_N };
static const int kUiPx = 14;  // 介面基準字型 14px
static const int kNumPx = 17;  // 時間輸入欄位（等寬粗體）

struct App {
    Config cfg;
    CounterState st[kMaxCounters];
    tick_t shown[kMaxCounters] = {~0ULL, ~0ULL, ~0ULL, ~0ULL};
    HWND hwnd = nullptr;
    HWND ctl[kMaxCounters][K_N] = {};
    HWND gb[6] = {};
    ULONGLONG introStart = 0;  // 載入時數字遞增動畫起點
    HICON iconSmall = nullptr;
    HWND save = nullptr;  // 儲存按鈕
    HWND sel = nullptr;  // 組別下拉選單
    HWND themeSel = nullptr;  // 佈景主題下拉選單
    HWND digitSel = nullptr;  // 數字風格下拉選單
    HWND hover = nullptr;     // 滑鼠目前停留的按鈕／選單
    HFONT ui = nullptr, num = nullptr;
    Palette pal = MakePalette(0, kThemes[0].text, kThemes[0].bg);
    HBRUSH field = nullptr;   // 輸入框與下拉清單底色
    int dpi = 96;
    bool ready = false, busy = false;
    bool noAutoSave = false;  // 啟動時讀不到設定檔：關閉時不自動存檔，避免覆蓋
    std::wstring cfgPath;
    const wchar_t* mono = L"Consolas";
} A;

static const int kPresetMin[kMaxCounters] = {2, 5, 10, 15};  // 內建四組：2／5／10／15 分鐘
static std::wstring PresetLabel(int i) { return std::to_wstring(kPresetMin[i]) + L"分鐘"; }
static bool g_full = false;
static WINDOWPLACEMENT g_prev = {sizeof g_prev};
static void SetFullscreen(bool on);
static void ApplyColors();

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
struct PanelRects { RECT card, digits, edit[4], chip[3], btn[3]; int rowY; };

static void ClientSize(int& w, int& h) {
    RECT rc; GetClientRect(A.hwnd, &rc); w = rc.right; h = rc.bottom;
}
static int ToolbarH() { return g_full ? S(54) : S(100); }  // 全螢幕時只留第一列
static int Cur() { return A.cfg.active; }

static PanelRects Layout() {
    int W, H; ClientSize(W, H);
    PanelRects r = {};
    int top = ToolbarH(), ph = H - top;
    int rowH = S(36), btnH = S(40), gap = S(8), in = S(4), m = S(8), eW = S(48), cW = S(28), bW = S(80);
    int y = top + ph - btnH - S(12), ey = y + (btnH - rowH) / 2;
    r.rowY = y;
    r.card = {S(16), top + S(12), W - S(16), y - S(12)};  // 主卡片
    r.digits = r.card;
    int rowW = 3 * (eW + in + cW + gap) + 3 * (bW + gap) - gap;
    int x = (W - rowW) / 2; if (x < m) x = m;  // 控制列置中；名稱改在上方下拉選單編輯
    r.edit[0] = {0, 0, 0, 0};
    for (int k = 0; k < 3; k++) {
        r.edit[k + 1] = {x, ey, x + eW, ey + rowH}; x += eW + in;
        r.chip[k] = {x, ey, x + cW, ey + rowH}; x += cW + gap;
    }
    for (int k = 0; k < 3; k++) { r.btn[k] = {x, y, x + bW, y + btnH}; x += bW + gap; }
    return r;
}

static void Place(HWND h, const RECT& r) {
    SetWindowPos(h, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

// 右上角：[佈景主題][下拉選單]
static RECT ThemeSelRect(int W) { return RECT{W - S(8) - S(168), S(10), W - S(8), S(10) + S(340)}; }  // 高度含下拉清單
static RECT ThemeTitleRect(int W) { RECT s = ThemeSelRect(W); return RECT{s.left - S(76), S(10), s.left, S(44)}; }
// 第二列右側：[數字風格][下拉選單]
static RECT DigitSelRect(int W) { RECT s = ThemeSelRect(W); return RECT{s.left, S(56), s.right, S(56) + S(340)}; }
static RECT DigitTitleRect(int W) { RECT s = DigitSelRect(W); return RECT{s.left - S(76), S(56), s.left, S(90)}; }

// 下拉選單內的文字框縮排置中，避免蓋住圓角外框
static void PlaceComboEdit(HWND combo) {
    COMBOBOXINFO ci = {sizeof ci};
    if (!GetComboBoxInfo(combo, &ci) || !ci.hwndItem || ci.hwndItem == combo) return;
    RECT rc; GetClientRect(combo, &rc);
    int eh = S(20), ey = (rc.bottom - eh) / 2;
    SetWindowPos(ci.hwndItem, nullptr, S(10), ey, rc.right - S(10) - S(28), eh, SWP_NOZORDER | SWP_NOACTIVATE);
}

static void EnableBtn(HWND b, bool on) {
    if (!on && GetFocus() == b) SetFocus(A.hwnd);  // 停用前移走焦點，空白鍵才不會失效
    EnableWindow(b, on);
}

static void DoLayout() {
    if (!A.ready) return;
    int W, H; ClientSize(W, H);
    int m = S(8), bh = S(34), y1 = S(10), y2 = S(56);
    // 第一列：[組別下拉選單][新增][移除][儲存]　[佈景主題]；第二列：[數字色][背景色][靜音][全螢幕]　[數字風格]
    int bw1 = S(64), selW = S(170);  // 下拉選單固定寬度，後面接新增／移除／儲存
    RECT rs = {m, y1, m + selW, y1 + S(260)};  // 高度含下拉清單
    Place(A.sel, rs);
    PlaceComboEdit(A.sel);
    Place(A.themeSel, ThemeSelRect(W));
    EnableBtn(A.gb[0], A.cfg.count < kMaxCounters);
    EnableBtn(A.gb[1], A.cfg.count > 1);
    Place(A.gb[0], RECT{m * 2 + selW, y1, m * 2 + selW + bw1, y1 + bh});
    Place(A.gb[1], RECT{m * 3 + selW + bw1, y1, m * 3 + selW + bw1 * 2, y1 + bh});
    Place(A.save, RECT{m * 4 + selW + bw1 * 2, y1, m * 4 + selW + bw1 * 3, y1 + bh});
    static const int weight[4] = {76, 76, 84, 132};  // 第二列按鈕寬度比例（合計 368）
    const int avail = DigitTitleRect(W).left - 5 * m;
    for (int k = 0, x = m; k < 4; k++) {
        const int bw = avail * weight[k] / 368;
        ShowWindow(A.gb[2 + k], g_full ? SW_HIDE : SW_SHOWNA);  // 全螢幕時隱藏：數字色、背景色、靜音、全螢幕
        Place(A.gb[2 + k], RECT{x, y2, x + bw, y2 + bh});
        x += bw + m;
    }
    ShowWindow(A.digitSel, g_full ? SW_HIDE : SW_SHOWNA);
    Place(A.digitSel, DigitSelRect(W));
    PanelRects p = Layout();
    for (int i = 0; i < kMaxCounters; i++) {
        bool vis = i == Cur() && i < A.cfg.count;  // 一次只顯示選取的一組
        for (int k = 0; k < K_N; k++) {
            ShowWindow(A.ctl[i][k], vis && k != K_LABEL ? SW_SHOWNA : SW_HIDE);  // 標籤輸入框隱藏，僅作資料儲存
            if (!vis || k == K_LABEL) continue;
            if (k <= K_S) {  // 輸入框縮入外框中央（外框由 Paint 繪製）
                RECT e = p.edit[k];
                InflateRect(&e, -S(4), -(e.bottom - e.top - S(22)) / 2);
                Place(A.ctl[i][k], e);
            } else Place(A.ctl[i][k], p.btn[k - K_START]);
        }
    }
    InvalidateRect(A.hwnd, nullptr, FALSE);
}

static void MakeFont() {
    if (A.ui) DeleteObject(A.ui);
    A.ui = CreateFontW(-MulDiv(kUiPx, A.dpi, 96), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    if (A.num) DeleteObject(A.num);
    A.num = CreateFontW(-MulDiv(kNumPx, A.dpi, 96), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                        CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, A.mono);
    for (int k = 0; k < 6; k++) if (A.gb[k]) SendMessageW(A.gb[k], WM_SETFONT, (WPARAM)A.ui, TRUE);
    if (A.save) SendMessageW(A.save, WM_SETFONT, (WPARAM)A.ui, TRUE);
    if (A.sel) {
        SendMessageW(A.sel, CB_LIMITTEXT, kMaxLabel, 0);
        SendMessageW(A.sel, WM_SETFONT, (WPARAM)A.ui, TRUE);
        SendMessageW(A.sel, CB_SETITEMHEIGHT, (WPARAM)-1, S(28));
        SendMessageW(A.sel, CB_SETITEMHEIGHT, 0, S(28));
    }
    for (HWND cb : {A.themeSel, A.digitSel}) {
        if (!cb) continue;
        SendMessageW(cb, WM_SETFONT, (WPARAM)A.ui, TRUE);
        SendMessageW(cb, CB_SETITEMHEIGHT, (WPARAM)-1, S(28));
        SendMessageW(cb, CB_SETITEMHEIGHT, 0, S(28));
    }
    for (int i = 0; i < kMaxCounters; i++) for (int k = 0; k < K_N; k++) if (A.ctl[i][k]) SendMessageW(A.ctl[i][k], WM_SETFONT, (WPARAM)(k >= K_H && k <= K_S ? A.num : A.ui), TRUE);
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
    if (s.empty()) s = PresetLabel(i);
    std::wstring base = s;
    for (int n = 2; LabelUsed(s, i) && n < 100; n++) s = NumberedLabel(base, n);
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
    const COLORREF surface = DigitSurface(A.cfg.theme, A.cfg.digit, nb);  // 數字正後方的底色
    double r = WcagContrast(nf, surface);
    if (r < 4.5) {
        wchar_t msg[256];
        swprintf_s(msg, L"對比度 %.2f:1，低於 WCAG 要求的 4.5:1。\n\n是：自動切換%s為黑/白並套用\n否：取消套用", r,
                   changedFg ? L"背景色" : L"數字色");
        if (MessageBoxW(A.hwnd, msg, L"對比度過低", MB_YESNO | MB_ICONWARNING) != IDYES) return;
        if (changedFg) nb = BestBlackOrWhite(nf); else nf = BestBlackOrWhite(surface);
    }
    A.cfg.fg = nf; A.cfg.bg = nb;
    ApplyColors();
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
    for (int i = 0; i < kMaxCounters; i++) {
        if (i < g.count) MakeUnique(i);
        g.c[i].label = Label(i);
        g.c[i].h = ReadEdit(i, K_H, 99); g.c[i].m = ReadEdit(i, K_M, 59); g.c[i].s = ReadEdit(i, K_S, 59);
    }
    return SaveConfigFile(A.cfgPath, g);
}

// ---------- 繪製（GDI+ 抗鋸齒 + 雙重緩衝）----------
using namespace Gdiplus;
static RectF ToRectF(const RECT& r) { return RectF((REAL)r.left, (REAL)r.top, (REAL)(r.right - r.left), (REAL)(r.bottom - r.top)); }
static void FillRound(Graphics& g, const RectF& r, REAL rad, COLORREF fill, COLORREF border) {  // 圓角填色＋1px 邊框
    GraphicsPath p; RoundRectPath(p, r, rad);
    SolidBrush b(Col(fill)); g.FillPath(&b, &p);
    Pen pen(Col(border), 1.0f); g.DrawPath(&pen, &p);
}

static void Paint() {
    PAINTSTRUCT ps; HDC dc = BeginPaint(A.hwnd, &ps);
    int W, H; ClientSize(W, H);
    HDC m = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, W, H);
    HGDIOBJ oldBmp = SelectObject(m, bmp);
    {   // GDI+ 物件皆為區域變數，離開區塊時自動釋放
        const Palette& c = A.pal;
        Graphics g(m);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        g.Clear(Col(c.bg));  // 用 Clear 填底，避免抗鋸齒在邊緣殘留黑線
        g.SetSmoothingMode(SmoothingModeNone);
        { SolidBrush b(Col(c.card)); g.FillRectangle(&b, 0, 0, W, ToolbarH()); }  // 工具列面板
        { SolidBrush b(Col(c.border)); g.FillRectangle(&b, 0, ToolbarH() - 1, W, 1); }
        g.SetSmoothingMode(SmoothingModeAntiAlias);

        FontFamily ui(L"Segoe UI");
        FontFamily mono(A.mono);
        const FontFamily* mf = mono.GetLastStatus() == Ok ? &mono : FontFamily::GenericMonospace();
        const FontFamily* uf = ui.GetLastStatus() == Ok ? &ui : FontFamily::GenericSansSerif();
        Font fsm(uf, (REAL)S(kUiPx), FontStyleRegular, UnitPixel);
        Font fbold(uf, (REAL)S(kUiPx), FontStyleBold, UnitPixel);
        Font ftitle(uf, (REAL)S(20), FontStyleBold, UnitPixel);
        StringFormat cf; cf.SetAlignment(StringAlignmentCenter); cf.SetLineAlignment(StringAlignmentCenter);
        cf.SetFormatFlags(StringFormatFlagsNoWrap);
        { SolidBrush b(Col(Ink(c.accent, c.card, c.text))); g.DrawString(L"佈景主題", -1, &fbold, ToRectF(ThemeTitleRect(W)), &cf, &b); }
        if (!g_full) { SolidBrush b(Col(Ink(c.accent, c.card, c.text))); g.DrawString(L"數字風格", -1, &fbold, ToRectF(DigitTitleRect(W)), &cf, &b); }

        PanelRects p = Layout();
        int i = Cur();
        tick_t now = GetTickCount64();
        for (int k = K_H; k <= K_S; k++)  // 輸入框外框
            FillRound(g, ToRectF(p.edit[k]), (REAL)S(8), c.card, GetFocus() == A.ctl[i][k] ? c.accent : c.border);
        RectF card = ToRectF(p.card);
        REAL rad = (REAL)S(12);
        if (card.Width > 40 && card.Height > 40) {
            FillRound(g, card, rad, c.card, c.border);
            REAL pad = (REAL)S(20), th = (REAL)S(30);
            SolidBrush tb(Col(c.text)), db(Col(c.digits));
            std::wstring lab = Label(i);
            { StringFormat sf; sf.SetTrimming(StringTrimmingEllipsisCharacter); sf.SetFormatFlags(StringFormatFlagsNoWrap);
              g.DrawString(lab.c_str(), -1, &ftitle, RectF(card.X + pad, card.Y + pad, card.Width * 0.55f - pad, th), &sf, &tb); }
            const CounterState& cs = A.st[i];
            const bool up = !cs.running && !cs.paused && cs.remainMs == 0 && cs.setMs > 0;
            const wchar_t* status = cs.running ? L"RUNNING" : (cs.paused ? L"PAUSED" : (up ? L"TIME UP" : L"READY"));
            const COLORREF sc0 = cs.running ? c.ok : (cs.paused ? c.warn : (up ? c.danger : c.accent));
            { StringFormat sf; sf.SetAlignment(StringAlignmentFar);
              SolidBrush sb(Col(Ink(sc0, c.card, c.text)));
              g.DrawString(status, -1, &fbold, RectF(card.X + card.Width * 0.5f, card.Y + pad, card.Width * 0.5f - pad, th), &sf, &sb); }

            // 中央大字：等寬字型，依可用範圍等比例縮放
            tick_t t = CtrDisplaySec(cs, now);
            if (A.introStart) {  // 載入動畫：數字由 0 遞增
                double u = (double)(now - A.introStart) / 700.0;
                if (u < 1.0) { double e = 1.0 - (1.0 - u) * (1.0 - u) * (1.0 - u); t = (tick_t)(t * e); }
            }
            wchar_t txt[16];
            swprintf_s(txt, L"%02d:%02d:%02d", (int)(t / 3600 > 99 ? 99 : t / 3600), (int)(t / 60 % 60), (int)(t % 60));
            REAL dx = card.X + pad, dy = card.Y + pad + th + S(4), dw = card.Width - 2 * pad, dh = card.Height - 2 * pad - th - S(4) - S(18);
            if (dw > 10 && dh > 10 && A.cfg.digit) {  // 指定數字風格：交給風格繪製
                const RectF area((REAL)(int)dx, (REAL)(int)(dy - S(2)), (REAL)(int)dw, (REAL)(int)(dh + S(10)));
                DrawDigits(g, DigitPaint{A.cfg.digit, A.cfg.fg, DigitSurface(A.cfg.theme, A.cfg.digit, A.cfg.bg), c.card, c.border,
                                         area, (REAL)S(10)}, txt);
            } else if (dw > 10 && dh > 10) {
                StringFormat tf(StringFormat::GenericTypographic());
                tf.SetFormatFlags(tf.GetFormatFlags() | StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);
                Font f100(mf, 100.0f, FontStyleBold, UnitPixel);
                RectF box; g.MeasureString(txt, -1, &f100, PointF(0, 0), &tf, &box);
                REAL sc = box.Width > 0 ? dw / box.Width : 1.0f;
                REAL sh = box.Height > 0 ? dh / box.Height : 1.0f;
                REAL px = 100.0f * (sc < sh ? sc : sh) * 0.92f;
                if (px < 8) px = 8;
                Font fd(mf, px, FontStyleBold, UnitPixel);
                RectF b2; g.MeasureString(txt, -1, &fd, PointF(0, 0), &tf, &b2);
                g.DrawString(txt, -1, &fd, PointF(dx + (dw - b2.Width) / 2, dy + (dh - b2.Height) / 2), &tf, &db);
            }
            // 進度條（主強調色）
            REAL bh = (REAL)S(6), bx = card.X + pad, bw = card.Width - 2 * pad, by = card.GetBottom() - pad - bh + S(2);
            if (cs.setMs > 0 && bw > 10) {
                double frac = (double)CtrRemaining(cs, now) / (double)cs.setMs;
                if (frac < 0) frac = 0; if (frac > 1) frac = 1;
                GraphicsPath tr; RoundRectPath(tr, RectF(bx, by, bw, bh), bh / 2);
                SolidBrush trb(Col(Mix(c.card, c.text, 12))); g.FillPath(&trb, &tr);
                REAL fw = (REAL)(bw * frac);
                if (fw >= bh) { GraphicsPath fp; RoundRectPath(fp, RectF(bx, by, fw, bh), bh / 2); SolidBrush fb(Col(c.accent)); g.FillPath(&fb, &fp); }
            }
            A.shown[i] = CtrDisplaySec(cs, now);
        }

        // 「時 分 秒」標籤：淡色底，與按鈕區隔
        static const wchar_t* u[3] = {L"時", L"分", L"秒"};
        const COLORREF chip = Mix(c.bg, c.accent, 14);
        SolidBrush chipT(Col(Ink(c.accent, chip, c.text)));
        for (int k = 0; k < 3; k++) {
            RectF r = ToRectF(p.chip[k]);
            FillRound(g, r, (REAL)S(8), chip, chip);
            g.DrawString(u[k], -1, &fbold, r, &cf, &chipT);
        }
        g.Flush();
    }
    BitBlt(dc, 0, 0, W, H, m, 0, 0, SRCCOPY);
    SelectObject(m, oldBmp); DeleteObject(bmp); DeleteDC(m);
    EndPaint(A.hwnd, &ps);
}

// 按鈕風格：圓角；執行／暫停／停止用狀態色，其他以主題色區分用途
enum BtnRole { R_NEUTRAL, R_ADD, R_DANGER_SOFT, R_ACCENT, R_OK, R_WARN, R_DANGER };
static BtnRole RoleOf(int id) {
    if (id == ID_ADD) return R_ADD;
    if (id == ID_DEL) return R_DANGER_SOFT;
    if (id == ID_SAVE) return R_ACCENT;
    if (id == ID_FG || id == ID_BG || id == ID_MUTE || id == ID_FULL) return R_NEUTRAL;
    int k = (id - ID_CTR_BASE) % 10;
    if (k == K_START) return R_OK;
    if (k == K_PAUSE) return R_WARN;
    return R_DANGER;
}
static void DrawBtn(const DRAWITEMSTRUCT* d) {
    const Palette& c = A.pal;
    BtnRole role = RoleOf((int)d->CtlID);
    RECT wr; GetWindowRect(d->hwndItem, &wr);
    POINT tl = {wr.left, wr.top}; ScreenToClient(A.hwnd, &tl);
    COLORREF parent = tl.y < ToolbarH() ? c.card : c.bg;  // 圓角外側填父層底色
    int w = d->rcItem.right - d->rcItem.left, h = d->rcItem.bottom - d->rcItem.top;
    wchar_t t[32]; GetWindowTextW(d->hwndItem, t, 32);
    bool down = (d->itemState & ODS_SELECTED) != 0, focus = (d->itemState & ODS_FOCUS) != 0;
    bool off = (d->itemState & ODS_DISABLED) != 0, hover = A.hover == d->hwndItem && !off;

    COLORREF fill, border, text;
    switch (role) {
    case R_ACCENT: fill = c.accent; break;
    case R_OK:     fill = c.ok; break;
    case R_WARN:   fill = c.warn; break;
    case R_DANGER: fill = c.danger; break;
    case R_ADD:         fill = Mix(parent, c.accent, 12); break;
    case R_DANGER_SOFT: fill = Mix(parent, c.danger, 12); break;
    default:            fill = Mix(c.card, c.text, 4); break;
    }
    if (role >= R_ACCENT) { border = fill; text = BestBlackOrWhite(fill); }  // 實心按鈕：依底色取黑或白字
    else {
        border = role == R_ADD ? c.accent : (role == R_DANGER_SOFT ? c.danger : c.border);
        text = c.text;
    }
    // 懸停／按下：往文字反方向加深或提亮，維持文字可讀
    if (down || hover) {
        COLORREF toward = role >= R_ACCENT ? BestBlackOrWhite(text) : c.text;
        fill = Mix(fill, toward, down ? 20 : 10);
    }
    if (off) { fill = Mix(parent, c.text, 5); border = c.border; text = Mix(parent, c.text, 40); }

    HDC mdc = CreateCompatibleDC(d->hDC);
    HBITMAP bmp = CreateCompatibleBitmap(d->hDC, w, h);
    HGDIOBJ old = SelectObject(mdc, bmp);
    {
        Graphics g(mdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        g.Clear(Col(parent));
        RectF r(0.5f, 0.5f, (REAL)w - 1.5f, (REAL)h - 1.5f);
        FillRound(g, r, (REAL)S(8), fill, border);
        if (focus && !off) {
            RectF fr(r.X + 3, r.Y + 3, r.Width - 6, r.Height - 6);
            GraphicsPath fp; RoundRectPath(fp, fr, (REAL)S(6));
            Pen fpn(Col(text, 150), 1.0f); fpn.SetDashStyle(DashStyleDot); g.DrawPath(&fpn, &fp);
        }
        FontFamily ff(L"Segoe UI");
        const FontFamily* fam = ff.GetLastStatus() == Ok ? &ff : FontFamily::GenericSansSerif();
        Font font(fam, (REAL)S(kUiPx), FontStyleBold, UnitPixel);
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        sf.SetFormatFlags(StringFormatFlagsNoWrap);
        SolidBrush tb(Col(text));
        RectF tr(0, down ? 1.0f : 0.0f, (REAL)w, (REAL)h);
        g.DrawString(t, -1, &font, tr, &sf, &tb);
        g.Flush();
    }
    BitBlt(d->hDC, d->rcItem.left, d->rcItem.top, w, h, mdc, 0, 0, SRCCOPY);
    SelectObject(mdc, old); DeleteObject(bmp); DeleteDC(mdc);
}

// ---------- 下拉選單與輸入框配色 ----------
static LRESULT FieldColors(HDC dc) {
    SetTextColor(dc, A.pal.text);
    SetBkColor(dc, A.pal.card);
    return (LRESULT)A.field;
}
static void DrawItem(const DRAWITEMSTRUCT* d) {  // 下拉清單項目
    if (d->itemState & ODS_COMBOBOXEDIT) { InvalidateRect(d->hwndItem, nullptr, FALSE); return; }  // 收合狀態由 PaintCombo 繪製
    const bool sel = (d->itemState & ODS_SELECTED) != 0;
    HBRUSH b = CreateSolidBrush(sel ? Mix(A.pal.card, A.pal.accent, 18) : A.pal.card);
    FillRect(d->hDC, &d->rcItem, b);
    DeleteObject(b);
    if ((int)d->itemID < 0) return;
    wchar_t t[64] = {};
    if (SendMessageW(d->hwndItem, CB_GETLBTEXTLEN, d->itemID, 0) < 64) SendMessageW(d->hwndItem, CB_GETLBTEXT, d->itemID, (LPARAM)t);
    HGDIOBJ old = SelectObject(d->hDC, A.ui);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, A.pal.text);
    RECT r = d->rcItem; r.left += S(10);
    DrawTextW(d->hDC, t, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(d->hDC, old);
}
static void PaintCombo(HWND h) {  // 收合狀態：圓角外框、文字與箭頭（雙重緩衝）
    PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);
    const Palette& c = A.pal;
    const bool list = h != A.sel;  // 不可輸入的清單型選單
    const bool off = !IsWindowEnabled(h), open = SendMessageW(h, CB_GETDROPPEDSTATE, 0, 0) != 0;
    const bool hover = A.hover == h && !off, focus = GetFocus() == h || (!list && GetParent(GetFocus()) == h);
    COLORREF fill = c.card;
    if (list && (open || hover)) fill = Mix(c.card, c.text, open ? 10 : 5);
    if (off) fill = Mix(c.card, c.text, 5);
    const COLORREF border = !off && (open || hover || focus) ? c.accent : c.border;
    HDC mdc = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mdc, bmp);
    {
        Graphics g(mdc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        g.Clear(Col(c.card));
        FillRound(g, RectF(0.5f, 0.5f, (REAL)rc.right - 1.5f, (REAL)rc.bottom - 1.5f), (REAL)S(8), fill, border);
        const COLORREF ink = off ? Mix(c.card, c.text, 40) : c.text;
        REAL ax = (REAL)(rc.right - S(15)), ay = (REAL)rc.bottom / 2, a = (REAL)S(4);
        PointF v[3] = {PointF(ax - a, ay - a / 2), PointF(ax, ay + a / 2), PointF(ax + a, ay - a / 2)};
        Pen arrow(Col(ink), (REAL)S(2)); g.DrawLines(&arrow, v, 3);
        if (list) {
            wchar_t t[64] = {}; GetWindowTextW(h, t, 64);
            FontFamily ff(L"Segoe UI");
            const FontFamily* fam = ff.GetLastStatus() == Ok ? &ff : FontFamily::GenericSansSerif();
            Font font(fam, (REAL)S(kUiPx), FontStyleRegular, UnitPixel);
            StringFormat sf; sf.SetLineAlignment(StringAlignmentCenter); sf.SetFormatFlags(StringFormatFlagsNoWrap);
            sf.SetTrimming(StringTrimmingEllipsisCharacter);
            SolidBrush tb(Col(ink));
            g.DrawString(t, -1, &font, RectF((REAL)S(8), 0, (REAL)(rc.right - S(34)), (REAL)rc.bottom), &sf, &tb);
        }
        g.Flush();
    }
    COMBOBOXINFO ci = {sizeof ci};
    if (!list && GetComboBoxInfo(h, &ci) && ci.hwndItem) {  // 避開文字框，避免覆蓋與閃爍
        RECT er; GetWindowRect(ci.hwndItem, &er);
        MapWindowPoints(nullptr, h, (POINT*)&er, 2);
        ExcludeClipRect(dc, er.left, er.top, er.right, er.bottom);
    }
    BitBlt(dc, 0, 0, rc.right, rc.bottom, mdc, 0, 0, SRCCOPY);
    SelectObject(mdc, old); DeleteObject(bmp); DeleteDC(mdc);
    EndPaint(h, &ps);
}

// ---------- 懸停追蹤（子類別化）----------
static WNDPROC g_btnProc = nullptr, g_comboProc = nullptr;
static void TrackHover(HWND h, UINT msg) {
    if (msg == WM_MOUSEMOVE && A.hover != h) {
        A.hover = h;
        TRACKMOUSEEVENT e = {sizeof e, TME_LEAVE, h, 0};
        TrackMouseEvent(&e);
        InvalidateRect(h, nullptr, FALSE);
    } else if (msg == WM_MOUSELEAVE && A.hover == h) {
        A.hover = nullptr;
        InvalidateRect(h, nullptr, FALSE);
    }
}
static LRESULT CALLBACK BtnProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    TrackHover(h, msg);
    if (msg == WM_ERASEBKGND) return 1;
    return CallWindowProcW(g_btnProc, h, msg, w, l);
}
static LRESULT CALLBACK ComboProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    TrackHover(h, msg);
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: PaintCombo(h); return 0;
    case WM_CTLCOLOREDIT:  // 文字框與清單的通知送給下拉選單本身
    case WM_CTLCOLORLISTBOX: return FieldColors((HDC)w);
    }
    LRESULT r = CallWindowProcW(g_comboProc, h, msg, w, l);
    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP || msg == WM_SETFOCUS || msg == WM_KILLFOCUS || msg == CB_SETCURSEL)
        InvalidateRect(h, nullptr, FALSE);  // 系統可能直接繪製舊樣式，重畫覆蓋
    return r;
}
static void HookHover(HWND h, WNDPROC& old, WNDPROC proc) {
    old = (WNDPROC)SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)proc);
}

// 主題或自訂顏色變更：重算色盤並重繪全部視窗
static void ApplyColors() {
    A.pal = MakePalette(A.cfg.theme, A.cfg.fg, A.cfg.bg);
    if (A.field) DeleteObject(A.field);
    A.field = CreateSolidBrush(A.pal.card);
    RedrawWindow(A.hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

// ---------- 單一執行個體 ----------
static UINT g_wmShowMe = 0;
static void ShowMain() {  // 喚出既有視窗（若被最小化則還原）
    if (IsIconic(A.hwnd)) ShowWindow(A.hwnd, SW_RESTORE);
    ShowWindow(A.hwnd, SW_SHOW);
    SetForegroundWindow(A.hwnd);
}

// ---------- 視窗程序 ----------
static void Create(HWND h) {
    A.hwnd = h;
    A.dpi = GetDpiForWindow(h);
    for (int k = 0; k < 6; k++)
        A.gb[k] = CreateWindowW(L"BUTTON", kBtnText[k], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, h, (HMENU)(INT_PTR)(ID_ADD + k), nullptr, nullptr);
    A.save = CreateWindowW(L"BUTTON", L"儲存", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 10, 10, h, (HMENU)(INT_PTR)ID_SAVE, nullptr, nullptr);
    const DWORD combo = WS_CHILD | WS_VISIBLE | WS_VSCROLL | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS;
    A.sel = CreateWindowExW(0, L"COMBOBOX", L"", combo | CBS_DROPDOWN | CBS_AUTOHSCROLL, 0, 0, 10, 10, h, (HMENU)(INT_PTR)ID_SEL, nullptr, nullptr);
    A.themeSel = CreateWindowExW(0, L"COMBOBOX", L"", combo | CBS_DROPDOWNLIST, 0, 0, 10, 10, h, (HMENU)(INT_PTR)ID_THEME, nullptr, nullptr);
    for (const Theme& t : kThemes) SendMessageW(A.themeSel, CB_ADDSTRING, 0, (LPARAM)t.name);
    SendMessageW(A.themeSel, CB_SETCURSEL, A.cfg.theme, 0);
    A.digitSel = CreateWindowExW(0, L"COMBOBOX", L"", combo | CBS_DROPDOWNLIST, 0, 0, 10, 10, h, (HMENU)(INT_PTR)ID_DIGIT, nullptr, nullptr);
    SendMessageW(A.digitSel, CB_ADDSTRING, 0, (LPARAM)L"預設（跟隨主題）");
    for (int i = 0; i < kDigitStyleCount; i++) {
        wchar_t item[32];
        swprintf_s(item, L"%02d %s", i + 1, kDigitStyles[i].name);
        SendMessageW(A.digitSel, CB_ADDSTRING, 0, (LPARAM)item);
    }
    SendMessageW(A.digitSel, CB_SETCURSEL, A.cfg.digit, 0);
    for (int i = 0; i < kMaxCounters; i++) {
        int base = ID_CTR_BASE + i * 10;
        for (int k = 0; k < K_N; k++) {
            HMENU id = (HMENU)(INT_PTR)(base + k);
            if (k <= K_S) {
                DWORD st = WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | (k == K_LABEL ? 0 : (ES_NUMBER | ES_CENTER));
                A.ctl[i][k] = CreateWindowExW(0, L"EDIT", L"", st, 0, 0, 10, 10, h, id, nullptr, nullptr);
                SendMessageW(A.ctl[i][k], EM_SETLIMITTEXT, k == K_LABEL ? kMaxLabel : 2, 0);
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
    for (int k = 0; k < 6; k++) HookHover(A.gb[k], g_btnProc, BtnProc);
    HookHover(A.save, g_btnProc, BtnProc);
    for (int i = 0; i < kMaxCounters; i++) for (int k = K_START; k < K_N; k++) HookHover(A.ctl[i][k], g_btnProc, BtnProc);
    HookHover(A.sel, g_comboProc, ComboProc);
    HookHover(A.themeSel, g_comboProc, ComboProc);
    HookHover(A.digitSel, g_comboProc, ComboProc);
    ApplyColors();
    UpdateToggleText();
    for (int i = 0; i < kMaxCounters; i++) { ReadTime(i); CtrReset(A.st[i]); }
    A.ready = true;
    RefreshCombo(true);
    SetFocus(h);  // 初始焦點放在主視窗，空白鍵可直接開始／暫停
    DoLayout();
    SetTimer(h, TIMER_ID, 100, nullptr);
    A.introStart = GetTickCount64();
    SetTimer(h, TIMER_INTRO, 33, nullptr);
}

static void DefaultTimeEdits(int i) {
    A.busy = true;
    SetNum(i, K_H, 0); SetNum(i, K_M, kPresetMin[i]); SetNum(i, K_S, 0);
    A.busy = false;
    ReadTime(i); CtrReset(A.st[i]);
}
static void AddCounter() {
    if (A.cfg.count >= kMaxCounters) return;
    int n = A.cfg.count;
    std::wstring lab = PresetLabel(n);  // 依組別取內建名稱，重複時由 MakeUnique 補 (2)
    A.busy = true; SetWindowTextW(A.ctl[n][K_LABEL], lab.c_str()); A.busy = false;
    A.st[n] = CounterState();
    DefaultTimeEdits(n);
    A.cfg.count++;
    MakeUnique(n);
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
    std::wstring dflt = PresetLabel(n - 1);
    SetWindowTextW(A.ctl[n - 1][K_LABEL], dflt.c_str());
    A.busy = false;
    A.st[n - 1] = CounterState();
    DefaultTimeEdits(n - 1);
    A.cfg.count = n - 1;
    if (A.cfg.active >= A.cfg.count) A.cfg.active = A.cfg.count - 1;
    RefreshCombo(true); DoLayout();
}

static bool InTextInput() {  // 焦點在輸入框（含下拉選單的文字框）時，空白鍵應照常輸入文字
    HWND f = GetFocus();
    if (!f) return false;
    wchar_t cls[16] = {};
    GetClassNameW(f, cls, 16);
    return _wcsicmp(cls, L"Edit") == 0 || _wcsicmp(cls, L"ComboBox") == 0;
}
static void ToggleCurrent() {  // 空白鍵：開始／暫停目前顯示的組別
    CtrToggle(A.st[Cur()], GetTickCount64());
    RefreshCombo();
    InvalidateRect(A.hwnd, nullptr, FALSE);
}

// 套用主題或數字風格的預設色：數字色回到風格（或主題）預設、背景色回到主題值
static void ApplyDefaults() {
    A.cfg.fg = DigitDefaultFg(A.cfg.theme, A.cfg.digit);
    A.cfg.bg = kThemes[A.cfg.theme].bg;
    ApplyColors();
}

static void OnCommand(int id, int code) {
    if ((id == ID_SEL || id == ID_THEME || id == ID_DIGIT) && (code == CBN_DROPDOWN || code == CBN_CLOSEUP))
        InvalidateRect(id == ID_SEL ? A.sel : (id == ID_THEME ? A.themeSel : A.digitSel), nullptr, FALSE);
    if (id == ID_THEME) {
        if (code == CBN_SELCHANGE) {  // 套用主題：保留數字風格，顏色回到預設
            int s = (int)SendMessageW(A.themeSel, CB_GETCURSEL, 0, 0);
            if (s >= 0 && s < kThemeCount) {
                A.cfg.theme = s;
                ApplyDefaults();
            }
        } else if (code == CBN_CLOSEUP) SetFocus(A.hwnd);
        return;
    }
    if (id == ID_DIGIT) {
        if (code == CBN_SELCHANGE) {  // 套用數字風格：指定風格時一併換成相配主題
            int s = (int)SendMessageW(A.digitSel, CB_GETCURSEL, 0, 0);
            if (s >= 0 && s <= kDigitStyleCount) {
                A.cfg.digit = s;
                if (s > 0) {
                    A.cfg.theme = kDigitStyles[s - 1].theme;
                    SendMessageW(A.themeSel, CB_SETCURSEL, A.cfg.theme, 0);
                }
                ApplyDefaults();
            }
        } else if (code == CBN_CLOSEUP) SetFocus(A.hwnd);
        return;
    }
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
            if (s >= 0 && s < A.cfg.count) { MakeUnique(Cur()); A.cfg.active = s; RefreshCombo(true); DoLayout(); SetFocus(A.hwnd); }
        }
        return;
    }
    if (id >= ID_CTR_BASE && id < ID_CTR_BASE + kMaxCounters * 10) {
        int i = (id - ID_CTR_BASE) / 10, k = (id - ID_CTR_BASE) % 10;
        if (k >= K_H && k <= K_S && (code == EN_SETFOCUS || code == EN_KILLFOCUS)) InvalidateRect(A.hwnd, nullptr, FALSE);  // 外框焦點色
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
            A.noAutoSave = false;  // 使用者已主動覆蓋，恢復自動存檔
            SetWindowTextW(A.save, L"已儲存");
            SetTimer(A.hwnd, TIMER_SAVED, 1500, nullptr);
        } else {
            const std::wstring msg = L"無法寫入 " + A.cfgPath.substr(A.cfgPath.find_last_of(L'\\') + 1) + L"，請確認資料夾可寫入。";
            MessageBoxW(A.hwnd, msg.c_str(), L"儲存失敗", MB_OK | MB_ICONERROR);
        }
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
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT* d = (const DRAWITEMSTRUCT*)l;
        if (d->CtlType == ODT_COMBOBOX) DrawItem(d); else DrawBtn(d);
        return TRUE;
    }
    case WM_MEASUREITEM: ((MEASUREITEMSTRUCT*)l)->itemHeight = S(28); return TRUE;
    case WM_CTLCOLOREDIT: return FieldColors((HDC)w);
    case WM_ERASEBKGND: return 1;
    case WM_LBUTTONDOWN: {  // 點輸入框外框即進入輸入；點空白處取得焦點，空白鍵才能開始／暫停
        POINT pt = {(short)LOWORD(l), (short)HIWORD(l)};
        PanelRects p = Layout();
        for (int k = K_H; k <= K_S; k++) if (PtInRect(&p.edit[k], pt)) { SetFocus(A.ctl[Cur()][k]); return 0; }
        SetFocus(h);
        return 0;
    }
    case WM_PAINT: Paint(); return 0;
    case WM_SIZE: DoLayout(); return 0;
    case WM_TIMER: {
        if (w == TIMER_INTRO) {  // 載入動畫（約 0.7 秒）
            InvalidateRect(h, nullptr, FALSE);
            if (GetTickCount64() - A.introStart >= 700) { KillTimer(h, TIMER_INTRO); A.introStart = 0; }
            return 0;
        }
        if (w == TIMER_SAVED) { KillTimer(h, TIMER_SAVED); SetWindowTextW(A.save, L"儲存"); return 0; }
        tick_t now = GetTickCount64();
        for (int i = 0; i < kMaxCounters; i++) {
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
    case WM_CLOSE: if (!A.noAutoSave) SaveAll(); DestroyWindow(h); return 0;
    case WM_ENDSESSION: if (w && !A.noAutoSave) SaveAll(); return 0;
    case WM_DESTROY: KillTimer(h, TIMER_ID); PostQuitMessage(0); return 0;
    }
    if (g_wmShowMe && msg == g_wmShowMe) { ShowMain(); return 0; }  // 第二個執行個體要求顯示本視窗
    return DefWindowProcW(h, msg, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    // 單一執行個體：已在執行就喚出既有視窗後結束
    g_wmShowMe = RegisterWindowMessageW(L"TimerShowMe_8f3a1c");
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\TimerApp_8f3a1c_SingleInstance");
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(L"TimerMainWnd", nullptr);
        if (other) PostMessageW(other, g_wmShowMe, 0, 0);
        MessageBoxW(nullptr, L"倒數計時器已在執行中，不可重複開啟。\n已為你切換到執行中的視窗。", L"提醒",
                    MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
        CloseHandle(mutex);
        return 0;
    }
    GdiplusStartupInput gsi; ULONG_PTR gtok = 0;
    GdiplusStartup(&gtok, &gsi, nullptr);
    CheckEnv();

    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe;
    dir.erase(dir.find_last_of(L'\\') + 1);
    A.cfgPath = ConfigPathForExe(exe);
    const CfgLoad load = LoadConfigOrLegacy(A.cfgPath, dir + L"config.xml", A.cfg);  // 非 Ok 時 cfg 維持預設值
    if (load == CfgLoad::Rebuild) {  // 不存在或損毀：以預設值重建
        SaveConfigFile(A.cfgPath, A.cfg);
    } else if (load == CfgLoad::Unreadable) {  // 暫時無法讀取：保留原檔
        A.noAutoSave = true;
        const std::wstring msg = L"無法讀取設定檔，本次使用預設值。\n\n"
            L"關閉程式時不會自動儲存；按「儲存」則會寫入 " + A.cfgPath.substr(dir.size()) + L"（若該檔已存在會被覆蓋）。";
        MessageBoxW(nullptr, msg.c_str(), L"設定檔無法讀取", MB_OK | MB_ICONWARNING);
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
    A.iconSmall = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    HWND h = CreateWindowExW(0, wc.lpszClassName, L"倒數計時器", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w, hgt, nullptr, nullptr, inst, nullptr);
    if (!h) { DigitReleaseCache(); GdiplusShutdown(gtok); return 1; }
    SendMessageW(h, WM_SETICON, ICON_SMALL, (LPARAM)A.iconSmall);
    ShowWindow(h, show);
    UpdateWindow(h);
    if (A.cfg.fullscreen) SetFullscreen(true);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_SPACE && !InTextInput()) {  // 空白鍵：開始／暫停（忽略按住連發）
            if (!(m.lParam & (1 << 30))) ToggleCurrent();
            continue;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN && InTextInput()) { SetFocus(A.hwnd); continue; }  // Enter 確認輸入並離開輸入框
        if (m.message == WM_KEYDOWN && (m.wParam == VK_F11 || (m.wParam == VK_ESCAPE && g_full))) {  // F11 切換、Esc 離開
            SetFullscreen(m.wParam == VK_F11 ? !g_full : false);
            continue;
        } TranslateMessage(&m); DispatchMessageW(&m); }
    DigitReleaseCache();  // 靜態層快取須在 GdiplusShutdown 前釋放
    GdiplusShutdown(gtok);
    if (mutex) CloseHandle(mutex);
    return (int)m.wParam;
}

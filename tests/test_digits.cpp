// test_digits.cpp - 數字風格離螢幕繪製測試；可帶參數輸出 PNG 樣張
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#include <windows.h>
#include <gdiplus.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <vector>
#include "../src/digit_render.h"
#include "../src/digit_style.h"
#include "../src/gdip_util.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

using namespace Gdiplus;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s (style %d)\n", __LINE__, #c, g_style); fails++; } } while (0)
static int g_style = 0;

static const int kPad = 6;  // 範圍外的洋紅邊框
static const COLORREF kMagenta = RGB(255, 0, 255);

struct Shot {
    int w = 0, h = 0;
    std::vector<unsigned> px;  // 0x00RRGGBB
    unsigned at(int x, int y) const { return px[(size_t)y * w + x] & 0xFFFFFF; }
};

static DigitPaint PaintOf(int style, int w, int h) {
    const DigitStyle& s = kDigitStyles[style - 1];
    const Theme& t = kThemes[s.theme];
    return DigitPaint{style, s.fg, s.bg, t.card, Mix(t.card, t.border, t.borderPct),
                      RectF((REAL)kPad, (REAL)kPad, (REAL)w, (REAL)h), 10.0f};
}

// 比照程式：畫到相容點陣圖，再讀回像素；ms 不為空時回傳 DrawDigits 耗時
static Shot Render(const DigitPaint& p, const wchar_t* text, double* ms = nullptr) {
    Shot s;
    s.w = (int)p.area.Width + 2 * kPad;
    s.h = (int)p.area.Height + 2 * kPad;
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, s.w, s.h);
    HGDIOBJ old = SelectObject(dc, bmp);
    {
        Graphics g(dc);
        g.Clear(Col(kMagenta));
        LARGE_INTEGER f, a, b;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&a);
        DrawDigits(g, p, text);
        g.Flush(FlushIntentionSync);
        QueryPerformanceCounter(&b);
        if (ms) *ms = 1000.0 * (double)(b.QuadPart - a.QuadPart) / (double)f.QuadPart;
    }
    SelectObject(dc, old);
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = s.w;
    bi.bmiHeader.biHeight = -s.h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    s.px.resize((size_t)s.w * s.h);
    GetDIBits(dc, bmp, 0, s.h, s.px.data(), &bi, DIB_RGB_COLORS);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    return s;
}

static bool Near(unsigned px, COLORREF c, int tol) {
    return std::abs((int)((px >> 16) & 255) - (int)GetRValue(c)) <= tol && std::abs((int)((px >> 8) & 255) - (int)GetGValue(c)) <= tol &&
           std::abs((int)(px & 255) - (int)GetBValue(c)) <= tol;
}

static void Sheet(const wchar_t* path) {
    const int bw = 632, bh = 262, sw = 588, sh = 62, label = 28, gap = 10;
    const int W = gap * 4 + bw * 2 + sw, H = kDigitStyleCount * (bh + label + gap) + gap;
    Bitmap sheet(W, H, PixelFormat32bppRGB);
    {
        Graphics g(&sheet);
        g.Clear(Color(255, 128, 128, 128));
        Font font(L"Segoe UI", 18, FontStyleBold, UnitPixel);
        SolidBrush tb(Color(255, 0, 0, 0));
        for (int s = 1; s <= kDigitStyleCount; s++) {
            const int y = gap + (s - 1) * (bh + label + gap);
            wchar_t t[64];
            swprintf_s(t, L"%02d %s", s, kDigitStyles[s - 1].name);
            g.DrawString(t, -1, &font, PointF((REAL)gap, (REAL)y), &tb);
            const struct { int x, w, h; const wchar_t* text; } v[3] = {
                {gap, bw, bh, L"12:34:56"}, {gap * 2 + bw, bw, bh, L"07:89:00"}, {gap * 3 + bw * 2, sw, sh, L"12:34:56"}};
            for (const auto& it : v) {
                Shot shot = Render(PaintOf(s, it.w, it.h), it.text);
                Bitmap b(shot.w, shot.h, shot.w * 4, PixelFormat32bppRGB, (BYTE*)shot.px.data());
                g.DrawImage(&b, Rect(it.x, y + label, it.w, it.h), kPad, kPad, it.w, it.h, UnitPixel);
            }
        }
    }
    const CLSID png = {0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}};
    g_style = 0;
    CHECK(sheet.Save(path, &png) == Ok);
    wprintf(L"contact sheet: %s\n", path);
}

int wmain(int argc, wchar_t** argv) {
    GdiplusStartupInput gsi;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &gsi, nullptr);

    const int sizes[4][2] = {{588, 62}, {632, 262}, {1800, 800}, {3760, 1700}};
    for (g_style = 1; g_style <= kDigitStyleCount; g_style++) {
        const DigitStyle& st = kDigitStyles[g_style - 1];
        for (const auto& sz : sizes) {  // 範圍外不可被畫到，且畫面非空白
            const Shot s = Render(PaintOf(g_style, sz[0], sz[1]), L"12:34:56");
            bool outside = true, varied = false;
            const unsigned first = s.at(s.w / 2, s.h / 2);
            for (int y = 0; y < s.h; y++)
                for (int x = 0; x < s.w; x++) {
                    const bool in = x >= kPad && x < kPad + sz[0] && y >= kPad && y < kPad + sz[1];
                    if (!in) { if (!Near(s.at(x, y), kMagenta, 0)) outside = false; }
                    else if (s.at(x, y) != first) varied = true;
                }
            CHECK(outside);
            CHECK(varied);
        }
        const DigitPaint p = PaintOf(g_style, 632, 262);
        std::vector<Shot> digits;
        for (int d = 0; d < 10; d++) {
            wchar_t t[16];
            swprintf_s(t, L"%d%d:%d%d:%d%d", d, d, d, d, d, d);
            digits.push_back(Render(p, t));
        }
        for (int a = 0; a < 10; a++)
            for (int b = 0; b < a; b++) CHECK(digits[a].px != digits[b].px);

        {  // 固定格位：只改最後一位，左側像素不變
            const Shot a = Render(p, L"00:00:01"), b = Render(p, L"00:00:02");
            const DigitCells c = DigitLayout(0, 0, 632, 262, st.aspect, st.gap, st.colon);
            const int limit = kPad + (int)(c.x[7] - 0.25f * c.h);
            bool same = true;
            for (int y = 0; y < a.h; y++)
                for (int x = 0; x < limit; x++) if (a.at(x, y) != b.at(x, y)) same = false;
            CHECK(same);
            CHECK(a.px != b.px);
        }
        {  // 點亮部分須出現數字色
            const Shot s = Render(p, L"12:34:56");
            int n = 0;
            for (unsigned v : s.px) if (Near(v, st.fg, 12)) n++;
            CHECK(n >= 50);
        }
        {  // 無寫死顏色：黑字白底灰框應全為灰階
            DigitPaint q = p;
            q.fg = RGB(0, 0, 0); q.surface = RGB(255, 255, 255); q.card = RGB(255, 255, 255); q.border = RGB(128, 128, 128);
            const Shot s = Render(q, L"12:34:56");
            bool gray = true;
            for (int y = kPad; y < kPad + 262; y++)
                for (int x = kPad; x < kPad + 632; x++) {
                    const unsigned v = s.at(x, y);
                    const int r = (v >> 16) & 255, gr = (v >> 8) & 255, bl = v & 255;
                    if (std::abs(r - gr) > 6 || std::abs(r - bl) > 6 || std::abs(gr - bl) > 6) gray = false;
                }
            CHECK(gray);
        }
        {  // 快取：相同輸入像素一致，換色後輸出改變
            const Shot a = Render(p, L"12:34:56"), b = Render(p, L"12:34:56");
            CHECK(a.px == b.px);
            DigitPaint q = p;
            q.fg = RGB(255, 0, 0);
            CHECK(Render(q, L"12:34:56").px != a.px);
        }
    }

    {  // GDI 物件不得累積
        g_style = 0;
        const HANDLE me = GetCurrentProcess();
        Render(PaintOf(1, 632, 262), L"12:34:56");
        const DWORD before = GetGuiResources(me, GR_GDIOBJECTS);
        for (int i = 0; i < 200; i++) Render(PaintOf(1 + i % kDigitStyleCount, 588, 62), L"12:34:56");
        const DWORD after = GetGuiResources(me, GR_GDIOBJECTS);
        printf("GDI objects: %lu -> %lu\n", before, after);
        CHECK(after <= before);
    }

    printf("paint ms at 1800x800 (warm cache):\n");
    for (g_style = 1; g_style <= kDigitStyleCount; g_style++) {
        const DigitPaint p = PaintOf(g_style, 1800, 800);
        Render(p, L"12:34:56");
        double total = 0;
        for (int i = 0; i < 10; i++) {
            double ms = 0;
            wchar_t t[16];
            swprintf_s(t, L"88:88:8%d", i);
            Render(p, t, &ms);
            total += ms;
        }
        printf("  style %02d: %.1f\n", g_style, total / 10);
        CHECK(total / 10 <= 100);
    }

    if (argc > 1) Sheet(argv[1]);

    DigitReleaseCache();
    GdiplusShutdown(tok);
    printf(fails ? "FAILED: %d\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}

// digit_style.h - 20 種數字顯示風格的資料與版面／配色計算（不含 GDI+）
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#pragma once
#include <windows.h>
#include "theme.h"

// 面板外觀（繪製方式）
enum DigitSkin { SK_BEZEL, SK_FLAT, SK_SPORT, SK_BOARD, SK_HUD, SK_TUBE, SK_TILE, SK_LCD, SK_PIXEL, SK_DRUM,
                 SK_WALL, SK_PLATE, SK_MARQUEE, SK_PILL, SK_PCB, SK_BRASS, SK_SCOPE, SK_FACET };

struct DigitStyle {
    const wchar_t* name;
    COLORREF fg, bg;         // 預設數字色與面板底色
    int theme;               // 相配的佈景主題（kThemes 索引）
    DigitSkin skin;
    float aspect, gap, colon;  // 字寬、字距、冒號寬（皆為字高的比例）
};

inline const DigitStyle kDigitStyles[] = {  // 索引 = 風格代碼 - 1
    {L"經典七段管", HEXRGB(0x00FF00), HEXRGB(0x061006), 7, SK_BEZEL,   .56f, .16f, .22f},
    {L"現代等寬",   HEXRGB(0x00E5FF), HEXRGB(0x101820), 8, SK_FLAT,    .70f, .10f, .24f},
    {L"運動碼錶",   HEXRGB(0xFFB800), HEXRGB(0x141414), 9, SK_SPORT,   .58f, .09f, .22f},
    {L"點陣記分板", HEXRGB(0xFF6B00), HEXRGB(0x120C08), 9, SK_BOARD,   5.0f / 7, 1.0f / 7, 1.0f / 7},
    {L"十四段科幻", HEXRGB(0x00BFFF), HEXRGB(0x06101C), 8, SK_HUD,     .60f, .15f, .22f},
    {L"輝光管",     HEXRGB(0xFF5500), HEXRGB(0x140B08), 9, SK_TUBE,    .62f, .14f, .22f},
    {L"復古翻頁鐘", HEXRGB(0xFFFFFF), HEXRGB(0x1C1C1E), 6, SK_TILE,    .74f, .07f, .20f},
    {L"經典液晶",   HEXRGB(0x1F2622), HEXRGB(0xB9C4B0), 3, SK_LCD,     .56f, .14f, .20f},
    {L"極粗黑體",   HEXRGB(0x39FF14), HEXRGB(0x0A0F0A), 7, SK_FLAT,    .68f, .07f, .26f},
    {L"八位元像素", HEXRGB(0x00F0FF), HEXRGB(0x0A0A1E), 8, SK_PIXEL,   5.0f / 7, 1.0f / 7, 1.0f / 7},
    {L"機械里程錶", HEXRGB(0xF5F5F5), HEXRGB(0x161616), 6, SK_DRUM,    .66f, .04f, .16f},
    {L"霓虹燈管",   HEXRGB(0xFF4D00), HEXRGB(0x0E0B12), 6, SK_WALL,    .56f, .20f, .22f},
    {L"軍規鏤空",   HEXRGB(0xE6C229), HEXRGB(0x23261C), 7, SK_PLATE,   .60f, .12f, .24f},
    {L"燈泡矩陣",   HEXRGB(0xFF9900), HEXRGB(0x17110C), 9, SK_MARQUEE, 5.0f / 7, 1.0f / 7, 1.0f / 7},
    {L"圓滑膠囊",   HEXRGB(0x00FFCC), HEXRGB(0x0B1A1C), 7, SK_PILL,    .56f, .18f, .20f},
    {L"電路走線",   HEXRGB(0x20FF40), HEXRGB(0x062B16), 7, SK_PCB,     .56f, .20f, .20f},
    {L"蒸汽龐克",   HEXRGB(0xE8B65A), HEXRGB(0x2A1C12), 9, SK_BRASS,   .66f, .12f, .24f},
    {L"緊湊窄體",   HEXRGB(0xE0FFFF), HEXRGB(0x10161C), 6, SK_FLAT,    .36f, .09f, .16f},
    {L"示波器線體", HEXRGB(0x00FF66), HEXRGB(0x04140C), 7, SK_SCOPE,   .56f, .20f, .20f},
    {L"多邊切面",   HEXRGB(0x0099FF), HEXRGB(0x0B1420), 8, SK_FACET,   .58f, .14f, .22f},
};
static const int kDigitStyleCount = 20;
static_assert(sizeof kDigitStyles / sizeof kDigitStyles[0] == kDigitStyleCount, "kDigitStyles 筆數不符");

// digit：0 = 跟隨主題，1..20 = 風格代碼
inline COLORREF DigitDefaultFg(int theme, int digit) {
    if (digit >= 1 && digit <= kDigitStyleCount) return kDigitStyles[digit - 1].fg;
    return kThemes[theme >= 0 && theme < kThemeCount ? theme : 0].text;
}

// 數字正後方的底色：未自訂背景時用風格底色，自訂背景時用背景色
inline COLORREF DigitSurface(int theme, int digit, COLORREF bg) {
    if (digit >= 1 && digit <= kDigitStyleCount && bg == kThemes[theme >= 0 && theme < kThemeCount ? theme : 0].bg)
        return kDigitStyles[digit - 1].bg;
    return bg;
}

// 明暗推導：數字明暗只往 inkPole、底板明暗只往 surfPole，對比度不會低於檢查值
struct DigitInk {
    COLORREF fg, surface, inkPole, surfPole;
    COLORREF Hot(int pct) const { return Mix(fg, inkPole, pct); }
    COLORREF Deep(int pct) const { return Mix(surface, surfPole, pct); }
    COLORREF Ghost(int pct) const { return Mix(surface, fg, pct); }
};

inline DigitInk MakeInk(COLORREF fg, COLORREF surface) {
    const bool light = WcagLum(fg) > WcagLum(surface);
    const COLORREF white = RGB(255, 255, 255), black = RGB(0, 0, 0);
    return DigitInk{fg, surface, light ? white : black, light ? black : white};
}

// HH:MM:SS 的 8 個固定格位（索引 2、5 為冒號）
struct DigitCells {
    float x[8];
    float y, h, w, colonW;
};

inline DigitCells DigitLayout(float ax, float ay, float aw, float ah, float aspect, float gap, float colon) {
    DigitCells c = {};
    const float units = 6 * aspect + 2 * colon + 7 * gap;
    const float byH = ah * 0.72f, byW = aw * 0.92f / units;
    c.h = byH < byW ? byH : byW;
    c.w = aspect * c.h;
    c.colonW = colon * c.h;
    c.y = ay + (ah - c.h) / 2;
    float x = ax + (aw - units * c.h) / 2;
    for (int i = 0; i < 8; i++) {
        c.x[i] = x;
        x += (i == 2 || i == 5 ? c.colonW : c.w) + gap * c.h;
    }
    return c;
}

// theme.h - 佈景主題色票（全部集中於此）與衍生配色
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#pragma once
#include <windows.h>
#include <string>
#include "contrast.h"

// 由 0xRRGGBB 轉為 COLORREF
#define HEXRGB(v) RGB(((v) >> 16) & 255, ((v) >> 8) & 255, (v) & 255)

struct Theme {
    const wchar_t* name;  // 同時是 config.xml 儲存的值與選單文字
    bool dark;
    COLORREF bg, card, border;
    int borderPct;        // 邊框色疊在卡片上的不透明度（%）
    COLORREF text, sub, accent;
};

inline const Theme kThemes[] = {  // 第 0 組為預設
    {L"清爽辦公（淺）",   false, HEXRGB(0xF4F6F9), HEXRGB(0xFFFFFF), HEXRGB(0xCBD5E1), 100, HEXRGB(0x1E293B), HEXRGB(0x475569), HEXRGB(0x2563EB)},
    {L"護眼紙張（淺）",   false, HEXRGB(0xF5F3EF), HEXRGB(0xFFFFFF), HEXRGB(0xCBD5E1), 100, HEXRGB(0x292524), HEXRGB(0x57534E), HEXRGB(0x0F766E)},
    {L"極簡冷灰（淺）",   false, HEXRGB(0xEEF2F6), HEXRGB(0xFFFFFF), HEXRGB(0xCBD5E1), 100, HEXRGB(0x0F172A), HEXRGB(0x475569), HEXRGB(0x0284C7)},
    {L"晨霧鼠尾草（淺）", false, HEXRGB(0xF2F6F4), HEXRGB(0xFFFFFF), HEXRGB(0xCBD5E1), 100, HEXRGB(0x1B2B25), HEXRGB(0x4A6158), HEXRGB(0x059669)},
    {L"溫潤砂岩（淺）",   false, HEXRGB(0xF8F4F0), HEXRGB(0xFFFFFF), HEXRGB(0xD6D3D1), 100, HEXRGB(0x2E231C), HEXRGB(0x615247), HEXRGB(0xC2410C)},
    {L"霧面薰衣（淺）",   false, HEXRGB(0xF5F3F8), HEXRGB(0xFFFFFF), HEXRGB(0xCBD5E1), 100, HEXRGB(0x241E30), HEXRGB(0x574D68), HEXRGB(0x6D28D9)},
    {L"沉穩石墨（深）",   true,  HEXRGB(0x1E222A), HEXRGB(0x282C34), HEXRGB(0xFFFFFF), 10,  HEXRGB(0xE2E8F0), HEXRGB(0x94A3B8), HEXRGB(0x38BDF8)},
    {L"柔和深綠（深）",   true,  HEXRGB(0x1A201E), HEXRGB(0x232B28), HEXRGB(0xFFFFFF), 10,  HEXRGB(0xE2ECE9), HEXRGB(0x9BB0A8), HEXRGB(0x34D399)},
    {L"午夜深藍（深）",   true,  HEXRGB(0x141B29), HEXRGB(0x1D273B), HEXRGB(0xFFFFFF), 10,  HEXRGB(0xE2E8F0), HEXRGB(0x94A3B8), HEXRGB(0x60A5FA)},
    {L"暖炭琥珀（深）",   true,  HEXRGB(0x1F1D1B), HEXRGB(0x2A2724), HEXRGB(0xFFFFFF), 10,  HEXRGB(0xEFECE6), HEXRGB(0xA8A29E), HEXRGB(0xF59E0B)},
};
static const int kThemeCount = (int)(sizeof kThemes / sizeof kThemes[0]);

// 依名稱找主題，找不到回傳 -1
inline int FindTheme(const std::wstring& name) {
    for (int i = 0; i < kThemeCount; i++) if (name == kThemes[i].name) return i;
    return -1;
}

inline COLORREF Mix(COLORREF a, COLORREF b, int pct) {  // a 與 b 依 pct% 混合
    return RGB(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * pct / 100, GetGValue(a) + (GetGValue(b) - GetGValue(a)) * pct / 100,
               GetBValue(a) + (GetBValue(b) - GetBValue(a)) * pct / 100);
}

// 以 color 作為文字色：對比不足 4.5:1 時逐步往主要文字色靠攏
inline COLORREF Ink(COLORREF color, COLORREF surface, COLORREF text) {
    for (int p = 0; p < 100; p += 10) {
        COLORREF c = Mix(color, text, p);
        if (WcagContrast(c, surface) >= 4.5) return c;
    }
    return text;
}

struct Palette {
    bool dark;
    COLORREF bg, card, border, text, sub, accent, digits, ok, warn, danger;
};

// fg／bg 為目前的數字色與背景色；背景色與主題不同（使用者自訂）時，其餘顏色由背景色推導
inline Palette MakePalette(int theme, COLORREF fg, COLORREF bg) {
    const Theme& t = kThemes[theme >= 0 && theme < kThemeCount ? theme : 0];
    Palette p = {t.dark, t.bg, t.card, Mix(t.card, t.border, t.borderPct), t.text, t.sub, t.accent, fg, 0, 0, 0};
    if (bg != t.bg) {
        p.bg = bg;
        p.dark = BestBlackOrWhite(bg) == RGB(255, 255, 255);
        p.card = Mix(bg, RGB(255, 255, 255), 6);
        p.text = p.sub = BestBlackOrWhite(p.card);
        p.border = Mix(p.card, p.text, 18);
    }
    // 狀態色：執行／成功、警告／暫停、刪除／停止
    p.ok = p.dark ? HEXRGB(0x4ADE80) : HEXRGB(0x16A34A);
    p.warn = p.dark ? HEXRGB(0xFBBF24) : HEXRGB(0xD97706);
    p.danger = p.dark ? HEXRGB(0xF87171) : HEXRGB(0xDC2626);
    return p;
}

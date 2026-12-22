// digit_render.h - 數字顯示風格的繪製介面（GDI+）
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#pragma once
#include <windows.h>
#include <gdiplus.h>

struct DigitPaint {
    int style;                            // 風格代碼 1..20
    COLORREF fg, surface, card, border;   // 數字色、數字底色、卡片色、邊框色
    Gdiplus::RectF area;                  // 繪製範圍（整數對齊）
    float radius;                         // 面板圓角
};

// text 須為 "HH:MM:SS"（8 字元）
void DrawDigits(Gdiplus::Graphics& g, const DigitPaint& p, const wchar_t* text);
// 釋放靜態層快取；必須在 GdiplusShutdown 之前呼叫
void DigitReleaseCache();

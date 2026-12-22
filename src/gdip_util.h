// gdip_util.h - GDI+ 共用小工具
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#pragma once
#include <windows.h>
#include <gdiplus.h>

// COLORREF 轉 GDI+ 顏色
inline Gdiplus::Color Col(COLORREF c, int a = 255) { return Gdiplus::Color((BYTE)a, GetRValue(c), GetGValue(c), GetBValue(c)); }

// 在路徑加入圓角矩形
inline void RoundRectPath(Gdiplus::GraphicsPath& p, Gdiplus::RectF r, Gdiplus::REAL rad) {
    Gdiplus::REAL d = rad * 2;
    p.AddArc(r.X, r.Y, d, d, 180, 90);
    p.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    p.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    p.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    p.CloseFigure();
}

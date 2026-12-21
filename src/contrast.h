// contrast.h - WCAG 2.x 對比度計算
// 作者：嘸用  GitHub: https://github.com/mybobtw
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#pragma once
#include <windows.h>
#include <cmath>

inline double WcagLin(int v) {
    double c = v / 255.0;
    return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}
inline double WcagLum(COLORREF c) {
    return 0.2126 * WcagLin(GetRValue(c)) + 0.7152 * WcagLin(GetGValue(c)) + 0.0722 * WcagLin(GetBValue(c));
}
inline double WcagContrast(COLORREF a, COLORREF b) {
    double la = WcagLum(a), lb = WcagLum(b);
    double hi = la > lb ? la : lb, lo = la > lb ? lb : la;
    return (hi + 0.05) / (lo + 0.05);
}
// 回傳與 against 反差較高的黑或白（最差亦 >= 4.58:1）
inline COLORREF BestBlackOrWhite(COLORREF against) {
    return WcagContrast(RGB(0, 0, 0), against) >= WcagContrast(RGB(255, 255, 255), against) ? RGB(0, 0, 0) : RGB(255, 255, 255);
}

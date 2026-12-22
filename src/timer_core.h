// timer_core.h - 純邏輯：倒數狀態機（以 GetTickCount64 為時間基準，避免漂移）
// 作者：嘸用  GitHub: https://github.com/mybobtw
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#pragma once
#include <cstdint>

typedef unsigned long long tick_t;

struct CounterState {
    tick_t endTick = 0;   // 絕對結束時間（GetTickCount64 基準）
    tick_t remainMs = 0;  // 非執行中時的剩餘毫秒
    tick_t setMs = 0;     // 設定的倒數毫秒
    bool running = false;
    bool paused = false;  // 中途暫停（此時修改設定值不覆蓋剩餘時間）
};

inline tick_t HmsToMs(int h, int m, int s) {
    return ((tick_t)h * 3600 + (tick_t)m * 60 + (tick_t)s) * 1000;
}
inline void CtrStart(CounterState& c, tick_t now) {
    if (c.running) return;
    if (c.remainMs == 0) c.remainMs = c.setMs;  // 已歸零：從設定時間重新開始
    if (c.remainMs == 0) return;                // 未設定時間不啟動
    c.endTick = now + c.remainMs;
    c.running = true;
    c.paused = false;
}
inline void CtrPause(CounterState& c, tick_t now) {
    if (!c.running) return;
    c.remainMs = c.endTick > now ? c.endTick - now : 0;
    c.running = false;
    c.paused = true;
}
inline void CtrReset(CounterState& c) {
    c.running = false;
    c.paused = false;
    c.remainMs = c.setMs;
}
inline void CtrSetTime(CounterState& c, tick_t ms) {
    c.setMs = ms;
    if (!c.running && !c.paused) c.remainMs = ms;
}
// 空白鍵：執行中 → 暫停；否則開始（已歸零的處理見 CtrStart）
inline void CtrToggle(CounterState& c, tick_t now) {
    if (c.running) CtrPause(c, now);
    else CtrStart(c, now);
}
// 回傳 true 代表「剛好」歸零（僅回傳一次）
inline bool CtrTick(CounterState& c, tick_t now) {
    if (!c.running) return false;
    if (now >= c.endTick) {
        c.remainMs = 0;
        c.running = false;
        c.paused = false;
        return true;
    }
    c.remainMs = c.endTick - now;
    return false;
}
inline tick_t CtrRemaining(const CounterState& c, tick_t now) {
    if (!c.running) return c.remainMs;
    return c.endTick > now ? c.endTick - now : 0;
}
// 顯示用秒數（進位，避免提早顯示 00:00:00）
inline tick_t CtrDisplaySec(const CounterState& c, tick_t now) {
    return (CtrRemaining(c, now) + 999) / 1000;
}

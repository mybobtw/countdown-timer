// xmlcfg.h - 設定檔（XML）讀寫（輕量純 C++ 實作，無外部 DLL）
// 作者：嘸用  GitHub: https://github.com/mybobtw
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#pragma once
#include <windows.h>
#include <string>
#include "theme.h"
#include "digit_style.h"

static const int kMaxCounters = 4;  // 內建／最多同時 4 組：2、5、10、15 分鐘
static const size_t kMaxLabel = 12;  // 組別名稱長度上限（UTF-16 字元）

// 重複名稱加上 (n)；必要時截短原名使總長不超過 kMaxLabel，且不切開代理字元對
inline std::wstring NumberedLabel(std::wstring base, int n) {
    const std::wstring suffix = L" (" + std::to_wstring(n) + L")";
    size_t keep = suffix.size() < kMaxLabel ? kMaxLabel - suffix.size() : 0;
    if (base.size() > keep) {
        if (keep > 0 && base[keep - 1] >= 0xD800 && base[keep - 1] <= 0xDBFF) keep--;
        base.resize(keep);
    }
    return base + suffix;
}

struct CounterCfg {
    std::wstring label;
    int h = 0, m = 5, s = 0;
};

struct Config {
    bool hasPos = false;
    int x = 0, y = 0, w = 720, h = 560;
    bool fullscreen = false;
    bool mute = false;
    int count = 4;                       // 1..4（預設內建 4 組）
    int active = 0;                      // 目前顯示的組別 0..3
    int theme = 0;                       // kThemes 索引；XML 以主題名稱儲存
    int digit = 0;                       // 數字風格：0 = 跟隨主題，1..20 = 風格代碼
    COLORREF fg = kThemes[0].text;       // 數字色（預設跟隨主題，可自訂）
    COLORREF bg = kThemes[0].bg;         // 背景色（預設跟隨主題，可自訂）
    CounterCfg c[kMaxCounters];
    Config() {
        c[0].label = L"2分鐘";  c[0].m = 2;
        c[1].label = L"5分鐘";  c[1].m = 5;
        c[2].label = L"10分鐘"; c[2].m = 10;
        c[3].label = L"15分鐘"; c[3].m = 15;
    }
};

// 讀取結果：Ok 已載入；Rebuild 不存在、損毀或過大（可用預設值重建）；Unreadable 暫時無法讀取（不可覆蓋）
enum class CfgLoad { Ok, Rebuild, Unreadable };

std::string ConfigToXml(const Config& cfg);                    // UTF-8
bool XmlToConfig(const std::string& xml, Config& cfg);        // 格式損毀回傳 false（cfg 不變）
CfgLoad LoadConfigFile(const std::wstring& path, Config& cfg);  // 僅 Ok 時變更 cfg
bool SaveConfigFile(const std::wstring& path, const Config& cfg);
// 設定檔路徑：與執行檔同目錄、同主檔名，副檔名為 .xml
std::wstring ConfigPathForExe(const std::wstring& exePath);
// 讀取 path；該檔不存在時改讀舊版 legacy，成功即另存為 path（legacy 不更動）
CfgLoad LoadConfigOrLegacy(const std::wstring& path, const std::wstring& legacy, Config& cfg);
std::string XmlEscape(const std::string& s);
std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);

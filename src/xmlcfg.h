// xmlcfg.h - config.xml 讀寫（輕量純 C++ 實作，無外部 DLL）
// 作者：嘸用  GitHub: https://github.com/mybobtw
// 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。
#pragma once
#include <windows.h>
#include <string>

static const int kMaxCounters = 4;  // 內建／最多同時 4 組：2、5、10、15 分鐘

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
    COLORREF fg = RGB(255, 209, 102);   // 暖琥珀黃 #FFD166
    COLORREF bg = RGB(15, 30, 54);      // 深海軍藍 #0F1E36
    CounterCfg c[kMaxCounters];
    Config() {
        c[0].label = L"2分鐘";  c[0].m = 2;
        c[1].label = L"5分鐘";  c[1].m = 5;
        c[2].label = L"10分鐘"; c[2].m = 10;
        c[3].label = L"15分鐘"; c[3].m = 15;
    }
};

std::string ConfigToXml(const Config& cfg);                    // UTF-8
bool XmlToConfig(const std::string& xml, Config& cfg);        // 格式損毀回傳 false（cfg 不變）
bool LoadConfigFile(const std::wstring& path, Config& cfg);   // 檔案不存在或損毀回傳 false
bool SaveConfigFile(const std::wstring& path, const Config& cfg);
std::string XmlEscape(const std::string& s);
std::wstring Utf8ToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);

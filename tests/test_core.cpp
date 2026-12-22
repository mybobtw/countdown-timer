// test_core.cpp - 單元測試：XML 讀寫、WCAG 對比度、計時狀態機
// 作者：嘸用  GitHub: https://github.com/mybobtw
#include <cstdio>
#include "../src/timer_core.h"
#include "../src/contrast.h"
#include "../src/xmlcfg.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
    // XML 往返與跳脫
    Config a;
    a.c[0].label = L"a<b>&\"'中文";
    a.count = 4; a.active = 3; a.mute = true; a.fullscreen = true; a.hasPos = true; a.x = -10; a.y = 20; a.w = 800; a.h = 600;
    a.fg = RGB(255, 255, 255); a.c[1].h = 2; a.c[1].m = 30; a.c[1].s = 15;
    std::string x = ConfigToXml(a);
    CHECK(x.find("a&lt;b&gt;&amp;&quot;&apos;") != std::string::npos);
    Config b;
    CHECK(XmlToConfig(x, b));
    CHECK(b.c[0].label == a.c[0].label);
    CHECK(b.count == 4 && b.active == 3 && b.mute && b.fullscreen && b.hasPos && b.x == -10 && b.w == 800);
    CHECK(b.fg == RGB(255, 255, 255) && b.bg == kThemes[0].bg && b.theme == 0);
    CHECK(b.c[1].h == 2 && b.c[1].m == 30 && b.c[1].s == 15);
    // 預設內建四組：2／5／10／15 分鐘
    { Config n; CHECK(n.count == 4 && n.c[0].m == 2 && n.c[1].m == 5 && n.c[2].m == 10 && n.c[3].m == 15 && n.c[0].label == L"2分鐘" && n.c[3].label == L"15分鐘"); }
    // 無位置時不寫 x/y，重新讀取仍為 hasPos=false
    { Config n; std::string nx = ConfigToXml(n); Config r; CHECK(XmlToConfig(nx, r) && !r.hasPos); }
    // 損毀 / 非法
    Config d;
    CHECK(!XmlToConfig("", d));
    CHECK(!XmlToConfig("<config><window", d));
    CHECK(!XmlToConfig("<other/>", d));
    CHECK(!XmlToConfig("<config></conf>", d));
    CHECK(!XmlToConfig("<config>&bad;</config>", d));
    CHECK(!XmlToConfig(x + "<x/>", d));
    // 數值夾限與預設
    CHECK(XmlToConfig("<config version=\"3\"><counters count=\"9\"><counter index=\"1\" minutes=\"99\">T</counter></counters></config>", d));
    CHECK(d.count == 4 && d.c[0].m == 59 && d.c[0].label == L"T");
    // 舊版設定檔（version 1，只有 1 組）→ 改用內建四組，其他設定保留
    { Config o; CHECK(XmlToConfig("<config version=\"1\"><display foreground=\"#112233\"/><counters count=\"1\"><counter index=\"1\" minutes=\"7\">X</counter></counters></config>", o));
      CHECK(o.count == 4 && o.c[0].m == 2 && o.c[1].m == 5 && o.c[2].m == 10 && o.c[3].m == 15 && o.fg == RGB(0x11, 0x22, 0x33)); }
    // 檔案往返
    CHECK(SaveConfigFile(L"test_config.tmp.xml", a));
    Config e;
    CHECK(LoadConfigFile(L"test_config.tmp.xml", e) && e.c[0].label == a.c[0].label);
    DeleteFileW(L"test_config.tmp.xml");
    CHECK(!LoadConfigFile(L"no_such_file.xml", e));
    // 對比度
    CHECK(WcagContrast(RGB(0, 0, 0), RGB(255, 255, 255)) > 20.9);
    CHECK(WcagContrast(RGB(255, 209, 102), RGB(15, 30, 54)) >= 4.5);  // 預設琥珀黃 / 海軍藍
    CHECK(WcagContrast(RGB(40, 40, 40), RGB(0, 0, 0)) < 4.5);
    CHECK(BestBlackOrWhite(RGB(0, 0, 0)) == RGB(255, 255, 255));
    CHECK(BestBlackOrWhite(RGB(250, 250, 250)) == RGB(0, 0, 0));
    // 計時狀態機
    CounterState c;
    CtrSetTime(c, HmsToMs(0, 0, 10));
    CHECK(c.remainMs == 10000);
    CtrStart(c, 1000);
    CHECK(!CtrTick(c, 4000) && c.remainMs == 7000);
    CtrPause(c, 4000);
    CHECK(c.paused && !c.running && c.remainMs == 7000);
    CtrSetTime(c, 5000);                 // 暫停中改設定不影響剩餘
    CHECK(c.remainMs == 7000);
    CtrStart(c, 100000);
    CHECK(!CtrTick(c, 106999));
    CHECK(CtrTick(c, 107000));           // 歸零一次
    CHECK(!CtrTick(c, 108000));          // 不重複觸發
    CHECK(c.remainMs == 0 && !c.running);
    CtrReset(c);
    CHECK(c.remainMs == 5000);
    CHECK(CtrDisplaySec(c, 0) == 5);

    // 空白鍵切換：開始 → 暫停 → 繼續 → 歸零後再按重新開始
    { CounterState t; CtrSetTime(t, 5000);
      CtrToggle(t, 1000); CHECK(t.running);
      CtrToggle(t, 3000); CHECK(!t.running && t.paused && t.remainMs == 3000);
      CtrToggle(t, 4000); CHECK(t.running && t.endTick == 7000);
      CHECK(CtrTick(t, 7000));
      CtrToggle(t, 8000); CHECK(t.running && t.endTick == 13000);
      CounterState z; CtrToggle(z, 0); CHECK(!z.running);  // 未設定時間不啟動
    }

    // 佈景主題：查表與預設
    CHECK(kThemeCount == 10);
    CHECK(FindTheme(L"清爽辦公（淺）") == 0 && FindTheme(L"暖炭琥珀（深）") == 9);
    CHECK(FindTheme(L"") == -1 && FindTheme(L"不存在") == -1);
    for (int i = 0; i < kThemeCount; i++) {
        const Theme& th = kThemes[i];
        CHECK(FindTheme(th.name) == i);
        const Palette pl = MakePalette(i, th.text, th.bg);
        CHECK(pl.bg == th.bg && pl.card == th.card && pl.accent == th.accent && pl.sub == th.sub && pl.dark == th.dark);
        CHECK(pl.ok == (th.dark ? HEXRGB(0x4ADE80) : HEXRGB(0x16A34A)));
        CHECK(pl.warn == (th.dark ? HEXRGB(0xFBBF24) : HEXRGB(0xD97706)));
        CHECK(pl.danger == (th.dark ? HEXRGB(0xF87171) : HEXRGB(0xDC2626)));
        // 文字與狀態色文字在卡片、背景上皆需可讀
        for (COLORREF sf : {pl.bg, pl.card}) {
            CHECK(WcagContrast(pl.text, sf) >= 4.5 && WcagContrast(pl.sub, sf) >= 4.5);
            for (COLORREF col : {pl.accent, pl.ok, pl.warn, pl.danger}) CHECK(WcagContrast(Ink(col, sf, pl.text), sf) >= 4.5);
        }
        // 設定往返；未自訂顏色時不寫 <display>
        Config s; s.theme = i; s.fg = th.text; s.bg = th.bg;
        const std::string sx = ConfigToXml(s);
        CHECK(sx.find("<display") == std::string::npos);
        Config r; CHECK(XmlToConfig(sx, r) && r.theme == i && r.fg == th.text && r.bg == th.bg);
        // 主題上的自訂顏色需保留
        s.fg = RGB(1, 2, 3);
        CHECK(XmlToConfig(ConfigToXml(s), r) && r.theme == i && r.fg == RGB(1, 2, 3) && r.bg == th.bg);
    }
    CHECK(MakePalette(6, 0, kThemes[6].bg).border == Mix(kThemes[6].card, RGB(255, 255, 255), 10));
    CHECK(MakePalette(-1, 0, kThemes[0].bg).accent == kThemes[0].accent && MakePalette(99, 0, kThemes[0].bg).accent == kThemes[0].accent);
    // 自訂背景色：文字色依背景推導
    { const Palette pl = MakePalette(0, RGB(255, 255, 255), RGB(0, 0, 0)); CHECK(pl.dark && pl.bg == RGB(0, 0, 0) && pl.text == RGB(255, 255, 255)); }
    // 未知主題名稱：回退預設主題與其顏色
    { Config r; CHECK(XmlToConfig("<config version=\"3\"><theme name=\"nope\"/><display foreground=\"#112233\"/></config>", r));
      CHECK(r.theme == 0 && r.fg == kThemes[0].text && r.bg == kThemes[0].bg); }
    // 舊版設定檔（無 <theme>）：舊預設色改跟隨預設主題
    { Config r; CHECK(XmlToConfig("<config version=\"3\"><display foreground=\"#FFD166\" background=\"#0F1E36\"/></config>", r));
      CHECK(r.theme == 0 && r.fg == kThemes[0].text && r.bg == kThemes[0].bg); }
    // 舊版設定檔的自訂顏色成對保留
    { Config r; CHECK(XmlToConfig("<config version=\"3\"><display foreground=\"#FFFFFF\" background=\"#0F1E36\"/></config>", r));
      CHECK(r.fg == RGB(255, 255, 255) && r.bg == RGB(15, 30, 54)); }

    printf(fails ? "FAILED: %d\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}

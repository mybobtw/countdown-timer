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
    CHECK(b.fg == RGB(255, 255, 255) && b.bg == RGB(15, 30, 54));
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

    printf(fails ? "FAILED: %d\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}

// test_core.cpp - 單元測試：XML 讀寫、WCAG 對比度、計時狀態機
// 作者：嘸用  GitHub: https://github.com/mybobtw
#include <cstdio>
#include <utility>
#include <vector>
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
    CHECK(LoadConfigFile(L"test_config.tmp.xml", e) == CfgLoad::Ok && e.c[0].label == a.c[0].label);
    // 無法讀取：cfg 不變
    {   // 被其他程序獨占開啟
        HANDLE h = CreateFileW(L"test_config.tmp.xml", GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        CHECK(h != INVALID_HANDLE_VALUE);
        Config u; u.count = 2;
        CHECK(LoadConfigFile(L"test_config.tmp.xml", u) == CfgLoad::Unreadable && u.count == 2 && u.c[0].label == L"2分鐘");
        CloseHandle(h);
    }
    {   // 區段鎖定：可開啟但讀取失敗
        HANDLE h = CreateFileW(L"test_config.tmp.xml", GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        CHECK(h != INVALID_HANDLE_VALUE && LockFile(h, 0, 0, MAXDWORD, 0));
        Config u; u.count = 2;
        CHECK(LoadConfigFile(L"test_config.tmp.xml", u) == CfgLoad::Unreadable && u.count == 2 && u.c[0].label == L"2分鐘");
        UnlockFile(h, 0, 0, MAXDWORD, 0);
        CloseHandle(h);
    }
    // 可重建：空檔、損毀、過大（1MB）、不存在；cfg 不變
    for (const std::string& body : {std::string(), std::string("<config>"), std::string(1 << 20, ' ')}) {
        HANDLE h = CreateFileW(L"test_config.tmp.xml", GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD wr = 0;
        CHECK(h != INVALID_HANDLE_VALUE && WriteFile(h, body.data(), (DWORD)body.size(), &wr, nullptr) && wr == body.size());
        CloseHandle(h);
        Config u; u.count = 2;
        CHECK(LoadConfigFile(L"test_config.tmp.xml", u) == CfgLoad::Rebuild && u.count == 2);
    }
    DeleteFileW(L"test_config.tmp.xml");
    CHECK(LoadConfigFile(L"no_such_file.xml", e) == CfgLoad::Rebuild);
    CHECK(LoadConfigFile(L"no_such_dir\\no_such_file.xml", e) == CfgLoad::Rebuild);
    // 設定檔名與執行檔主檔名相同
    CHECK(ConfigPathForExe(L"C:\\app\\timer.exe") == L"C:\\app\\timer.xml");
    CHECK(ConfigPathForExe(L"C:\\app\\my.timer.EXE") == L"C:\\app\\my.timer.xml");
    CHECK(ConfigPathForExe(L"C:\\v1.0\\timer") == L"C:\\v1.0\\timer.xml");
    CHECK(ConfigPathForExe(L"C:\\工具\\倒數計時.exe") == L"C:\\工具\\倒數計時.xml");
    // 新設定檔不存在時沿用舊版 config.xml
    {
        const wchar_t* np = L"test_new.tmp.xml";
        const wchar_t* op = L"test_old.tmp.xml";
        auto exists = [](const wchar_t* p) { return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES; };
        auto write = [](const wchar_t* p, const std::string& body) {
            HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            DWORD wr = 0;
            CHECK(h != INVALID_HANDLE_VALUE && WriteFile(h, body.data(), (DWORD)body.size(), &wr, nullptr) && wr == body.size());
            CloseHandle(h);
        };
        auto read = [](const wchar_t* p) {
            std::string s(1 << 16, '\0');
            HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            DWORD rd = 0;
            CHECK(h != INVALID_HANDLE_VALUE && ReadFile(h, &s[0], (DWORD)s.size(), &rd, nullptr));
            CloseHandle(h);
            s.resize(rd);
            return s;
        };
        auto lock = [](const wchar_t* p) {  // 獨占開啟
            HANDLE h = CreateFileW(p, GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            CHECK(h != INVALID_HANDLE_VALUE);
            return h;
        };
        DeleteFileW(np); DeleteFileW(op);
        { Config u; u.count = 2; CHECK(LoadConfigOrLegacy(np, op, u) == CfgLoad::Rebuild && u.count == 2 && !exists(np)); }
        Config old; old.count = 3;
        CHECK(SaveConfigFile(op, old));
        const std::string oldBody = read(op);
        {   // 舊檔被鎖定：不可建立新檔
            HANDLE h = lock(op);
            Config u; u.count = 2;
            CHECK(LoadConfigOrLegacy(np, op, u) == CfgLoad::Unreadable && u.count == 2 && !exists(np));
            CloseHandle(h);
        }
        {   // 搬移後舊檔原封不動
            Config u;
            CHECK(LoadConfigOrLegacy(np, op, u) == CfgLoad::Ok && u.count == 3 && exists(np) && read(op) == oldBody);
            Config v; CHECK(LoadConfigFile(np, v) == CfgLoad::Ok && v.count == 3);
        }
        {   // 新檔優先
            Config n; n.count = 1; CHECK(SaveConfigFile(np, n));
            Config u; CHECK(LoadConfigOrLegacy(np, op, u) == CfgLoad::Ok && u.count == 1);
        }
        {   // 新檔被鎖定：不改讀舊檔
            HANDLE h = lock(np);
            Config u; u.count = 2;
            CHECK(LoadConfigOrLegacy(np, op, u) == CfgLoad::Unreadable && u.count == 2);
            CloseHandle(h);
        }
        {   // 新檔損毀：不改讀舊檔
            write(np, "<config>");
            Config u; u.count = 2;
            CHECK(LoadConfigOrLegacy(np, op, u) == CfgLoad::Rebuild && u.count == 2);
        }
        {   // 舊檔損毀
            DeleteFileW(np);
            write(op, "<config>");
            Config u; u.count = 2;
            CHECK(LoadConfigOrLegacy(np, op, u) == CfgLoad::Rebuild && u.count == 2 && !exists(np) && read(op) == "<config>");
        }
        DeleteFileW(np); DeleteFileW(op);
    }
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

    // 開始鍵：歸零後從設定時間重新開始；執行中無作用；未設定時間不啟動
    { CounterState t; CtrSetTime(t, 5000);
      CtrStart(t, 1000); CHECK(CtrTick(t, 6000));
      CtrStart(t, 7000); CHECK(t.running && !t.paused && t.remainMs == 5000 && t.endTick == 12000);
      CtrStart(t, 9000); CHECK(t.running && t.endTick == 12000);
      CounterState z; CtrStart(z, 1000); CHECK(!z.running && z.remainMs == 0);
    }

    // 重複名稱加序號：總長不超過上限，不切開代理字元對
    CHECK(NumberedLabel(L"ab", 2) == L"ab (2)");
    CHECK(NumberedLabel(L"12345678", 2) == L"12345678 (2)");
    CHECK(NumberedLabel(L"123456789012", 2) == L"12345678 (2)");
    CHECK(NumberedLabel(L"123456789012", 10) == L"1234567 (10)");
    CHECK(NumberedLabel(L"1234567\xD83D\xDE00zz", 2) == L"1234567 (2)");        // 邊界落在代理字元對中間
    CHECK(NumberedLabel(L"123456\xD83D\xDE00zz", 2) == L"123456\xD83D\xDE00 (2)");  // 代理字元對完整保留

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

    // 數字風格：20 組資料、名稱唯一、主題索引有效、預設對比度
    CHECK(kDigitStyleCount == 20);
    {
        static const COLORREF spec[kDigitStyleCount] = {  // 第 8、11、17 組規格未指定顏色（填 0）
            HEXRGB(0x00FF00), HEXRGB(0x00E5FF), HEXRGB(0xFFB800), HEXRGB(0xFF6B00), HEXRGB(0x00BFFF), HEXRGB(0xFF5500),
            HEXRGB(0xFFFFFF), 0, HEXRGB(0x39FF14), HEXRGB(0x00F0FF), 0, HEXRGB(0xFF4D00), HEXRGB(0xE6C229), HEXRGB(0xFF9900),
            HEXRGB(0x00FFCC), HEXRGB(0x20FF40), 0, HEXRGB(0xE0FFFF), HEXRGB(0x00FF66), HEXRGB(0x0099FF)};
        for (int i = 0; i < kDigitStyleCount; i++) {
            const DigitStyle& st = kDigitStyles[i];
            CHECK(st.name && *st.name);
            for (int j = 0; j < i; j++) CHECK(wcscmp(st.name, kDigitStyles[j].name) != 0);
            CHECK(st.theme >= 0 && st.theme < kThemeCount);
            CHECK(WcagContrast(st.fg, st.bg) >= 4.5);
            if (i != 7 && i != 10 && i != 16) CHECK(st.fg == spec[i]);
            // 風格配相配主題：往返且不寫 <display>
            Config s; s.digit = i + 1; s.theme = st.theme; s.fg = st.fg; s.bg = kThemes[st.theme].bg;
            const std::string sx = ConfigToXml(s);
            CHECK(sx.find("<display") == std::string::npos && sx.find("<digits style=") != std::string::npos);
            Config r; CHECK(XmlToConfig(sx, r) && r.digit == i + 1 && r.theme == st.theme && r.fg == st.fg && r.bg == s.bg);
        }
    }
    {  // 手動換主題、自訂顏色皆需保留
        Config s; s.digit = 5; s.theme = 0; s.fg = kDigitStyles[4].fg; s.bg = kThemes[0].bg;
        Config r; CHECK(XmlToConfig(ConfigToXml(s), r) && r.digit == 5 && r.theme == 0 && r.fg == s.fg && r.bg == s.bg);
        s.fg = RGB(1, 2, 3); s.bg = RGB(250, 250, 250);
        CHECK(XmlToConfig(ConfigToXml(s), r) && r.digit == 5 && r.theme == 0 && r.fg == s.fg && r.bg == s.bg);
    }
    {  // 預設不寫 <digits>；缺少或無效值一律為 0
        Config n; CHECK(ConfigToXml(n).find("<digits") == std::string::npos);
        Config r; r.digit = 3;
        CHECK(XmlToConfig("<config version=\"3\"><theme name=\"nope\"/></config>", r) && r.digit == 0 && r.fg == kThemes[r.theme].text);
        for (const char* v : {"0", "-3", "21", "99", "abc"}) {
            r.digit = 3;
            CHECK(XmlToConfig(std::string("<config version=\"3\"><digits style=\"") + v + "\"/></config>", r));
            CHECK(r.digit == 0 && r.fg == kThemes[0].text);
        }
    }
    // 數字底色
    CHECK(DigitSurface(0, 0, kThemes[0].bg) == kThemes[0].bg);
    CHECK(DigitSurface(7, 1, kThemes[7].bg) == kDigitStyles[0].bg);
    CHECK(DigitSurface(7, 1, RGB(1, 2, 3)) == RGB(1, 2, 3));
    for (const Theme& th : kThemes) CHECK(th.bg != RGB(0, 0, 0) && th.bg != RGB(255, 255, 255));
    // 明暗推導不得降低對比度
    {
        std::vector<std::pair<COLORREF, COLORREF>> pairs = {{RGB(0, 0, 0), RGB(255, 255, 255)}, {RGB(255, 255, 255), RGB(0, 0, 0)},
                                                            {HEXRGB(0x767676), RGB(255, 255, 255)}};
        for (const DigitStyle& st : kDigitStyles) pairs.push_back({st.fg, st.bg});
        for (const auto& pr : pairs) {
            const DigitInk k = MakeInk(pr.first, pr.second);
            const double base = WcagContrast(pr.first, pr.second);
            for (int p = 0; p <= 100; p += 5)
                CHECK(WcagContrast(k.Hot(p), k.surface) >= base && WcagContrast(k.fg, k.Deep(p)) >= base);
        }
    }
    // 固定格位版面
    for (const DigitStyle& st : kDigitStyles) {
        const DigitCells a1 = DigitLayout(0, 0, 632, 262, st.aspect, st.gap, st.colon);
        const DigitCells a2 = DigitLayout(0, 0, 1264, 524, st.aspect, st.gap, st.colon);
        CHECK(a1.y >= 0 && a1.y + a1.h <= 262 && a1.x[0] >= 0 && a1.x[7] + a1.w <= 632);
        for (int i : {0, 3, 6}) CHECK(std::fabs(a1.x[i + 1] - a1.x[i] - (a1.w + st.gap * a1.h)) < 0.01f);
        CHECK(std::fabs(a2.h - 2 * a1.h) < 0.01f && std::fabs(a2.w - 2 * a1.w) < 0.01f && std::fabs(a2.y - 2 * a1.y) < 0.01f);
        CHECK(std::fabs(a2.colonW - 2 * a1.colonW) < 0.01f);
        for (int i = 0; i < 8; i++) CHECK(std::fabs(a2.x[i] - 2 * a1.x[i]) < 0.01f);
    }

    printf(fails ? "FAILED: %d\n" : "ALL PASSED\n", fails);
    return fails ? 1 : 0;
}

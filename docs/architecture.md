# 架構

| 檔案 | 說明 |
|---|---|
| `src/main.cpp` | Win32 視窗、控制項、GDI 雙重緩衝繪製、DPI、事件處理 |
| `src/timer_core.h` | 純邏輯狀態機（開始／暫停／重設／tick），以 `GetTickCount64()` 絕對結束時間計算 |
| `src/contrast.h` | WCAG 相對亮度與對比度計算 |
| `src/xmlcfg.h/.cpp` | 輕量 XML 產生與解析（含跳脫／反跳脫、UTF-8），無外部 DLL |
| `tests/test_core.cpp` | 單元測試（XML、對比度、計時） |
| `build.bat` | MSVC 建置，輸出 `build\` |

## 要點
- 計時：開始時 `endTick = now + remainMs`；每 100ms 檢查，剩餘 = `endTick - now`。歸零 tick 只回傳一次 true，故只響一次。
- 繪製：GDI+（`SmoothingModeAntiAlias`）畫到記憶體 DC 再 `BitBlt`；`WM_ERASEBKGND` 回傳 1。GDI+ 物件皆為區域變數（RAII），啟動／結束時 `GdiplusStartup`／`GdiplusShutdown`。數字字型以 100px 量測字寬，再依可用寬高縮放。
- 配色：視窗背景 #0F1E36、數字／強調 #FFD166、輔助文字 #CBD5E1、進度條與時分秒標籤 #60A5FA；卡片 16px 圓角、1px ARGB(31,255,255,255) 邊框、微幅漸層、外圍琥珀半透明光暈。數字色與背景色仍可自訂。
- 載入動畫：啟動後 0.7 秒數字由 0 遞增（`TIMER_INTRO`）。
- 單一執行個體：命名 Mutex（`Local\\TimerApp_*`）；第二個程序以 `FindWindow` 找到既有視窗並送出註冊訊息 `TimerShowMe_*`，既有視窗顯示後第二個程序結束。
- 系統匣：`Shell_NotifyIcon`，關閉視窗（X）＝隱藏並繼續計時；右鍵選單「顯示視窗／結束」，雙擊還原；結束時存檔。
- 控制項字型：Segoe UI 18px（隨 DPI 換算）。按鈕 owner-draw：新增／移除藍、顏色紫、靜音／全螢幕橘、開始綠、暫停黃、重設紅；時分秒標籤為藍綠。
- 畫面一次只顯示選取的一組（下拉選單）；三組各自保有輸入框與狀態，非選取者隱藏但持續計時。
- 設定：關閉視窗時寫入；啟動讀取，失敗則預設值並重建。以暫存檔＋`MoveFileEx` 原子取代。
- 環境檢查：啟動時確認 Consolas 存在，缺少則提示並改用 Courier New。

# 架構

| 檔案 | 說明 |
|---|---|
| `src/main.cpp` | Win32 視窗、控制項、GDI 雙重緩衝繪製、DPI、事件處理 |
| `src/digit_style.h` | 20 組數字風格資料、底色與明暗推導（`DigitInk`）、固定格位版面（`DigitLayout`） |
| `src/digit_render.h/.cpp` | 數字風格繪製（段碼、筆畫、點陣、字型輪廓）與靜態層快取 |
| `src/gdip_util.h` | GDI+ 共用工具（`Col`、`RoundRectPath`） |
| `src/timer_core.h` | 純邏輯狀態機（開始／暫停／重設／tick），以 `GetTickCount64()` 絕對結束時間計算 |
| `src/contrast.h` | WCAG 相對亮度與對比度計算 |
| `src/theme.h` | 10 組主題色票、主題查找、衍生色盤 `Palette`（`MakePalette`、`Ink`） |
| `src/xmlcfg.h/.cpp` | 輕量 XML 產生與解析（含跳脫／反跳脫、UTF-8）、設定檔路徑與舊版檔沿用，無外部 DLL |
| `tests/test_core.cpp` | 單元測試（XML、對比度、計時、數字風格資料） |
| `tests/test_digits.cpp` | 數字風格離螢幕繪製測試與 PNG 樣張 |
| `src/app.rc` | exe 圖示與 VERSIONINFO（版本字串由 `build.bat` 產生的 `build\obj\version.h` 提供） |
| `build.bat` | MSVC 建置，輸出 `build\`；設定 `SIGN_SHA1` 時簽章，並產生 `timer.exe.sha256` |

## 要點
- 計時：開始時 `endTick = now + remainMs`（剩餘為 0 時先取設定時間）；每 100ms 檢查，剩餘 = `endTick - now`。歸零 tick 只回傳一次 true，故只響一次。
- 繪製：GDI+（`SmoothingModeAntiAlias`）畫到記憶體 DC 再 `BitBlt`；`WM_ERASEBKGND` 回傳 1。GDI+ 物件皆為區域變數（RAII），啟動／結束時 `GdiplusStartup`／`GdiplusShutdown`。數字字型以 100px 量測字寬，再依可用寬高縮放。
- 配色：色票只定義於 `theme.h`。`MakePalette` 由主題索引與目前數字色／背景色產生色盤；背景色為自訂值時，卡片、文字與邊框改由背景色推導。`ApplyColors` 重算色盤後以 `RedrawWindow` 重繪全部子視窗。數字用主要文字色；強調色／狀態色當文字時，對比不足 4.5:1 以 `Ink` 往主要文字色靠攏。卡片 12px 圓角、1px 邊框。
- 下拉選單：owner-draw 項目＋子類別化繪製收合外框（雙重緩衝）；按鈕與選單子類別化追蹤懸停。
- 載入動畫：啟動後 0.7 秒數字由 0 遞增（`TIMER_INTRO`）。
- 單一執行個體：命名 Mutex（`Local\TimerApp_*`）；第二個程序以 `FindWindow` 找到既有視窗、送出註冊訊息 `TimerShowMe_*` 讓它還原並置前，並跳出「提醒」視窗後結束。
- 無系統匣圖示：關閉視窗即結束程式（結束前自動存檔；啟動時讀不到設定檔則不存）。
- 控制項字型：Segoe UI 14px（隨 DPI 換算），時間輸入框為 17px 粗體等寬。按鈕 owner-draw：新增（強調色框）、移除（停止色框）、儲存（強調色實心）、顏色／靜音／全螢幕（中性）、開始（成功色）、暫停（警告色）、重設（停止色）。
- 畫面一次只顯示選取的一組（下拉選單）；四組各自保有輸入框與狀態，非選取者隱藏但持續計時。
- 設定：檔名為執行檔主檔名加 `.xml`（`ConfigPathForExe`），不存在時沿用舊版 `config.xml`（`LoadConfigOrLegacy`）；關閉視窗時寫入；啟動讀取（`CfgLoad`），不存在或損毀則預設值並重建，無法讀取則用預設值、不覆蓋（`noAutoSave`，手動儲存成功後解除）。以暫存檔＋`MoveFileEx` 原子取代。
- 環境檢查：啟動時確認 Consolas 存在，缺少則提示並改用 Courier New。
- 數字風格：`digit` 為 0 時沿用原本的文字繪製；1–20 由 `DrawDigits` 繪製，每個字元畫在預先算好的格位，不整串繪字。
- 靜態層快取：面板與未點亮元件畫在一張點陣圖，僅在風格、尺寸或顏色改變時重建；`DigitReleaseCache` 必須在 `GdiplusShutdown` 之前呼叫。
- 明暗規則：數字的高光只往 `inkPole`、數字後方的陰影只往 `surfPole`，對比度不會低於套用前檢查值；繪製程式不寫死顏色。

# 倒數計時器 (Timer)

<img src="logo.png" width="96" alt="logo">

Win32 / GDI 多組倒數計時器，MSVC x64，`/MT` 靜態連結，單一免安裝 `build\timer.exe`。

## 功能
- 時／分／秒設定；開始、暫停、重設；以 `GetTickCount64()` 計時，無漂移
- 預設內建 3 組（5／10／15 分鐘），最多 3 組同時倒數（背景組別持續計時），畫面一次只顯示一組，以下拉選單切換；可在下拉選單直接改名，名稱不可重複（自動加 (2)）；「新增」「移除」調整組數
- 外觀：深海軍藍背景、琥珀黃數字、圓角漸層卡片＋琥珀光暈、青藍進度條；GDI+ 抗鋸齒、雙重緩衝
- 單一執行個體：重複啟動時不會開第二個，而是喚出既有視窗（含在系統匣時）
- 系統匣常駐：關閉視窗縮到系統匣繼續計時，右鍵選單「顯示視窗／結束」（雙擊也可還原）
- 數字（Consolas）與版面隨視窗等比例縮放；雙重緩衝；最小視窗尺寸限制；高 DPI（Per-Monitor V2）
- 自訂數字色／背景色，套用前以 WCAG 檢查對比度 ≥ 4.5:1，不足可一鍵切換黑／白或取消
- 歸零時只播放一次 `MessageBeep`，可靜音；可全螢幕顯示（按鈕或 F11 切換，Esc 離開）
- 「儲存」按鈕可隨時寫入設定；全螢幕時隱藏顏色／靜音按鈕。設定存於執行檔同目錄 `config.xml`（UTF-8），損毀或不存在時自動重建預設值

## 建置
需 Visual Studio Build Tools（含 C++ x64）。缺少時安裝：
```
winget install Microsoft.VisualStudio.2022.BuildTools --override "--add Microsoft.VisualStudio.Workload.VCTools --passive"
```
```
build.bat          :: 產出 build\timer.exe
build.bat test     :: 編譯並執行單元測試（全過 exit code 0）
```

## 文件
見 [docs/architecture.md](docs/architecture.md)、[docs/config.md](docs/config.md)、[docs/usage.md](docs/usage.md)。

## 版權與授權
- 作者：嘸用
- GitHub：https://github.com/mybobtw
- 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。

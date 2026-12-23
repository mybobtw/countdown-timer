# 倒數計時器 (Timer)

<img src="logo.png" width="96" alt="logo">

Win32 / GDI 多組倒數計時器，MSVC x64，`/MT` 靜態連結，單一免安裝 `build\timer.exe`。

## 功能
- 時／分／秒設定；開始、暫停、重設；以 `GetTickCount64()` 計時，無漂移
- 預設內建 4 組（2／5／10／15 分鐘），最多 4 組同時倒數（背景組別持續計時），畫面一次只顯示一組，以下拉選單切換；可在下拉選單直接改名，名稱不可重複（自動加 (2)，超過 12 字時截短原名）；「新增」「移除」調整組數
- 外觀：10 組佈景主題（6 淺 4 深，右上角選單即時切換）、圓角卡片與按鈕；GDI+ 抗鋸齒、雙重緩衝
- 數字風格：20 組可切換的顯示風格（七段管、點陣、輝光管、翻頁鐘、霓虹燈管等），選定時主畫面一併套用相配主題與面板
- 單一執行個體：重複啟動會跳出提醒視窗，並切換到既有視窗，不會開第二個
- 預設風格的數字（Consolas）與版面隨視窗等比例縮放；雙重緩衝；最小視窗尺寸限制；高 DPI（Per-Monitor V2）
- 自訂數字色／背景色，套用前以 WCAG 檢查對比度 ≥ 4.5:1，不足可一鍵切換黑／白或取消
- 歸零時只播放一次 `MessageBeep`，可靜音；可全螢幕顯示（按鈕或 F11 切換，Esc 離開）
- 「儲存」按鈕可隨時寫入設定；全螢幕時隱藏工具列第二列。設定存於執行檔同目錄、與執行檔同主檔名的 `.xml`（`timer.exe` 即 `timer.xml`，UTF-8），損毀或不存在時自動重建預設值（不存在且有舊版 `config.xml` 時沿用其設定）；無法讀取時提示且不覆蓋原檔

## 建置
需 Visual Studio Build Tools（含 C++ x64）。缺少時安裝：
```
winget install Microsoft.VisualStudio.2022.BuildTools --override "--add Microsoft.VisualStudio.Workload.VCTools --passive"
```
```
build.bat          :: 產出 build\timer.exe
build.bat test     :: 編譯並執行單元測試與繪製測試（全過 exit code 0）
```

`timer.exe` 的產品版本為建置時間 `YYYYMMDD_HHMMSS`，檔案版本為 `年.月日.時分.秒`。簽章方式見[數位簽章](docs/signing.md)。

## 文件
- [需求規格與實作對照](docs/spec.md)
- [架構](docs/architecture.md)
- [設定檔欄位](docs/config.md)
- [操作說明](docs/usage.md)
- [變更紀錄](docs/changelog.md)
- [提示詞彙整](docs/prompts.md)
- [驗證下載的 timer.exe（SHA-256）](docs/verify.md)
- [數位簽章](docs/signing.md)

## 最新版本 20261223_101314
[下載](https://github.com/mybobtw/countdown-timer/releases/tag/v20261223_101314)

### 檔案資訊
| 項目 | 內容 |
|---|---|
| 檔名 | `timer.exe` |
| 大小 | 511,304 bytes |
| 平台 | Windows x64 |
| 檔案描述 | `倒數計時器` |
| 產品名稱 | `timer` |
| 檔案版本 | `2026.1223.1013.14` |
| 產品版本 | `20261223_101314` |
| 著作權 | `© 嘸用   https://github.com/mybobtw` |
| 語言 | 繁體中文（台灣） |

### SHA-256
```
5c5855b3a1660689e13a207ef1ea4ca1f3b960a4029589461ae1a28e2663797e
```
驗證方式見 [docs/verify.md](docs/verify.md)。

### 簽章資訊
| 項目 | 內容 |
|---|---|
| 類型 | Authenticode，自簽憑證 |
| 簽署者 | `CN=Countdown Timer (self-signed)` |
| 指紋 | `35BA180EAF77158CE64F2B3770A97A70E9DF843D` |
| 有效期限 | 2026-12-22 至 2031-12-22 |
| 時間戳記 | 無 |

自簽憑證不受 Windows 信任，SmartScreen 可能警告。公開憑證：[certs/timer-selfsigned.cer](certs/timer-selfsigned.cer)。

## 版權與授權
- 作者：嘸用
- GitHub：https://github.com/mybobtw
- 授權：凡用於推廣 https://web.ija.one 者，形式不限，所有檔案皆可自由使用、修改與散佈。

# 設定檔欄位

位置：執行檔同目錄，檔名與執行檔主檔名相同、副檔名 `.xml`（`timer.exe` 即 `timer.xml`；執行檔改名時設定檔名跟著改），UTF-8。

舊版相容：該檔不存在時讀取同目錄的 `config.xml`，讀取成功即另存為新檔名；`config.xml` 不修改、不改名、不刪除。`config.xml` 存在但無法讀取時，不建立新檔。新檔已存在（含損毀）時一律不讀 `config.xml`。

```xml
<config version="3">
  <window x="100" y="100" width="720" height="560" fullscreen="0"/>
  <theme name="清爽辦公（淺）"/>
  <digits style="1"/>
  <display foreground="#FFFFFF" background="#0F1E36"/>
  <sound mute="0"/>
  <counters count="4" active="1">
    <counter index="1" hours="0" minutes="5" seconds="0">計時器 1</counter>
    ...
  </counters>
</config>
```

| 元素／屬性 | 說明 | 範圍 |
|---|---|---|
| `window@x,y` | 視窗位置；省略則由系統決定 | 螢幕外自動忽略 |
| `window@width,height` | 視窗尺寸（像素） | 200–20000 |
| `window@fullscreen` | 全螢幕（儲存的 x,y,width,height 為還原後的視窗） | 0/1 |
| `theme@name` | 佈景主題名稱；缺少或未知時用預設 | 10 組主題名稱 |
| `digits@style` | 數字顯示風格代碼；缺少或超出範圍表示跟隨主題（預設） | 1–20 |
| `display@foreground/background` | 自訂數字色／底色（`#RRGGBB`）；與主題（指定風格時為風格數字色）預設相同時省略 | |
| `sound@mute` | 靜音 | 0/1 |
| `counters@count` | 啟用組數（預設 4） | 1–4 |
| `counters@active` | 目前顯示的組別（1 起算） | 1–4 |
| `counter@index` | 組別 | 1–4 |
| `counter@hours/minutes/seconds` | 預設倒數時間 | 0–99 / 0–59 / 0–59 |
| `counter` 文字 | 標籤，已 XML 跳脫（`& < > " '`） | 最長 12 字（含重複時自動加的序號） |

`config` 的 `version` 小於 3（舊版設定檔）時，組別資料不沿用，改用內建四組（2／5／10／15 分鐘），其他設定保留。

檔案不存在、格式損毀（非良構 XML、根元素非 `config`）或大小達 1 MB 時回退預設值並重建檔案；數值超出範圍則夾限。檔案存在但無法開啟或讀取（被其他程式鎖定、權限不足等）時使用預設值但不覆蓋原檔：啟動時提示，關閉時不自動儲存，按「儲存」成功後才覆蓋並恢復自動儲存。

沒有 `<theme>` 的舊版設定檔：套用預設主題；若 `<display>` 是舊版預設色（`#FFD166`／`#0F1E36`）則改跟隨主題，自訂過的顏色予以保留。主題名稱未知時，顏色一併回到預設主題。

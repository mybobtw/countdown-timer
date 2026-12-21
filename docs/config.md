# config.xml 欄位

位置：執行檔同目錄，UTF-8。

```xml
<config version="3">
  <window x="100" y="100" width="720" height="560" fullscreen="0"/>
  <display foreground="#FFD166" background="#0F1E36"/>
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
| `display@foreground/background` | 數字色／底色（`#RRGGBB`） | |
| `sound@mute` | 靜音 | 0/1 |
| `counters@count` | 啟用組數（預設 4） | 1–4 |
| `counters@active` | 目前顯示的組別（1 起算） | 1–4 |
| `counter@index` | 組別 | 1–4 |
| `counter@hours/minutes/seconds` | 預設倒數時間 | 0–99 / 0–59 / 0–59 |
| `counter` 文字 | 標籤，已 XML 跳脫（`& < > " '`） | 最長 12 字 |

`config` 的 `version` 小於 3（舊版設定檔）時，組別資料不沿用，改用內建四組（2／5／10／15 分鐘），其他設定保留。

格式損毀（非良構 XML、根元素非 `config`）時回退預設值並重建檔案；數值超出範圍則夾限。

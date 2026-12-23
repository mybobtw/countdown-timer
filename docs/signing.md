# 數位簽章

發佈版 `timer.exe`（20261222_080410 起）以 **自簽憑證** 簽章。20261223_101314 使用下列憑證（與 20261222_080410、20261222_080753、20261223_081059 相同）：

| 項目 | 值 |
|---|---|
| 主體 | `CN=Countdown Timer (self-signed)` |
| 指紋（SHA-1） | `35BA180EAF77158CE64F2B3770A97A70E9DF843D` |
| 雜湊演算法 | SHA-256 |
| 有效期限 | 2031-12-22 |
| 公開憑證 | `certs/timer-selfsigned.cer`（Release 亦附同一檔案） |

20261222_211612 使用另一張憑證（指紋 `DCEBB5DA81240F183BADF0587E19E2174F2D4314`，該版發佈時原私鑰無法取得），其公開憑證附在該 Release。

## 重要限制
自簽憑證**不被 Windows 信任**：檔案內確實有簽章，可確認內容未被竄改、且簽署者持有對應私鑰，但 Windows 會顯示「憑證不受信任」，SmartScreen 也仍可能警告。要讓所有人免警告，需向 CA 購買程式碼簽章憑證後重新簽章。此版也未加時間戳記（避免對外連線）。

## 驗證簽章
```
signtool verify /pa /v timer.exe
```
自簽憑證預期輸出「憑證鏈結在不受信任的根憑證結束」；檢視簽署者與指紋：
```
(Get-AuthenticodeSignature .\timer.exe).SignerCertificate | Format-List Subject,Thumbprint
```
指紋必須等於上表。也可在檔案總管對 `timer.exe` →「內容」→「數位簽章」查看。

## 信任此憑證（可選，僅限你自己的電腦）
將 `timer-selfsigned.cer` 匯入「受信任的根憑證授權單位」後，驗證會顯示有效。這會讓此電腦信任該憑證簽署的任何程式，請自行評估風險。

## 自行簽章
憑證放在目前使用者的憑證存放區 `Cert:\CurrentUser\My`（私鑰不可匯出，不在儲存庫中）。建置時設定環境變數即可：
```
set SIGN_SHA1=<憑證指紋>
build.bat
```
`build.bat` 會找到 Windows SDK 的 `signtool.exe`（x64）簽章，之後才計算 `timer.exe.sha256`。簽章後檔案的雜湊值與未簽章版不同。

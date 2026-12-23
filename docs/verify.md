# 驗證下載的 timer.exe

每個 Release 附有 `timer.exe.sha256`（SHA-256 雜湊值），同一份也存放在 `checksums/<版本>.sha256`。格式為 `<雜湊值> *timer.exe`。

本機建置時，`build.bat` 也會在 `build\` 產生 `timer.exe.sha256`（自動以 `certutil` 計算）。重新編譯的檔案雜湊值會與已發佈版本不同（編譯時間戳記等），請以對應版本的雜湊值為準。

## Windows（cmd）
```
certutil -hashfile timer.exe SHA256
```
輸出的雜湊值需與 `.sha256` 檔內容完全相同（大小寫不拘）。

## Windows（PowerShell）
```
(Get-FileHash .\timer.exe -Algorithm SHA256).Hash
```

## Git Bash / Linux
將 `timer.exe` 與 `timer.exe.sha256` 放在同一資料夾後執行：
```
sha256sum -c timer.exe.sha256
```
顯示 `timer.exe: OK` 即通過。

## 已發佈版本
| 版本 | SHA-256 |
|---|---|
| 20261221_160404 | `b34c30fd689e63fdfb4bf49b06ecace8e99907281db3d9374a50af9c199e2e6e` |
| 20261222_080410 | `6deaa409f72eebd57f9aa52e752ec216628cb749b31e400275c13f6e916ffa96` |
| 20261222_080753 | `6deaa409f72eebd57f9aa52e752ec216628cb749b31e400275c13f6e916ffa96` |
| 20261222_211612 | `e63326fbe613ffe42ed48bf4932930d108970a5d93df92849d3b847c803368cc` |
| 20261223_081059 | `622012a11212059adb44a6a12d53e0f9f2d75d69940f18e3f740324008bc3bea` |
| 20261223_101314 | `5c5855b3a1660689e13a207ef1ea4ca1f3b960a4029589461ae1a28e2663797e` |

注意：雜湊值只能確認檔案未被更動。20261222_080410 起的執行檔已以自簽憑證簽章，驗證方式見 [signing.md](signing.md)。

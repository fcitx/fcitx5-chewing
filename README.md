# 混合酷音（許氏）Mixed Chewing

以 Fcitx 5 新酷音為基礎的實驗輸入法：保留許氏注音鍵位，在同一個中文模式輸入詞表內的英文單字，按空白送出「英文＋空格」。

目前開發版本：**v0.1.1，實驗版**（已發布的 v0.1.0 維持原樣）。已通過自動測試，並收到初步試打回饋；實際 Wayland 應用程式的相容性仍待持續驗證。

內建詞表已加入 **2,391 個人工整理的日常英文詞**，包括生活、工作、常見動詞變化與複數。這是有限詞表，並非完整英文辭典。逐詞按鍵測試、10 組日常片語及中文回退測試已加入測試流程。

詞表原始檔為 [data/daily-english.txt](data/daily-english.txt)，建置時嵌入模組，執行時不需另外安裝資料檔。個人詞表的新增／停用規則仍優先套用。

## 操作

| 按鍵／情境 | 行為 |
| --- | --- |
| 輸入 `Python`、`API`、`Linux` 後按空白 | 送出英文原文及一個 ASCII 空格 |
| 英文單字後按 Enter | 送出英文，不加空格 |
| 英文暫存期間按 Backspace | 刪除一個英文字母 |
| 英文暫存期間按 Escape | 取消英文暫存 |
| 英文暫存期間按 Tab | 把暫存按鍵交回許氏注音 |
| 按鍵不再符合英文前綴 | 交回注音處理 |

中文音節完成後可接著輸入英文；英文送出後可繼續打中文。

## 與原版並存

- Addon ID：`mixedchewing`；輸入法 ID：`mixed-chewing`。
- 設定、英文詞表與中文個人詞庫各自獨立。
- 安裝檔名不與原版新酷音重疊，可從 Fcitx 5 清單切回原版。
- Git 歷史保留自 [fcitx/fcitx5-chewing](https://github.com/fcitx/fcitx5-chewing) 5.1.13，基準提交為 `60096e8ef49df21de6c155d7a0785a58fcccb955`。

## 建置與測試

需要 C++20、CMake、pkg-config、Fcitx5 Core/Config 開發檔（Core >= 5.1.13）及 libchewing >= 0.13.1。測試另需 Fcitx5 TestFrontend 模組。

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

缺少測試模組時可加入 `-DBUILD_TESTING=OFF`，但不會執行測試。

## 安裝與移除

從原始碼建置後安裝：

```bash
sudo cmake --install build
```

如果使用附有 `package/` 的本機預編譯包，也可執行 `sudo bash install.sh`。Git 儲存庫不包含預編譯模組；不同電腦請重新建置。

在方便時重新啟動 Fcitx 5，進入設定新增「混合酷音（許氏）」；若找不到，取消「只顯示目前語言」。安裝不會自動切換輸入法或重新啟動程序。

以 `/usr` 為安裝前綴時，先從輸入法清單移除混合酷音，再執行：

```bash
sudo bash uninstall.sh
```

使用者設定與詞庫會保留。其他安裝前綴請依 `build/install_manifest.txt` 移除相應檔案。

## 自訂英文詞表

一般路徑為 `~/.config/fcitx5/mixed-chewing/english.txt`，每行一個純英文字母單字：

```text
# 新增術語
Codex
Kubernetes
# 停用內建單字
-git
```

比對時忽略大小寫，送出時保留輸入的大小寫。詞長上限為 64 個字母。修改後，開發版可切換到別的輸入法再切回；也可直接重新載入混合酷音模組：

```bash
busctl --user call org.fcitx.Fcitx5 /controller org.fcitx.Fcitx.Controller1 ReloadAddonConfig s mixedchewing
```

v0.1.0 的詞表實際位置為 `~/.config/mixed-chewing/english.txt`；本版已修正為上述 Fcitx 專用目錄。

一般資料路徑：

| 資料 | 路徑 |
| --- | --- |
| 輸入法設定 | `~/.config/fcitx5/conf/mixed-chewing.conf` |
| 中文個人詞庫 | `~/.local/share/mixed-chewing/chewing.sqlite3` |

Fcitx/XDG 路徑設定會影響實際位置。`MIXED_CHEWING_DATA_HOME` 可覆寫本模組的資料根目錄，供隔離測試使用。

## 已知限制

- 使用詞表判斷，尚無上下文 AI 或自動學習；任意英文、網址與含數字的識別字尚未支援。
- `in`、`is` 等短字預設不收錄，避免攔截常見許氏按鍵，可自行加入。
- 英文前綴會先顯示為英文字母，分歧後才交回注音；需要時按 Tab 消除歧義。
- 英文需從已完成的中文音節之後開始，且未開啟選字、游標在中文緩衝末端。
- 英文緊接標點目前會交回注音判斷；請先以空白或 Enter 送出英文。

## 回報問題

請提供預期內容、實際結果、逐鍵順序，以及 Fcitx 5／libchewing 版本和出現問題的應用程式。避免提供密碼或私人輸入內容。

## 授權

輸入法原始碼與新增測試為 LGPL-2.1-or-later；沿用的 `test/testchewing.cpp` 為 GPL-2.0-or-later。作者聲明見 [AUTHORS](AUTHORS)，授權全文見 [LICENSES](LICENSES)。

詳細操作與本機測試環境見 [README.txt](README.txt)，版本紀錄見 [CHANGELOG.md](CHANGELOG.md)。

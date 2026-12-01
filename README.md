# 混合酷音（許氏）Mixed Chewing

以 Fcitx 5 新酷音為基礎的獨立輸入法。保留許氏鍵位，根據本次輸入的英文前文決定短字的處理方式，減少中英切換。

目前開發版本：**v0.2.2，實驗版**。需安裝模組並重啟 Fcitx 5；已發布的 v0.1.0 不會因更新原始碼或詞表而自動取得新功能。

## 操作

- 詞表內的明確英文，如 `Python`、`English`、`desktop`，按空白送出「原文＋空格」。
- `I want to go`、`This is good`：前面的英文提高後續英文短字的權重，可繼續按空白送出。
- 沒有英文前文時，`to`、`in` 等短字按空白會出現 **1 中文（許氏）、2 英文**；也可用方向鍵選擇後按 Enter，或直接點候選。
- `is` 依使用者要求明確支援；大寫起首也是英文判斷線索。
- **Tab** 將暫存按鍵交回許氏注音。中英選擇出現時，Tab 等同選中文。
- 英文按 **Enter** 送出、不加空格；Backspace 刪除暫存字母，Escape 取消暫存。
- 許氏鍵位支援已辨識的英文接數字，如 `python3`、`win11`、`abc123`，也可繼續接字母（`a1b2`）。整段保留於暫存，可退格、取消及按空白送出。
- 支援 `tea's` 等已知單字的所有格，以及 `it's`、`don't`、`I'm` 等縮約字。
- 英文脈絡中的 ASCII 引號、括號、標點與數字會保留原樣。起始引號／括號會先暫存，待後面的單字確定方向。

## 上下文判斷

採用本機規則評分，參考最近兩個已送出的英文詞、大小寫、詞形與少量常見片語規則。確認中文組字、移動游標、刪除已送出文字、貼上／剪下／復原、切換輸入法或應用程式時，會清除可能過期的英文線索。

只使用本次輸入法工作階段內自行送出的詞，不讀取應用程式周圍文字，也不把輸入內容存為訓練紀錄。不會從其他輸入法或啟用前的文件內容推測前文。

這是有限詞庫與啟發式評分，仍會有中英歧義；低信心時讓使用者選擇。沒有保證任意英文、人名、網址或陌生識別字前綴都能自動辨識。

## 詞庫與故事驗證

- 人工整理的日常詞庫：2,398 詞。
- 電力領域詞庫：1,173 個輸入詞形，涵蓋電網監控、ICCP／SCADA、IEC 協定、保護控制、設備、儲能與規劃分析。見 [data/power-english.txt](data/power-english.txt) 及 [參考來源](data/POWER-SOURCES.md)。
- 電力詞逐詞測試小寫／全大寫送出；短縮寫與單位仍沿用上下文判斷。
- 故事詞庫：8,653 個不重複小寫詞形，涵蓋短字、人名及詞內撇號；兩份詞庫有重疊，不能直接相加。
- 語料為 *Alice's Adventures in Wonderland* 與 *The Wisdom of Father Brown*，來源與原附聲明見 [test/corpora/SOURCES.md](test/corpora/SOURCES.md)。
- 回歸測試逐字輸入故事全文並比對完整送出字串，只將換行／連續空白統一為空白，其餘大小寫、ASCII 引號、數字與標點保留。
- 故事同時用於建立詞庫與測試，通過結果代表已知語料的輸入完整性，不能視為未見文章的泛化保證。

重建詞庫：

```bash
python tools/build_story_vocabulary.py
```

## 與原版並存

Addon ID：`mixedchewing`；輸入法 ID：`mixed-chewing`。模組、設定與中文個人詞庫獨立，安裝檔名不與原版新酷音重疊。

Git 歷史保留自 [fcitx/fcitx5-chewing](https://github.com/fcitx/fcitx5-chewing) 5.1.13，基準提交 `60096e8ef49df21de6c155d7a0785a58fcccb955`。

## 建置與測試

需要 C++20、CMake、pkg-config、Fcitx5 Core/Config 開發檔（Core >= 5.1.13）、libchewing >= 0.13.1。測試另需 Fcitx5 TestFrontend。

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

測試涵蓋原版中文回歸、英文詞形／編輯／送出順序、詞表路徑與重載、中英候選與前文重設，以及故事全文比對。不提供測試模組時可設 `-DBUILD_TESTING=OFF`。

## 安裝與移除

從原始碼建置後：

```bash
sudo cmake --install build
fcitx5 -rd
```

如果使用附有 `package/` 的預編譯包，改執行 `sudo bash install.sh` 再重新啟動。預編譯包只在目前 Linux x86_64、Fcitx 5.1.24、libchewing 0.13.1 環境驗證；其他環境請重新建置。

重新啟動會中斷目前的輸入法組字，請先完成手上的文字。在 Fcitx 設定新增／選回「混合酷音（許氏）」。原版新酷音可從清單切回。

以 `/usr` 為安裝前綴時，可先從清單移除混合酷音，再執行 `sudo bash uninstall.sh` 並重新啟動 Fcitx 5；個人資料保留。其他安裝前綴請依 `build/install_manifest.txt` 移除。

## 個人詞表

一般路徑為 `~/.config/fcitx5/mixed-chewing/english.txt`。若設定 `FCITX_CONFIG_HOME` 則以它作為 Fcitx 設定根目錄；否則使用 XDG 設定根目錄下的 `fcitx5`。

每行一詞，可有詞內 ASCII 撇號；可含數字，但須以英文字母起頭；最多 64 個字元。大小寫比對不敏感，送出時保留輸入的大小寫：

```text
# 新增術語或人名
Codex
Kubernetes
# 停用內建詞或派生所有格
-git
-tea's
```

編輯後切換輸入法再切回，或明確重新載入模組：

```bash
busctl --user call org.fcitx.Fcitx5 /controller org.fcitx.Fcitx.Controller1 ReloadAddonConfig s mixedchewing
```

v0.1.0 實際讀取 `~/.config/mixed-chewing/english.txt`，新版已修正為上述 Fcitx 專用路徑。

一般設定檔為 `~/.config/fcitx5/conf/mixed-chewing.conf`，中文個人詞庫為 `~/.local/share/mixed-chewing/chewing.sqlite3`。Fcitx/XDG 路徑設定可改變實際位置；`MIXED_CHEWING_DATA_HOME` 可覆寫本模組的資料根目錄。

## 已知限制

- 未收錄的字母前綴仍可能交回注音；陌生識別字可先加入個人詞表。數字起頭、底線識別字、網址與 Unicode 彎引號不保證整段辨識。
- 英文接數字功能限定許氏／Dvorak 許氏配置，避免攔截其他配置的聲調數字。
- 英文須從已完成的中文音節後開始，且未開啟原生選字、游標在中文緩衝末端。
- 候選中的「中文」代表依許氏按鍵解讀，實際中文候選由 libchewing 接續產生。
- 目前的全文檢查是 Fcitx 測試介面模擬，實際 Wayland 應用程式仍需人工試打。

## 回報與授權

問題回報請提供想輸入的內容、實際結果、逐鍵順序、版本與應用程式；避免提供密碼或私人內容。

程式碼與新增測試為 LGPL-2.1-or-later；沿用的 `test/testchewing.cpp` 為 GPL-2.0-or-later。見 [AUTHORS](AUTHORS) 與 [LICENSES](LICENSES)。故事文字另依來源說明，保留原附聲明，不併入程式碼授權。

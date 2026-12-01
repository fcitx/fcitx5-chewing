混合酷音（許氏）0.1.1 — Fcitx 5 實驗原型

目的
保留許氏注音鍵位，讓詞表中的英文單字可以在中文模式直接輸入。
英文按空白送出原文並加一個 ASCII 空格；Enter 送出英文、不加空格。
這是詞表式原型，尚未具備上下文 AI 判斷或自動學習。

已完成
- 人工整理的 2,391 個日常英文詞，建置時直接嵌入模組。
- 獨立 Fcitx addon ID：mixedchewing；輸入法 ID：mixed-chewing。
- 預設許氏鍵位，可在獨立設定頁調整。
- 中英前綴暫存、退格、Escape 取消、Tab 強制交回注音。
- 中文緩衝在英文之前送出，英文之後能繼續輸入中文。
- 英文大小寫保留；比對詞表時不區分大小寫。
- 獨立設定檔和中文使用者詞庫，無須讀取或改寫原版個人詞庫。

安裝（本機預編譯版）
在此資料夾開啟終端機，執行：
  sudo bash install.sh
完成後，請在方便時透過桌面輸入法選單重新啟動 Fcitx 5，或登出再登入。
開啟 Fcitx 5 設定，新增「混合酷音（許氏）」。若找不到，取消「只顯示目前語言」。
安裝腳本只寫入三個新檔案，不會自動重啟、編輯輸入法清單或切換目前輸入法。
原版新酷音仍可從輸入法清單切回。

預編譯模組僅在目前這個 Linux x86_64 環境驗證：
  fcitx5 5.1.24-1.1、libchewing 0.13.1-1.1。
其他電腦或發行版請從原始碼重新建置。

先試這些操作
1. 輸入 Python，按空白 → 「Python 」。
2. 輸入 API，按空白 → 「API 」。
3. 輸入 Linux，按空白 → 「Linux 」。
4. 完成一個中文音節（含聲調或空白），接著輸入 Python 並按空白。
5. 暫存英文期間按 Backspace 刪除；Escape 取消英文暫存。
6. 如果原本要打中文但出現英文字母暫存，按 Tab 交回許氏注音，再繼續輸入。

獨立資料位置（未自訂 Fcitx/XDG 路徑時）
  設定：~/.config/fcitx5/conf/mixed-chewing.conf
  英文詞表：~/.config/fcitx5/mixed-chewing/english.txt
  中文個人詞庫：~/.local/share/mixed-chewing/chewing.sqlite3
  libchewing 可能在相同獨立資料夾建立其他輔助檔案。

自訂英文詞表
自行建立上述 english.txt，每行一個只含英文字母的詞。例如：
  Codex
  Kubernetes
  -git
# 開頭為註解；-git 表示停用內建 git。詞長上限 64 個字母。
修改後切換輸入法再切回，或呼叫 ReloadAddonConfig 重新載入 mixedchewing 模組。
v0.1.0 實際讀取 ~/.config/mixed-chewing/english.txt；本開發版已修正預設目錄。

目前限制
- 只認內建／自訂詞表，不涵蓋任意英文、網址或含數字的識別字。
- in、is 等短字預設未收錄，避免搶走常見許氏按鍵；可自行加入。
- 符合英文前綴的按鍵會暫時顯示為英文字母，分歧後才交回注音。
- 英文從空的注音音節、未開啟選字且游標在中文緩衝末端時開始。
- 未完成的注音音節後不能直接自動辨識英文；請先完成該中文音節。
- 已識別的英文需以空白或 Enter 送出；標點緊接英文目前會回到注音判斷。
- Tab 在英文暫存時用於消除歧義；其他時候沿用原本新酷音操作。
- 尚未在實際 Wayland 桌面應用程式做人工打字驗收。

從原始碼建置
需要 C++20 編譯器、CMake、pkg-config、Fcitx5 Core/Config 開發檔、
libchewing >= 0.13.1；測試另需 Fcitx5 TestFrontend 模組。
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
  cmake --build build -j2
  ctest --test-dir build --output-on-failure
安裝重新建置的版本：
  sudo cmake --install build
也可使用 DESTDIR=/暫存路徑 cmake --install build 產生打包目錄。
若缺少測試模組，可用 -DBUILD_TESTING=OFF 建置，但不會執行測試。

測試
chinese-regression：沿用上游測試，涵蓋中文輸入、候選選取、刪除與切換行為。
mixed-input：英文空白／Enter 送出、大小寫、退格取消、中文→英文→中文、
             Tab 消歧義、未完成前綴回退、切換時送出英文。
english-lexicon：自訂詞、移除內建詞、大小寫及非法詞條過濾。
測試程序的詞庫位於建置目錄；不載入使用者正在運行的 Fcitx 程序。
MIXED_CHEWING_DATA_HOME 可覆寫此模組的資料根目錄，供隔離測試使用。

移除
先從 Fcitx 設定清單移除「混合酷音（許氏）」，接著：
  sudo bash uninstall.sh
重新啟動 Fcitx 5。腳本保留個人設定與詞庫，原版新酷音可繼續使用。

來源與授權
基於官方 fcitx/fcitx5-chewing 5.1.13：
  https://github.com/fcitx/fcitx5-chewing
  commit 60096e8ef49df21de6c155d7a0785a58fcccb955
本版修改：獨立模組／設定／詞庫、預設許氏、中英暫存與詞表判斷、
建置與安裝腳本，以及新增測試。保留原作者聲明，見 AUTHORS。
輸入法原始碼與新增測試：LGPL-2.1-or-later。
沿用的 test/testchewing.cpp：GPL-2.0-or-later。
授權全文見 LICENSES/。

# 標準英文拼字詞庫

採用 [SCOWL／English Speller Database](https://github.com/en-wl/wordlist) 的 `rel-2026.02.25`，固定提交 `7e99edab8e32f9f9ea2b15f249ca8d4d67237410`。

上游官方匯出命令：

```bash
./scowl word-list --db scowl.db 60 A 1
```

範圍是美式英文、size 60、variant level 1。這是上游用於預設拼字詞典的範圍，沒有釋義，也不是唯一或涵蓋全部英文的權威字典。匯出包含上游資料庫已展開的詞形，不使用直接刪除 Hunspell `/flags` 的方式猜衍生詞。

## 正規化與結果

- 上游匯出 109,905 行。
- 目前輸入引擎僅收錄 ASCII 字母及詞內 ASCII 撇號，長度上限 64；不做去重音轉寫。
- 排除 259 行含非 ASCII 字元的形式。
- 比對統一小寫並去重後，保留 **107,648 個詞形**；實際送出仍保留輸入的大小寫。
- 來源匯出、產出檔及原附授權的 SHA-256 記錄於 [manifest.json](manifest.json)。
- 上游完整授權與來源聲明保留於 [Copyright](Copyright)，不併入本專案程式碼授權。

## 分層驗證

以這份美式字典對照既有詞庫，結果記錄於 [validation.json](validation.json)。

| 詞庫 | 詞條數 | 在標準詞表中 | 保留為擴充詞 |
| --- | ---: | ---: | ---: |
| 日常 | 2,398 | 2,368 | 30 |
| 故事 | 8,653 | 8,311 | 342 |
| 電力 | 1,173 | 526 | 647 |

未收錄只代表不在這份美式 size 60 清單，不能據此判成拼錯。英式拼法、縮寫、專有名詞與電力詞仍保留；例如 `centre`、`cancelled`、`ICCP`、`SCADA`。各層有重疊，數字不能直接相加。

## 離線檢查與更新

一般建置／使用不需要下載、SCOWL 資料庫或 Hunspell。執行測試需要 Python 3；快照完整性、授權雜湊與分層報告檢查已接入 CTest。

```bash
python tools/update_standard_dictionary.py --check
```

只修改日常／故事／電力擴充詞時，先審查差異，再更新對照報告：

```bash
python tools/update_standard_dictionary.py --audit
python tools/update_standard_dictionary.py --check
```

從固定上游版本重新產生：

```bash
git clone https://github.com/en-wl/wordlist.git /path/to/wordlist
git -C /path/to/wordlist checkout 7e99edab8e32f9f9ea2b15f249ca8d4d67237410
make -C /path/to/wordlist
python tools/update_standard_dictionary.py --upstream /path/to/wordlist
python tools/update_standard_dictionary.py --check
```

匯入器拒絕不同提交或有追蹤檔修改的上游工作目錄。未來升級版本需明確調整匯入器的 pin／版本與相應測試基準，檢查新增、刪除與授權變更後再提交。

## 執行期

標準詞庫在模組建置時嵌入；固定基底只建立一次。切換／啟用輸入法仍會檢查個人詞表，但內容未變時不重新建構十萬詞集合。相同檔案大小或時間戳的修改仍能被讀到；`-word` 停用規則繼續優先。

大詞庫增加覆蓋，也可能增加中英撞鍵。保留上下文、中英候選與 Tab 指定中文的操作，不宣稱單靠詞典就能解決語言歧義。

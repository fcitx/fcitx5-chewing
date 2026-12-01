# 故事語料來源

- Lewis Carroll，*Alice's Adventures in Wonderland*（1865）。
- G. K. Chesterton，*The Wisdom of Father Brown*（1914）。

檔案取自 NLTK 官方維護的 [Gutenberg 語料包](https://github.com/nltk/nltk_data/blob/gh-pages/packages/corpora/gutenberg.zip)，來源說明與原附聲明完整保留於 [SOURCE-NOTICE.txt](SOURCE-NOTICE.txt)。這些文字的授權／公版說明獨立於本專案程式碼授權。

`manifest.json` 記錄來源、檔案 SHA-256、詞數與測試字元數。重建詞庫：

```bash
python tools/build_story_vocabulary.py
```

測試使用內建詞庫，沒有額外注入完整測試詞表。全文逐字輸入後，比對完整送出內容；只將連續空白／換行統一成單一空白，其餘 ASCII 字母、大小寫、數字、引號與標點均保留。

這兩份語料同時用於建立詞庫與回歸測試，因此結果衡量的是已知語料的輸入完整性，不是對未見文章的泛化能力。

# 電力領域輸入詞表

`power-english.txt` 是人工整理的輸入詞形清單，涵蓋電網監控與調度、通訊／自動化、保護控制、設備、電力電子、儲能、再生能源與規劃分析。它不是標準定義表，不宣稱涵蓋所有公司、廠牌或設備特有名稱。

用來核對常見名稱與領域範圍的參考來源：

- [IEC 60870-6-802：TASE.2](https://webstore.iec.ch/en/publication/3769)
- [DNV：TASE.2／ICCP](https://www.dnv.com/training/tase-2-training-course/)
- [IEC：智慧電網系統分類](https://syc-se.iec.ch/iec-63097-smart-energy-roadmap/systems-breakdown-over-the-sgam/)
- [IEA：數位電網工具](https://www.iea.org/reports/modernising-grids-in-the-age-of-electricity/the-digital-grid-toolkit)
- [SEL：Sampled Values Process Bus](https://selinc.com/solutions/digital-secondary-systems/sampled-values/)
- [NERC：Glossary of Terms](https://www.nerc.com/glossary-of-terms)
- [PNNL：儲能用語](https://www.pnnl.gov/projects/esgc-cost-performance/terms)

詞條只保存 ASCII 字母／數字形式，統一小寫比對，送出時保留使用者鍵入的大小寫。多字用語以組成詞為主，並提供部分常用連寫形式；標準名稱中的斜線、點號、連字號由英文標點處理，例如 `ICCP/TASE.2`。

短縮寫與單位（如 CT、PT、AC、DC、kV）沿用上下文判斷。沒有英文前文且使用小寫短字時，可能需要選擇英文候選。

所有詞條都做前綴檢查、實際小寫／全大寫按鍵與空白送出測試，並保留個人詞表 `-iccp` 這類停用規則。

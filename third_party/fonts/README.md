# Fonts

| File | What | Source | Licence |
|---|---|---|---|
| `Cantarell-Regular.otf` | Cantarell 0.303, the text font of SuperTuxKart 1.5 | `data/ttf/` of github.com/supertuxkart/stk-code at tag `1.5`; SHA-256 `c4d47d7fbd61863265a39e4944331178337fb0d5d93b45a70233180b6b7df260` | SIL Open Font License 1.1 (`OFL.txt`), copyright 2019 The Cantarell Project Authors; no Reserved Font Name |

STK 0.6 draws text with PLIB's texture fonts (TXF), so `tools/make_txf.py` converts the font at build time into
`build/stage/data/fonts/Cantarell-Latin1.txf` (the characters of upstream's `DomesticMannersLatin1.txf`), and the disc
carries `OFL.txt` beside it. PORT_NOTES.md, fonts.

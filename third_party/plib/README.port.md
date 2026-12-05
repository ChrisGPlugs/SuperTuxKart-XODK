# PLIB 1.8.5, vendored

The `sg`, `ssg`, `util` (ul), `fnt` and `ssgAux` libraries of PLIB 1.8.5, from the official
`plib-1.8.5.tar.gz` (plib.sourceforge.net/dist/, sha256 485b22bf6fdc0da067e34ead5e26f002b76326f6371e2ae006415dea6a380a32).

- Licence: GNU LGPL v2 with Steve Baker's special exception for static linking (`COPYING`).
- Layout change only: every header is in `plib/` (so `#include <plib/ssg.h>` works with `-Ithird_party/plib`), and the
  sources stay in `src/<library>/`. The autotools files and the libraries STK does not use (js, net, psl, pui, puAux,
  pw, sl) are left out.
- The first commit has the files exactly as shipped; changes for XODK come in later commits, behind `#ifdef XODK`.

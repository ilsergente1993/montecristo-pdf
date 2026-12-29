# Montecristo — avvisi di terze parti / Third-party notices

Montecristo — Copyright (C) 2026 Jacopo Federici.

Montecristo è distribuito sotto **GNU Affero General Public License v3.0 o
successiva** (`AGPL-3.0-or-later`, testo in [`LICENSE`](LICENSE)). Il binario
contiene o usa i componenti elencati qui sotto, ognuno con la propria licenza.
I testi completi stanno in [`licenses/`](licenses/) e vengono installati
insieme al programma (`/usr/share/doc/<pacchetto>/` su Linux, cartella
`licenses/` accanto all'eseguibile nel `.tar.gz` e su Windows).

Montecristo is distributed under the **GNU Affero General Public License v3.0
or later**. The binary contains or uses the components listed below, each under
its own license; full texts are in `licenses/`.

## Codice sorgente corrispondente / Corresponding Source

Come richiesto dall'AGPL, il sorgente completo di ogni versione distribuita è
disponibile a chi riceve il programma: il codice di Montecristo dal repository
pubblico (tag della versione) e, per MuPDF:

- MuPDF 1.28.7: tarball upstream
  `https://mupdf.com/downloads/archive/mupdf-1.28.7-source.tar.gz`
  (SHA256 `4052527c5064dc15033f8c2d842665afd409be520c9f52945ef703e5dec9d3ea`,
  fissati in `scripts/fetch_pdfengine.py`), più le patch in
  `engine/mupdf-patches/` e i flag di compilazione in
  `cmake/BuildPdfEngine.cmake`.

As required by the AGPL, the complete source of every distributed version is
available to recipients: Montecristo's code from the public repository
(version tag) and, for MuPDF, the upstream tarball above plus the patches in
`engine/mupdf-patches/` and the build flags in `cmake/BuildPdfEngine.cmake`.

### Librerie LGPL del pacchetto Windows / LGPL libraries in the Windows package

Il pacchetto Windows contiene DLL di MSYS2 sotto LGPL (GTK 4, GLib, Pango,
GdkPixbuf, GtkSourceView 5 e le altre indicate in `licenses/msys2/`), non
modificate e collegate dinamicamente: si possono sostituire con versioni
proprie mettendo un'altra DLL con lo stesso nome nella cartella del
programma. Il sorgente corrispondente di ciascuna è il pacchetto sorgente
MSYS2 della stessa versione (`https://repo.msys2.org/mingw/sources/`, ricette
in `https://github.com/msys2/MINGW-packages`); la versione è nelle proprietà
di ciascuna DLL e, a richiesta, la comunica il Titolare. Per
almeno tre anni dalla distribuzione di ogni versione, chiunque può anche
chiedere al Titolare una copia di quel sorgente, al solo costo del supporto,
scrivendo all'indirizzo indicato in `EULA.md`.

The Windows package contains unmodified, dynamically linked LGPL DLLs from
MSYS2 (GTK 4, GLib, Pango, GdkPixbuf, GtkSourceView 5 and the others listed in
`licenses/msys2/`); they can be replaced by placing another DLL with the same
name in the program folder. Their corresponding source is the MSYS2 source
package of the same version (`https://repo.msys2.org/mingw/sources/`, recipes
at `https://github.com/msys2/MINGW-packages`). For at least three years from
the distribution of each version, anyone may also ask the Owner for a copy of
that source, for no more than the cost of the medium, at the address given in
`EULA.md`.

## Componenti compilati nel binario (tutte le varianti)

| Componente | Versione | Licenza | Copyright | Testo |
|---|---|---|---|---|
| MuPDF | 1.28.7 | AGPL-3.0-or-later | Artifex Software, Inc. | `LICENSE` |
| jbig2dec (in MuPDF) | bundled | AGPL-3.0-or-later | Artifex Software, Inc. | `LICENSE` |
| extract (in MuPDF) | bundled | AGPL-3.0-or-later | Artifex Software, Inc. | `LICENSE` |
| MuJS (in MuPDF; assente nella variante Safe) | bundled | ISC | Artifex Software, Inc. | `licenses/engine/mujs.txt` |
| FreeType (in MuPDF) | bundled | FreeType License (FTL) | The FreeType Project | `licenses/engine/freetype*.txt` |
| HarfBuzz (in MuPDF) | bundled | "Old MIT" | HarfBuzz contributors | `licenses/engine/harfbuzz.txt` |
| Little CMS (lcms2mt, in MuPDF) | bundled | MIT | Marti Maria Saguer | `licenses/engine/lcms2.txt` |
| OpenJPEG (in MuPDF) | bundled | BSD-2-Clause | Université catholique de Louvain e altri | `licenses/engine/openjpeg.txt` |
| libjpeg (in MuPDF) | bundled | IJG | Thomas G. Lane, Guido Vollbeding | `licenses/engine/libjpeg-ijg.txt` |
| zlib (in MuPDF) | bundled | Zlib | Jean-loup Gailly, Mark Adler | `licenses/engine/zlib.txt` |
| Brotli (in MuPDF) | bundled | MIT | The Brotli Authors | `licenses/engine/brotli.txt` |
| Gumbo HTML parser (in MuPDF) | bundled | Apache-2.0 | Google Inc. | `licenses/Apache-2.0.txt` |
| cmark-gfm (in MuPDF) | bundled | BSD-2-Clause e altre | John MacFarlane, GitHub | `licenses/engine/cmark-gfm.txt` |
| Profili colore sRGB e CMYK SWOP TR003 coated #3 (da colord; fonte dei dati: CGATS TR 003, NPES) | — | CC0-1.0; NPES (il TR 003 va citato come fonte) | Richard Hughes; NPES | `licenses/icc-srgb-cc0.txt`, `licenses/icc-cmyk-swop-tr003.txt` |
| Tabler Icons (65 icone in `assets/icons`) | — | MIT | Paweł Kuna | `licenses/tabler-icons.txt` |
| Elenco fiduciario UE: certificati di CA qualificate e di autorità di marcatura temporale ricavati dalla EU LOTL e dalle liste fiduciarie nazionali eIDAS (`assets/trust/`; GResource nel binario; dati pubblicati ai sensi dell'art. 22 del reg. (UE) n. 910/2014) | — | Dati pubblici della Commissione europea e degli Stati membri; nessuna licenza di riuso dichiarata nelle liste, che portano solo un'esclusione di responsabilità (la Commissione non risponde del contenuto, di competenza degli Stati membri). Termini di riuso della Commissione da verificare | Commissione europea; Stati membri dell'UE e SEE | — |

**This software is based in part on the work of the Independent JPEG Group.**

**Elenco fiduciario UE / EU trust list.** Contiene dati dalla EU List of Trusted
Lists (LOTL) della Commissione europea, CC BY 4.0, e dalle liste fiduciarie
eIDAS degli Stati membri. I certificati sono **estratti e riorganizzati** da
Montecristo (modifica dei dati originali); data di estrazione e numero di
sequenza della LOTL sono nel pannello firme del programma. Non sono dati
ufficiali né approvati dalla Commissione o dagli Stati membri, che non
rispondono del loro uso. / Contains data from the European Commission's EU
List of Trusted Lists (LOTL), CC BY 4.0, and from the Member States' eIDAS
trusted lists. The certificates have been **extracted and reorganised** by
Montecristo (a modification of the original data); extraction date and LOTL
sequence number are shown in the program's signatures panel. They are not
official data and are not endorsed by the Commission or the Member States,
which accept no liability for their use.

### Font incorporati

| Font | Licenza | Testo |
|---|---|---|
| URW base35 (Nimbus, sostituti dei 14 font standard PDF) | SIL OFL 1.1 | `licenses/fonts/urw-base35-OFL.txt` |
| Noto | SIL OFL 1.1 | `licenses/fonts/noto-OFL.txt` |
| Source Han (CJK) | SIL OFL 1.1 | `licenses/fonts/source-han-OFL.txt` |
| Charis SIL | SIL OFL 1.1 | `licenses/fonts/charis-sil-OFL.txt` |
| Droid Sans Fallback | Apache-2.0 | `licenses/fonts/droid-NOTICE.txt`, `licenses/Apache-2.0.txt` |

## Solo nella variante Full (Moduli 3D di Montecristo)

I componenti di questa tabella sono inclusi nei Moduli 3D di Montecristo (gli eseguibili `prc_worker_helper` e `u3d_worker_helper`), un prodotto a sé del Titolare con licenza propria ([`3D-MODULES-LICENSE.md`](3D-MODULES-LICENSE.md)), distribuito nella variante Full e anche separatamente; per le rispettive parti prevalgono le licenze qui sotto.

| Componente | Licenza | Testo |
|---|---|---|
| U3D / IFX (`ext/u3d`, Intel Corporation), incluso nei Moduli 3D; **modificato** da Montecristo, modifiche elencate in `ext/u3d/MODIFICATIONS.md` | Apache-2.0 | `licenses/Apache-2.0.txt` |
| Parti del decoder PRC (nei Moduli 3D: Huffman, array compressi), scritte seguendo prc-rs di Kristóf Ralovich | MIT | `licenses/prc-rs-MIT.txt` |
| zlib, usata dal modulo PRC e inclusa nei Moduli 3D | Zlib | `licenses/u3d-additional.txt` |
| Componenti inclusi in U3D (nei Moduli 3D): FNV hash, IJG libjpeg, libpng, zlib, predicates.c (Shewchuk), wcmatch, Graphics Gems IV, quaternioni di Nick Bobic | vedi testo | `licenses/u3d-additional.txt` |

## Librerie di sistema collegate dinamicamente

Non sono incluse nel pacchetto Linux (arrivano dalla distribuzione); nel
pacchetto Windows sono copiate da MSYS2 insieme alle rispettive licenze
(`licenses/msys2/`).

| Componente | Licenza |
|---|---|
| GTK 4, GLib, Pango, GdkPixbuf, GtkSourceView 5 | LGPL-2.1-or-later |
| libepoxy | MIT |
| libtiff 4.7.2 (solo Windows; importata da GTK e gdk-pixbuf) | MIT — nel pacchetto Windows è ricompilata da noi con il codec JBIG disabilitato, per non ridistribuire jbigkit (GPL-2.0-only); sorgente upstream invariato |
| OpenSSL 3 (`libcrypto`, collegata dinamicamente; firme digitali) | Apache-2.0 — `licenses/Apache-2.0.txt` |
| zxcvbn-c (Tony Evans) | MIT — `licenses/zxcvbn-c.txt` |
| Tema icone Adwaita (solo Windows) | LGPL-3.0 / CC-BY-SA-3.0 |

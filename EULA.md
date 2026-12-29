# Montecristo — Avvisi per gli utenti

*English version below. In caso di divergenza prevale il testo italiano.*

Versione: 2026-12-28 — vale per Montecristo 0.6.3 e successive.

Questo documento **non è una licenza da accettare** e non limita in alcun modo l'uso del programma, **tranne che per i Moduli 3D di Montecristo**, che hanno una licenza propria e si accettano nel programma (§1). La licenza del resto del software è la GNU Affero General Public License (§1).

---

## 1. Licenza

Montecristo è Copyright (C) 2026 Jacopo Federici. Il programma è software libero, distribuito sotto la **GNU Affero General Public License, versione 3 o (a tua scelta) qualunque versione successiva** (`AGPL-3.0-or-later`), **tranne i Moduli 3D di Montecristo**. Il testo vincolante dell'AGPL è quello inglese nel file [`LICENSE`](LICENSE) fornito con il programma; nessuna traduzione lo sostituisce.

Puoi usare il programma per qualunque scopo, studiarlo, modificarlo e ridistribuirlo, anche a pagamento, alle condizioni dell'AGPL. Per ricevere o eseguire il programma non devi accettare nulla (AGPL §9). Nessuna clausola di questo documento o del sito toglie o riduce i diritti che l'AGPL ti dà sul programma.

I **Moduli 3D di Montecristo** (i due eseguibili `prc_worker_helper` e `u3d_worker_helper`, con estensione `.exe` su Windows, presenti nella sola variante Full) non sono coperti dall'AGPL: sono software proprietario con una licenza propria, nel file [`3D-MODULES-LICENSE.md`](3D-MODULES-LICENSE.md). Sono processi separati, avviati dal programma, e comunicano con esso solo tramite byte in ingresso e una scena 3D serializzata in uscita. Al primo PDF con contenuto 3D il programma ti mostra quella licenza e ti chiede di accettarla («Accetto»). Se non accetti, i Moduli 3D non vengono usati e il resto del programma funziona normalmente, con il contenuto 3D mostrato come segnaposto. Quella licenza non limita in alcun modo i diritti che l'AGPL ti dà sul resto del programma (AGPL §9 e §10).

## 2. Codice sorgente

Il sorgente corrispondente della parte del programma sotto AGPL, per ogni versione pubblicata, è disponibile a https://github.com/ilsergente1993/montecristo-pdf, identificato dal tag della versione, insieme alle indicazioni per ottenere il sorgente esatto del motore PDF e delle altre componenti incluse (`THIRD_PARTY_NOTICES.md`). Chi riceve un pacchetto può chiederlo anche a ciao@montecristo-pdf.it. Il sorgente dei Moduli 3D di Montecristo **non è disponibile**: non sono coperti dall'AGPL. Il repository pubblico contiene al loro posto componenti sostitutivi che compilano ma non decodificano il 3D.

## 3. Componenti di terze parti

Il programma contiene o usa componenti di terzi (tra cui il motore PDF, sotto AGPL, e librerie con licenze MIT, BSD, Apache-2.0, LGPL, font SIL OFL). Ognuno resta soggetto alla propria licenza, elencata in `THIRD_PARTY_NOTICES.md` e nella cartella `licenses/`. Per le librerie LGPL hai, tra l'altro, il diritto di sostituirle con versioni modificate. I componenti di terzi contenuti nei Moduli 3D di Montecristo (la libreria U3D di Intel, zlib, parti del decoder PRC scritte seguendo prc-rs) sono elencati anch'essi in `THIRD_PARTY_NOTICES.md`, con i testi in `licenses/`; per le rispettive parti prevale la loro licenza (`3D-MODULES-LICENSE.md`, §9).

## 4. Nessuna garanzia, limiti di responsabilità

Come stabiliscono le sezioni 15 e 16 dell'AGPL, il programma è fornito **«così com'è», senza garanzia di alcun tipo**, nei limiti consentiti dalla legge applicabile. Questo **non riduce** i diritti che la legge ti riconosce in modo inderogabile.

I file PDF possono contenere contenuti attivi o malformati. Il programma riduce i rischi (permessi per link e JavaScript, variante Safe, irrobustimento), ma nessun software li esclude del tutto: apri documenti di cui ti fidi, usa la variante Safe per i file non fidati, conserva una copia dei documenti prima di salvarci sopra. Il programma non è progettato per attività in cui un suo guasto possa causare morte, lesioni o gravi danni, e un documento firmato o protetto con Montecristo non è per ciò solo valido a fini legali.

## 5. Rete e dati personali

Montecristo **non contiene telemetria**: non raccoglie né invia dati su come usi il programma, né il contenuto dei tuoi documenti, che vengono elaborati solo sul tuo dispositivo.

Nella **variante Safe** il programma non contiene codice di rete e non si collega a niente.

Nella **variante Full** ci sono due funzioni di rete, **accese di default** e spegnibili in Impostazioni (per non andare mai in rete vanno spente tutte e due):

1. **Verifica online delle firme (OCSP/CRL).** Per controllare se il certificato di una firma è stato revocato, il programma interroga il server indicato nel certificato stesso, gestito dall'autorità di certificazione.
2. **Controllo aggiornamenti.** A ogni avvio il programma chiede al sito di Montecristo se esiste una versione più recente. Non viene mai scaricato né installato nulla in automatico: se c'è una nuova versione compare solo un avviso.

Se apri un link contenuto in un documento, o permetti a un modulo PDF di eseguire JavaScript, il programma lo fa solo dopo il tuo permesso; il sito o il programma di destinazione tratta i dati secondo le proprie regole.

## 6. Nome e logo

Il nome «Montecristo» e il logo non sono concessi né dall'AGPL né dalla licenza dei Moduli 3D: le regole per usarli, anche nelle versioni modificate, sono in [`TRADEMARKS.md`](TRADEMARKS.md).

## 7. Modifiche e contatti

Questo documento può essere aggiornato con le versioni future del programma. Per informazioni e segnalazioni: ciao@montecristo-pdf.it.

---
---

# Montecristo — End-user notices (English version)

*In case of discrepancy, the Italian text above prevails.*

Version: 2026-12-28 — applies to Montecristo 0.6.3 and later.

This document **is not a licence you have to accept** and does not restrict your use of the program in any way, **except for the Montecristo 3D Modules**, which have a licence of their own that you accept inside the program (§1). The licence of the rest of the software is the GNU Affero General Public License (§1).

## 1. Licence

Montecristo is Copyright (C) 2026 Jacopo Federici. The program is free software, distributed under the **GNU Affero General Public License, version 3 or (at your option) any later version** (`AGPL-3.0-or-later`), **except for the Montecristo 3D Modules**. The binding AGPL text is the English text in the [`LICENSE`](LICENSE) file supplied with the program.

You may use the program for any purpose, study it, modify it and redistribute it, also for a fee, under the terms of the AGPL. You are not required to accept anything in order to receive or run the program (AGPL §9). Nothing in this document or on the website removes or reduces the rights the AGPL gives you over the program.

The **Montecristo 3D Modules** (the two executables `prc_worker_helper` and `u3d_worker_helper`, with the `.exe` extension on Windows, present in the Full variant only) are not covered by the AGPL: they are proprietary software with a licence of their own, in the file [`3D-MODULES-LICENSE.md`](3D-MODULES-LICENSE.md). They are separate processes, started by the program, and communicate with it only through input bytes and a serialized 3D scene as output. At the first PDF with 3D content the program shows you that licence and asks you to accept it ("Accept"). If you do not accept, the 3D Modules are not used and the rest of the program works normally, with the 3D content shown as a placeholder. That licence does not limit in any way the rights the AGPL gives you over the rest of the program (AGPL §9 and §10).

## 2. Source code

The Corresponding Source of the AGPL part of the program, for every published version, is available at https://github.com/ilsergente1993/montecristo-pdf, identified by the version tag, together with instructions for obtaining the exact source of the PDF engine and of the other included components (`THIRD_PARTY_NOTICES.md`). Recipients of a package may also request it at ciao@montecristo-pdf.it. The source of the Montecristo 3D Modules is **not available**: they are not covered by the AGPL. The public repository contains replacement components in their place, which build but do not decode 3D content.

## 3. Third-party components

The program contains or uses third-party components (including the PDF engine, under the AGPL, and libraries under the MIT, BSD, Apache-2.0 and LGPL licences, fonts under the SIL OFL). Each remains subject to its own licence, listed in `THIRD_PARTY_NOTICES.md` and in the `licenses/` folder. For LGPL libraries you have, among other things, the right to replace them with modified versions. The third-party components inside the Montecristo 3D Modules (Intel's U3D library, zlib, parts of the PRC decoder written following prc-rs) are also listed in `THIRD_PARTY_NOTICES.md`, with the texts in `licenses/`; for their respective parts their licence prevails (`3D-MODULES-LICENSE.md`, §9).

## 4. No warranty, limitation of liability

As stated in sections 15 and 16 of the AGPL, the program is provided **"as is", without warranty of any kind**, to the extent permitted by applicable law. This **does not reduce** the rights that the law grants you on a mandatory basis.

PDF files may contain active or malformed content. The program reduces the risks (permissions for links and JavaScript, the Safe variant, hardening), but no software can exclude them entirely: open documents you trust, use the Safe variant for untrusted files, and keep a copy of your documents before saving over them. The program is not designed for activities in which its failure could cause death, injury or serious damage, and a document signed or protected with Montecristo is not legally valid merely for that reason.

## 5. Network and personal data

Montecristo **contains no telemetry**: it does not collect or send data on how you use the program, nor the content of your documents, which are processed only on your device.

In the **Safe variant** the program contains no network code and connects to nothing.

In the **Full variant** there are two network functions, **on by default** and can be switched off in Settings (to never go online, switch off both):

1. **Online signature verification (OCSP/CRL).** To check whether a signature's certificate has been revoked, the program queries the server named in the certificate itself, run by the certification authority.
2. **Update check.** At every start the program asks the Montecristo website whether a newer version exists. Nothing is ever downloaded or installed automatically: if a new version exists, only a notice appears.

If you open a link contained in a document, or allow a PDF form to run JavaScript, the program does so only after your permission; the destination website or program processes data under its own rules.

## 6. Name and logo

The name "Montecristo" and the logo are licensed neither under the AGPL nor under the 3D Modules licence: the rules for using them, including in modified versions, are in [`TRADEMARKS.md`](TRADEMARKS.md).

## 7. Changes and contacts

This document may be updated with future versions of the program. For information and reports: ciao@montecristo-pdf.it.

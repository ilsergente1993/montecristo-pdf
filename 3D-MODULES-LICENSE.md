# Montecristo — Licenza dei Moduli 3D

*English version below. In caso di divergenza prevale il testo italiano.*

Versione: 2026-12-28 — vale per Montecristo 0.6.3 e successive.

Titolare: Jacopo Federici (il «Titolare»).

Questa licenza riguarda **solo i Moduli 3D**, un prodotto a sé del Titolare. Non riguarda il resto di Montecristo, che resta sotto la GNU Affero General Public License (AGPL, file [`LICENSE`](LICENSE) e [`EULA.md`](EULA.md)) e funziona anche senza i Moduli 3D.

---

## 1. Oggetto

I **Moduli 3D di Montecristo** sono i due eseguibili `prc_worker_helper` e `u3d_worker_helper` (con estensione `.exe` su Windows), che decodificano il contenuto 3D dei PDF (formati PRC e U3D) e sono distribuiti sia nei pacchetti della variante Full di Montecristo, accanto al programma, sia separatamente dal Titolare come prodotto a sé. Questa licenza vale per i Moduli 3D in forma eseguibile, per i file che li accompagnano e per i loro aggiornamenti (il «Software 3D»). Non vale per il resto di Montecristo.

I Moduli 3D sono **processi separati**, avviati dal programma che li usa. Non sono collegati (linkati) a quel programma: comunicano con esso solo tramite byte in ingresso e una scena 3D serializzata in uscita.

## 2. Accettazione

Usi i Moduli 3D solo dopo aver accettato questa licenza. Se li ottieni con Montecristo, al primo PDF con contenuto 3D il programma mostra questa licenza e chiede di accettarla («Accetto»); finché non accetti, i Moduli 3D non vengono avviati e il contenuto 3D è mostrato come segnaposto, mentre il resto del programma funziona normalmente. Se li ottieni separatamente, l'accettazione avviene all'installazione o al primo uso. Puoi accettare anche in un secondo momento; non accettare non ha altre conseguenze.

## 3. Uso concesso

Il Titolare ti concede **gratuitamente** una licenza personale, non esclusiva, non trasferibile e non sublicenziabile, per usare il Software 3D **per qualunque scopo, anche commerciale**, come programma a sé stante o insieme ad altri programmi, compreso Montecristo.

Puoi installarlo ed eseguirlo su qualunque numero di dispositivi e senza limiti di durata, salvo quanto previsto al §11. Tutti i diritti non concessi espressamente restano al Titolare.

## 4. Divieti

Senza il permesso scritto del Titolare non puoi:

1. **ridistribuire** il Software 3D, né da solo né dentro Montecristo o dentro altri prodotti: copiarlo per darlo ad altri, pubblicarlo, noleggiarlo, prestarlo, venderlo. Lo distribuisce solo il Titolare, che può anche venderlo;
2. **modificare** il Software 3D, né crearne opere derivate;
3. fare **ingegneria inversa**: decompilarlo, disassemblarlo, analizzarlo per ricavarne il codice sorgente, gli algoritmi o la struttura interna, o tentare di farlo;
4. rimuovere o alterare gli avvisi di copyright e di licenza.

I divieti dei punti 2 e 3 non valgono **nei limiti in cui la legge li consente in modo inderogabile**, in particolare per gli artt. 64-ter e 64-quater della legge italiana 633/1941 e gli artt. 5 e 6 della Direttiva 2009/24/CE (copia di riserva, osservazione e prova del funzionamento, decompilazione necessaria all'interoperabilità alle condizioni previste). Le informazioni ottenute così non si possono usare per scopi diversi da quelli consentiti dalla legge.

**Chi ridistribuisce Montecristo.** L'AGPL consente di ridistribuire Montecristo, ma questa licenza non consente di ridistribuire i Moduli 3D: chi ridistribuisce Montecristo deve quindi **togliere i due eseguibili** dal pacchetto. Il resto del programma funziona senza, con il 3D mostrato come segnaposto.

## 5. Codice sorgente

Il codice sorgente del Software 3D **non è disponibile**, e i Moduli 3D non sono coperti dall'AGPL. Nel repository pubblico di Montecristo ci sono, al posto dei decoder, componenti sostitutivi che compilano ma non decodificano il 3D.

Il Titolare è autore di tutto il codice proprio dei Moduli 3D, compresi i file che i Moduli 3D condividono con il resto di Montecristo (per esempio `src/core/platform.cpp` e l'interfaccia comune `src/render3d/mc3d*`), i punti d'ingresso dei due eseguibili (`tools/prc_worker_helper.cpp`, `tools/u3d_worker_helper.cpp`) e le altre parti pubblicate (per esempio `src/render3d/*_mesh.cpp`). Il Titolare pubblica questi file nel repository pubblico sotto AGPL e li distribuisce, dentro i Moduli 3D, alle condizioni di questa licenza. Chi li riceve dal repository pubblico ha su quelle copie i diritti dell'AGPL; ciò non estende l'AGPL ai Moduli 3D né al loro codice non pubblicato.

## 6. Versioni future

Il Titolare può distribuire le versioni future del Software 3D a condizioni diverse, anche a pagamento. Le versioni che hai già ottenuto restano gratuite, alle condizioni con cui le hai ricevute.

## 7. Rapporto con l'AGPL

Questa licenza **non limita in alcun modo i diritti che l'AGPL ti dà sul resto di Montecristo** (AGPL §9 e §10): puoi usare, studiare, modificare e ridistribuire quel resto alle condizioni dell'AGPL, con o senza i Moduli 3D. Nessuna clausola di questa licenza impone ulteriori restrizioni sulla parte sotto AGPL, e la comunicazione fra il programma e i Moduli 3D avviene solo fra processi separati, come descritto al §1.

## 8. Nessuna garanzia

Il Software 3D è fornito **«così com'è»**, senza garanzia di alcun tipo, espressa o implicita, compresa la garanzia di commerciabilità, di idoneità a uno scopo particolare e di assenza di errori, nei limiti consentiti dalla legge. I file PDF con contenuto 3D possono essere malformati: apri solo documenti di cui ti fidi.

## 9. Componenti di terze parti

Dentro i Moduli 3D ci sono componenti di terzi: la libreria U3D di Intel (Apache-2.0), usata dal modulo U3D; zlib, usata dal modulo PRC; parti del decoder PRC scritte seguendo prc-rs (MIT). Elenco e testi: `THIRD_PARTY_NOTICES.md` e cartella `licenses/`. **Per le rispettive parti prevalgono le licenze di quei componenti** sulle condizioni di questa licenza.

## 10. Limitazione di responsabilità

Nei limiti consentiti dalla legge, il Titolare non risponde dei danni indiretti, della perdita di dati, di profitti o di opportunità derivanti dall'uso o dall'impossibilità di usare il Software 3D, anche se avvisato della possibilità. Questa limitazione non esclude né limita la responsabilità che non si può escludere per legge (per esempio per dolo o colpa grave, o per morte e lesioni personali). **I diritti inderogabili del consumatore restano salvi.**

## 11. Risoluzione

Se violi questa licenza (in particolare il §4), i diritti che ti concede **cessano automaticamente**, senza bisogno di avviso. Devi allora smettere di usare il Software 3D e cancellarne le copie. Il §7 e i tuoi diritti sul resto di Montecristo non ne sono toccati. Restano in vigore, anche dopo la risoluzione, i §§4, 5, 8, 10 e 12 e i diritti del Titolare per le violazioni già avvenute.

## 12. Legge applicabile e foro

Questa licenza è regolata dalla **legge italiana**. Per ogni controversia è competente il **Foro di Roma**, salvo il foro inderogabile del consumatore previsto dal Codice del consumo (D.Lgs. 206/2005), che resta il foro del luogo di residenza o di domicilio del consumatore.

## 13. Contatti

Per informazioni, permessi scritti e segnalazioni: ciao@montecristo-pdf.it. Questo documento può essere aggiornato con le versioni future del programma (§6).

---
---

# Montecristo — 3D Modules Licence (English version)

*In case of discrepancy, the Italian text above prevails.*

Version: 2026-12-28 — applies to Montecristo 0.6.3 and later.

Owner: Jacopo Federici (the "Owner").

This licence concerns **only the 3D Modules**, a separate product of the Owner. It does not concern the rest of Montecristo, which remains under the GNU Affero General Public License (AGPL, file [`LICENSE`](LICENSE) and [`EULA.md`](EULA.md)) and works even without the 3D Modules.

## 1. Subject matter

The **Montecristo 3D Modules** are the two executables `prc_worker_helper` and `u3d_worker_helper` (with the `.exe` extension on Windows), which decode the 3D content of PDFs (PRC and U3D formats) and are distributed both in the Montecristo Full variant packages, next to the program, and separately by the Owner as a standalone product. This licence applies to the 3D Modules in executable form, to the files that accompany them and to their updates (the "3D Software"). It does not apply to the rest of Montecristo.

The 3D Modules are **separate processes**, started by the program that uses them. They are not linked to that program: they communicate with it only through input bytes and a serialized 3D scene as output.

## 2. Acceptance

You use the 3D Modules only after accepting this licence. If you obtain them with Montecristo, at the first PDF with 3D content the program shows this licence and asks you to accept it ("Accept"); until you accept, the 3D Modules are not started and the 3D content is shown as a placeholder, while the rest of the program works normally. If you obtain them separately, acceptance takes place on installation or first use. You may also accept later; not accepting has no other consequence.

## 3. Permitted use

The Owner grants you, **free of charge**, a personal, non-exclusive, non-transferable, non-sublicensable licence to use the 3D Software **for any purpose, including commercial**, as a stand-alone program or together with other programs, including Montecristo.

You may install and run it on any number of devices and without any time limit, except as provided in §11. All rights not expressly granted remain with the Owner.

## 4. Prohibitions

Without the Owner's written permission you may not:

1. **redistribute** the 3D Software, whether on its own or inside Montecristo or inside other products: copy it to give to others, publish, rent, lend or sell it. Only the Owner distributes it, and the Owner may also sell it;
2. **modify** the 3D Software, or create derivative works of it;
3. **reverse engineer** it: decompile it, disassemble it, analyse it to derive its source code, algorithms or internal structure, or attempt to do so;
4. remove or alter copyright and licence notices.

The prohibitions in points 2 and 3 do not apply **to the extent that the law permits those acts on a mandatory basis**, in particular under Articles 64-ter and 64-quater of Italian Law 633/1941 and Articles 5 and 6 of Directive 2009/24/EC (back-up copy, observation and testing of functioning, decompilation needed for interoperability under the conditions provided). Information obtained this way may not be used for purposes other than those the law allows.

**Anyone redistributing Montecristo.** The AGPL allows Montecristo to be redistributed, but this licence does not allow the 3D Modules to be redistributed: whoever redistributes Montecristo must therefore **remove the two executables** from the package. The rest of the program works without them, with 3D content shown as a placeholder.

## 5. Source code

The source code of the 3D Software is **not available**, and the 3D Modules are not covered by the AGPL. The public Montecristo repository contains, in place of the decoders, replacement components which build but do not decode 3D content.

The Owner is the author of all of the 3D Modules' own code, including the files the 3D Modules share with the rest of Montecristo (for example `src/core/platform.cpp` and the common interface `src/render3d/mc3d*`), the entry points of the two executables (`tools/prc_worker_helper.cpp`, `tools/u3d_worker_helper.cpp`) and the other published parts (for example `src/render3d/*_mesh.cpp`). The Owner publishes these files in the public repository under the AGPL and distributes them, inside the 3D Modules, under the terms of this licence. Whoever receives them from the public repository has the AGPL rights over those copies; this does not extend the AGPL to the 3D Modules or to their unpublished code.

## 6. Future versions

The Owner may distribute future versions of the 3D Software under different terms, including for a fee. Versions you have already obtained remain free of charge, under the terms on which you received them.

## 7. Relationship with the AGPL

This licence **does not limit in any way the rights the AGPL gives you over the rest of Montecristo** (AGPL §9 and §10): you may use, study, modify and redistribute that rest under the AGPL, with or without the 3D Modules. Nothing in this licence imposes further restrictions on the AGPL part, and communication between the program and the 3D Modules takes place only between separate processes, as described in §1.

## 8. No warranty

The 3D Software is provided **"as is"**, without warranty of any kind, express or implied, including the warranties of merchantability, fitness for a particular purpose and absence of errors, to the extent permitted by law. PDF files with 3D content may be malformed: open only documents you trust.

## 9. Third-party components

The 3D Modules contain third-party components: Intel's U3D library (Apache-2.0), used by the U3D module; zlib, used by the PRC module; parts of the PRC decoder written following prc-rs (MIT). List and texts: `THIRD_PARTY_NOTICES.md` and the `licenses/` folder. **For their respective parts the licences of those components prevail** over the terms of this licence.

## 10. Limitation of liability

To the extent permitted by law, the Owner is not liable for indirect damages, loss of data, profits or opportunities arising from the use of, or the inability to use, the 3D Software, even if advised of the possibility. This limitation does not exclude or limit liability that cannot be excluded by law (for example for wilful misconduct or gross negligence, or for death and personal injury). **Consumers' mandatory rights remain unaffected.**

## 11. Termination

If you breach this licence (in particular §4), the rights it grants you **end automatically**, without notice. You must then stop using the 3D Software and delete its copies. §7 and your rights over the rest of Montecristo are not affected. Sections 4, 5, 8, 10 and 12 and the Owner's rights for breaches already committed survive termination.

## 12. Governing law and jurisdiction

This licence is governed by **Italian law**. The courts of **Rome** have jurisdiction over any dispute, except for the mandatory forum of the consumer under the Italian Consumer Code (Legislative Decree 206/2005), which remains the forum of the consumer's place of residence or domicile.

## 13. Contacts

For information, written permissions and reports: ciao@montecristo-pdf.it. This document may be updated with future versions of the program (§6).

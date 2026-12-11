# Analisi: euro digitale, GNU Taler e un wallet per Haiku/RenkuOS

*Dicembre 2026. Copyright 2026, Andrea Bernardi; SkeiWallet contributors.*

## 1. Le due fonti di partenza

### 1.1 GNU Taler: «Digital Euro Regulation: Four Proposals for the Trilogue»

Fonte: <https://www.taler.net/en/news/2026-16.html> (statement completo in
PDF: <https://www.taler.net/pdf/digital-euro-statement.pdf>).

Non è un annuncio software. È una **dichiarazione pubblica** rivolta a
Parlamento europeo, Consiglio e Commissione in vista del trilogo sul
regolamento dell'euro digitale. La promuove la comunità di GNU Taler. La
firmano Taler Systems SA, 23 organizzazioni (tra cui EDRi, epicenter.works,
KDE e.V., F-Droid) e 13 persone.

Contesto citato: il mandato del Consiglio è del 19/12/2025. Il mandato del
Parlamento si basa sulla relazione ECON del 26/06/2026.

Le quattro proposte:

| # | Proposta | Rilevanza per noi |
|---|----------|-------------------|
| 1 | **Pagamenti online privati per chi paga, trasparenti per chi incassa.** Il pagatore si identifica quando ricarica il wallet, il beneficiario quando incassa, e i dati delle transazioni non vengono conservati. Si richiama l'«advanced cryptography such as zero-knowledge proof» (art. 23a PE). | È esattamente il modello di GNU Taler (firme cieche). |
| 2 | **Tetti alle commissioni basati sul costo dei fornitori, non della tecnologia.** I tetti andrebbero confrontati con il costo per transazione di architetture alternative. | Marginale per il client. |
| 3 | **Interfacce aperte per i wallet.** Le interfacce tra UI dell'euro digitale, PSP e infrastruttura di regolamento devono essere *standard aperti*, così che qualunque UI conforme funzioni con qualunque PSP. | **Fondamentale.** Senza questo punto un wallet di terze parti per Haiku non potrà mai parlare con l'euro digitale. |
| 4 | **Open source e sovranità tecnologica.** Il software dell'Eurosistema (UI, SDK) va rilasciato con licenza libera e deve funzionare su sistemi operativi liberi. Il pilota deve includere dispositivi con OS liberi. Lo statement nota che l'**SDK del pilota BCE esiste solo per Android e iOS**. Nota anche che la modalità offline dipende dai *secure element* controllati dai produttori. | **Fondamentale.** Oggi Haiku/RenkuOS è escluso di fatto. |

### 1.2 BCE: Piero Cipollone, «La digitalizzazione della moneta, dei pagamenti e della finanza»

Fonte: slide dell'intervento alla Fondazione ResPublica, 23/09/2026
(<https://www.ecb.europa.eu/press/key/date/2026/html/ecb.sp260923~87850778f5.it.pdf>).

Punti rilevanti:

- L'euro digitale è presentato come «forma digitale del contante»,
  disponibile in tutta l'area euro, **online e offline**.
- La distribuzione passa dai **PSP autorizzati** (banche). Le salvaguardie
  previste sono limiti di detenzione, nessuna remunerazione, funzioni di
  (de)finanziamento e nessun saldo per le imprese. È previsto il co-badging.
- È descritto come «infrastruttura pubblica» con **standard aperti a
  soluzioni private** e come piattaforma su cui innestare servizi a valore
  aggiunto.
- **Calendario:**
  - istruttoria ott. 2021–ott. 2023;
  - preparazione nov. 2023–ott. 2025;
  - fase attuale da nov. 2025;
  - **pilota di 12 mesi dalla seconda metà del 2027**;
  - obiettivo di essere pronti a una **possibile prima emissione nel 2029**,
    solo dopo l'adozione del regolamento.
- All'ingrosso: Pontes (avviato il 21/09/2026) e Appia (piano completo
  nel 2028). Non riguardano un wallet al dettaglio.

## 2. Conclusione tecnica

**Oggi non esiste un'interfaccia pubblica dell'euro digitale verso cui
programmare.** Non ci sono specifiche API pubbliche per wallet di terze
parti. L'SDK del pilota è solo per Android/iOS e il pilota stesso parte nel
2027. Un client «euro digitale» per Haiku oggi sarebbe solo una finzione.

Quello che **si può** costruire oggi, ed è coerente con le proposte 1, 3 e 4,
è un **wallet GNU Taler nativo per Haiku e RenkuOS**:

- Taler non è legato a una valuta: un exchange può emettere euro. Per lo
  sviluppo ci sono i servizi demo con la valuta di test KUDOS
  (<https://demo.taler.net/>). Non ho verificato quali exchange in euro
  siano oggi in produzione.
- È software libero, finanziato dall'UE (NGI TALER, Horizon Europe
  101135475), e i suoi protocolli sono pubblici.
- Ha già la privacy per il pagatore e la trasparenza per il beneficiario
  che lo statement chiede per l'euro digitale.
- Se il regolamento adotterà interfacce aperte (proposta 3), il nostro
  livello di trasporto potrà ospitare un backend «euro digitale» accanto a
  quello Taler, senza riscrivere l'interfaccia.

## 3. Architettura scelta

```
+--------------------------------------------------------------+
|  SkeiWallet (Be API, C++)          src/haiku/                |
|  App · MainWindow · TosWindow · OpenUriWindow · BAlert        |
+-----------------------------+--------------------------------+
                              | BMessage (ResultForwarder)
+-----------------------------v--------------------------------+
|  Core portabile (C++11, senza Be API)  src/core/             |
|  WalletClient · WalletModels · Amount · TalerUri · JsonValue |
|  WalletTransport  <-- SocketTransport   (oggi)               |
|                   <-- EmbeddedTransport (libtalerwalletcore) |
|                   <-- [futuro: backend euro digitale]        |
+-----------------------------+--------------------------------+
                              | JSON {id, operation, args}
+-----------------------------v--------------------------------+
|  GNU Taler wallet-core (TypeScript)                          |
|  - taler-wallet-cli advanced serve  (Node.js, socket Unix)   |
|  - oppure quickjs-tart / libtalerwalletcore in-process       |
+--------------------------------------------------------------+
```

Perché non reimplementare il protocollo Taler in C++? Il wallet-core
contiene tutta la crittografia (firme cieche RSA e Clause-Schnorr, EdDSA,
refresh delle monete, età), la gestione del database delle monete, KYC,
P2P e altro. Riscriverlo sarebbe un progetto enorme e rischioso. Anche le
app ufficiali Android e iOS **non** lo riscrivono: incorporano lo stesso
wallet-core tramite quickjs-tart. Facciamo lo stesso.

### Due trasporti

1. **SocketTransport** (implementato): si collega a
   `taler-wallet-cli advanced serve --no-init` sul socket
   `~/.wallet-core.sock`, con il framing `%hello-from-server` /
   `%request … %end` / `%message … %end`. Il framing è stato verificato sul
   sorgente reale (`taler-util/src/twrpc-impl.node.ts`). I test però girano
   solo contro un server finto.
   **Rischio principale, non verificato:** far girare la CLI su Haiku.
   Servono:
   - Node.js: in HaikuDepot c'è il pacchetto `nodejs20` 20.15.1, con
     problemi segnalati sul forum;
   - `taler-wallet-cli`, che si compila e installa da taler-typescript-core
     (`./configure && make install`) e non è pubblicato su npm;
   - il programma `taler-helper-sqlite3`, uno script Python 3 che la CLI
     avvia per accedere al database SQLite.
2. **EmbeddedTransport** (bozza non verificata, non compilata): collega
   `libtalerwalletcore` di quickjs-tart. Le dipendenze (QuickJS, curl,
   mbedTLS, libsodium, SQLite) sono incluse come subproject meson e
   compilate dai sorgenti. Il port su Haiku va ancora fatto e provato.
   Risultato: un'unica app senza Node.js.
   Nota verificata sul sorgente (`taler-wallet-embedded/src/wallet-qjs.ts`):
   la prima richiesta deve essere `init` con `persistentStoragePath`
   (`WalletClient::InitEmbeddedWallet`). Senza percorso il database resta
   solo in memoria e le monete si perdono alla chiusura.
   Il bundle `taler-wallet-core-qjs.mjs` scaricabile da taler.net è la
   versione 0.14.11, vecchia rispetto alla documentazione: va ricompilato
   da taler-typescript-core (`make embedded`).

### Operazioni wallet-core usate

Prima `initWallet`, poi:

- `getBalances` e `getTransactionsV2`;
- pagamento: `preparePayForUriV2` → `getTransactionById` (finché
  l'ordine non è in `dialog`) → `getChoicesForPayment` (stato e totale
  con commissioni: da wallet-core 1.6 la transazione riporta 0 come
  importo effettivo) → `confirmPay`. Con più scelte (contratti v1) il
  dialogo le elenca con descrizione, totale e ciò che si riceve
  (`contractTerms.choices`, `token_families`); quelle non pagabili si
  vedono ma non si scelgono; `confirmPay` riceve `choiceIndex` ed
  `expectedAmountEffective`;
- pagamento da template (`taler://pay-template`): `checkPayForTemplate`
  (cosa resta da scegliere: importo, descrizione) →
  `preparePayForTemplateV2`, che fa creare l'ordine all'esercente (non va
  ripetuto: ogni chiamata crea un ordine nuovo) → come sopra; carrelli,
  paywall e template con scelte sono rifiutati prima;
- `taler://withdraw-exchange`: `prepareWithdrawExchange` → prelievo per
  bonifico (`getWithdrawalDetailsForAmount` → `acceptManualWithdrawal`)
  dall'exchange e con l'importo del link;
- prelievo: `prepareBankIntegratedWithdrawal` → (se la banca lascia
  l'exchange al wallet, `editableExchange` con più `possibleExchanges`
  della stessa valuta: si sceglie prima di tutto il resto) → (se la banca
  lascia l'importo al wallet, `editableAmount`: lo chiede
  `WithdrawAmountWindow`,
  entro `minAmount`/`maxAmount`) → `getExchangeTos` /
  `setExchangeTosAccepted` → `confirmWithdrawal` con l'importo scelto;
- P2P: `preparePeerPushCredit` → `confirmPeerPushCredit`;
- trasferimento al conto: `getDepositWireTypes` → `listBankAccounts`
  (senza valuta: con la valuta wallet-core scarta i conti di valuta
  ignota; filtro e doppioni in `DepositAccounts`) → `checkDeposit` →
  `createDepositGroup` → `addBankAccount` se l'utente lo chiede.
  Wallet-core ricorda da solo i conti da cui si è prelevato (senza
  etichetta), non quelli di destinazione. "Tutto": `getMaxDepositAmount`
  (1.6: `material.instructedAmount`; 1.2: `rawAmount`, letto dai
  sorgenti) e `getMaxPeerPushDebitAmount` (`rawAmount`);
- statistiche: `getTransactionsV2` con `includeRefreshes` (senza, le
  commissioni dei refresh autonomi mancano). Le somme stanno in
  `Spending.cpp` e seguono il saldo: le entrate contano quando sono
  `done`, le uscite da quando lasciano il wallet (un trasferimento al
  conto ancora `pending` è già uscito). Wallet-core dà importo effettivo
  0 alle transazioni fallite, annullate o scadute (verificato nei
  sorgenti 1.2.1 e 1.6), non a quelle in `dialog`: una richiesta di
  pagamento ricevuta e non pagata riporta già il suo importo, quindi le
  uscite in `dialog` sono escluse. Senza `limit` wallet-core restituisce
  tutta la storia. I rimborsi sono
  entrate, non sottratti al negozio. `make demotest` verifica che entrate
  meno uscite diano il saldo;
- backup: `exportDbToFile` (anche i backup automatici,
  `SkeiWallet-auto-<data>-<ora>.sqlite3`, potati solo dopo che il nuovo
  è un file SQLite). Ripristino: con il wallet-core integrato SkeiWallet
  lo ferma, sposta il database e i suoi journal (`.before-restore-…`),
  copia il backup al suo posto e lo riavvia; se `initWallet` fallisce
  rimette i file com'erano (`WalletFiles.cpp`, provato nei test). Il
  file di `exportDbToFile` si apre direttamente come database (provato
  con `make demotest`). Con il servizio separato resta
  `importDbFromFile`: il servizio vive più a lungo dell'app e il suo
  database non si può sostituire con sicurezza;
- cronologia completa (`getTransactionsV2` senza limite) quando la
  finestra principale cerca o filtra, e per l'esportazione CSV
  (`HistoryCsv.cpp`: testo che sembra una formula preceduto da un
  apostrofo);
- `startRefundQueryForUri`, `addExchange`.

Le varianti deprecate (`preparePayForUri`, `acceptBankIntegratedWithdrawal`,
`checkPeerPushDebit`) sono evitate di proposito. Nomi delle operazioni e
campi letti dall'interfaccia sono stati confrontati con i tipi di
taler-typescript-core (`wallet-api-types.ts`, `types-taler-wallet*.ts`,
commit a821326 del 03/12/2026).

## 4. Licenze (deciso: il codice di SkeiWallet resta MIT)

- **Tutti i sorgenti di SkeiWallet** sono e restano **MIT**, come Haiku.
  Questo vale per `src/core`, `src/haiku` e `tests`, compreso
  `EmbeddedTransport.cpp`.
- `quickjs-tart` / `libtalerwalletcore` è **AGPL-3.0-or-later**.
  Wallet-core (taler-typescript-core) è GPL/AGPL. Non sono inclusi in
  questo repository.
- **Build socket (predefinita):** wallet-core gira come processo separato
  (`taler-wallet-cli`). Il binario di SkeiWallet contiene solo codice MIT.
- **Build embedded (`EW_WITH_EMBEDDED`):** il binario che collega
  `libtalerwalletcore` è un'opera combinata e va distribuito come
  AGPL-3.0-or-later, sorgenti completi inclusi. I sorgenti di SkeiWallet
  restano comunque MIT: l'MIT è compatibile con l'AGPL e chiunque può
  riusarli sotto MIT.
- Regola pratica: tenere sempre fuori da questo repository il codice
  AGPL (quickjs-tart, wallet-core). Andrà scaricato o compilato a parte,
  ad esempio nella recipe HaikuPorts della build embedded.

## 5. Prossimi passi

1. Su Haiku/RenkuOS: installare `nodejs20`, compilare taler-wallet-cli
   e verificare che `taler-helper-sqlite3` funzioni. Poi compilare
   SkeiWallet e provarlo con i servizi demo (<https://demo.taler.net/>,
   valuta KUDOS). Lanciare anche `tests/SocketTest` contro il wallet-core
   reale.
2. ~~Leggere la pagina delle notifiche di wallet-core.~~ Fatto: ogni
   tipo di notifica aggiorna solo ciò che può cambiare (saldo e
   cronologia, exchange, conti); quelle di avanzamento e di log non
   aggiornano nulla, un tipo sconosciuto aggiorna tutto. Le transazioni
   concluse (`transaction-state-transition` verso done, failed, expired,
   aborted) danno le notifiche sul desktop e il backup automatico.
   Misurato su un prelievo e un pagamento veri: circa metà delle 53
   notifiche non cambia nulla.
3. ~~Prelievo con importo modificabile~~ Fatto (provato con `make
   demotest`). ~~Scelta dell'exchange quando la banca la lascia aperta
   (`editableExchange`).~~ Fatta, provata solo con i test di unità: la
   banca della demo propone un solo exchange.
4. ~~Pagamento con `getChoicesForPayment` per mostrare in anticipo un
   saldo insufficiente.~~ Fatto. ~~Ordini con più scelte (contratti
   v1).~~ Fatto: `confirmPay` con `choiceIndex` e
   `expectedAmountEffective`, così wallet-core rifiuta un totale diverso
   da quello mostrato (provato con `make demotest`). Restano i template
   con scelte, che il merchant della demo rifiuta senza importo, e i
   carrelli e paywall (`inventory-cart`, `paivana`).
5. Invio P2P (`checkPeerPushDebitV2`/`initiatePeerPushDebit`) con
   visualizzazione del QR code.
6. Port di quickjs-tart su Haiku (recipe HaikuPorts) ed EmbeddedTransport.
7. Catalogo italiano (`make catkeys` su Haiku, poi traduzione).
8. Icona HVIF e pacchetto `.hpkg`.
9. Seguire il regolamento sull'euro digitale e le specifiche del pilota
   BCE (FAQ: <https://www.ecb.europa.eu/euro/digital_euro/pilot/html/ecb.faq-digital-euro-pilot.en.html>).
   Se compariranno interfacce aperte, aggiungere un nuovo `WalletTransport`.

## Fonti

- GNU Taler, *Digital Euro Regulation: Four Proposals for the Trilogue*:
  <https://www.taler.net/en/news/2026-16.html>
- P. Cipollone (BCE), slide del 23/09/2026:
  <https://www.ecb.europa.eu/press/key/date/2026/html/ecb.sp260923~87850778f5.it.pdf>
- Wallet-core API: <https://docs.taler.net/wallet/wallet-core.html>,
  <https://docs.taler.net/core/api-wallet-core.html>
- taler-wallet-cli: <https://docs.taler.net/manpages/taler-wallet-cli.1.html>
- quickjs-tart: <https://git.taler.net/quickjs-tart.git>
- RenkuOS (fork MIT di Haiku): <https://phoronix.com/news/RenkuOS-AI-Haiku-Vulkan>,
  <https://alternativeto.net/software/renkuos/about/>
- Node.js su Haiku: <https://depot.haiku-os.org/__multipage/pkg/nodejs20>
- Haiku coding guidelines: <https://www.haiku-os.org/development/coding-guidelines>

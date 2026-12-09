# SkeiWallet

Wallet nativo **GNU Taler** per **Haiku** e **RenkuOS**, scritto con la Be API.

> SkeiWallet **non** è un wallet dell'euro digitale della BCE. Oggi non
> esistono interfacce pubbliche dell'euro digitale per wallet di terze parti:
> il pilota parte nella seconda metà del 2027 e l'SDK è solo per Android/iOS.
> I dettagli sono in [docs/ANALISI.md](docs/ANALISI.md).

## Stato (versione 0.1, sviluppo)

| Parte | Stato |
|-------|-------|
| Core portabile (`src/core`) | Compila senza warning con `-Wall -Wextra -Werror` su **Haiku R1/beta6** (gcc 15.3) e su Linux. 176 controlli unitari superati. Su Linux è pulito anche con ASan/UBSan e TSan. |
| Trasporto socket verso `taler-wallet-cli advanced serve` | Provato su Haiku contro wallet-core **1.2.1** e contro i sorgenti recenti (**1.6.52-187**, commit `a821326`). Con le versioni 1.2.x si usa `preparePayForUri` al posto di `preparePayForUriV2`; con le recenti, che caricano l'ordine in background, SkeiWallet attende che l'ordine sia arrivato prima di chiedere la conferma. |
| Interfaccia Haiku (`src/haiku`) | Avvia da sé il servizio wallet se non è attivo. Compila e si avvia su Haiku R1/beta6 x86_64 (in QEMU). **Prelievo reale riuscito**: 25 KUDOS dalla banca demo, con condizioni dell'exchange e conferma fatte nelle finestre di SkeiWallet. **Invio reale riuscito**: 5 KUDOS inviati con un link `taler://pay-push`, accettato da un secondo wallet. **Bonifico reale riuscito**: 10 KUDOS arrivati sul conto della banca demo. **Richiesta di denaro reale riuscita** nei due sensi: 3 KUDOS chiesti da SkeiWallet e pagati da un secondo wallet, poi 2 KUDOS chiesti dal secondo wallet e pagati da SkeiWallet. **Gestione degli exchange provata con un wallet reale**: aggiunta di `exchange.test.taler.net`, lettura e accettazione delle sue condizioni, rimozione; per l'exchange che ha ancora monete, SkeiWallet avvisa che il denaro andrebbe perso. Pagamento, denaro ricevuto e annullamento sono stati provati solo con il server finto. |
| wallet-core integrato (`libtalerwalletcore`, senza Node.js) | Facoltativo (`make QTART=…`). Provato su Haiku R1/beta6 x86_64 con quickjs-tart e wallet-core **1.6.52-187**: apre lo stesso database della CLI e ha fatto un **prelievo reale con bonifico** (1 KUDOS) dalle finestre di SkeiWallet, senza servizio Node. Richiede quattro piccole modifiche a quickjs-tart per Haiku (vedi sotto). |

![SkeiWallet su Haiku R1/beta6](docs/screenshots/skeiwallet-0.1-haiku-r1beta6.png)

![Conferma di pagamento](docs/screenshots/skeiwallet-0.1-payment.png)

![Prelievo reale dalla banca demo](docs/screenshots/skeiwallet-0.1-real-withdrawal.png)

![Invio reale di denaro: il link da mandare al destinatario](docs/screenshots/skeiwallet-0.1-send-money.png)

I primi due screenshot usano i dati del server finto, gli altri un wallet
reale collegato ai servizi demo; la valuta è sempre KUDOS, quella di
prova di GNU Taler, e il sistema è impostato in italiano.

Lingue: inglese e italiano (`src/haiku/locales`). La lingua segue le
impostazioni di sistema (Preferenze ▸ Lingua). Dopo aver cambiato il codice,
`make catkeys` rigenera `en.catkeys` e `make bindcatalogs` incorpora i
cataloghi nell'eseguibile.

Funzioni dell'interfaccia:

- saldo e storico delle transazioni;
- apertura di link `taler://` dal menu o dagli appunti (l'apertura
  dal sistema tramite `application/x-vnd.Be.URL.taler` non è ancora provata);
- pagamento, prelievo dalla banca con accettazione dei termini
  dell'exchange, ricezione di denaro P2P, aggiunta di exchange;
- rimborsi: dai link `taler://refund` oppure, nei dettagli di un pagamento
  completato, con «Verifica rimborso», che chiede all'esercente se ha
  concesso un rimborso (provato solo con il server finto: il wallet reale
  non ha ancora pagamenti);
- **invio di denaro** a una persona: SkeiWallet prepara un link
  `taler://pay-push/…` da mandarle (per esempio via e-mail o in chat); se
  nessuno lo accetta entro la scadenza scelta, il denaro torna indietro.
  Il link resta disponibile nei dettagli della transazione;
- **richiesta di denaro**: SkeiWallet prepara un link `taler://pay-pull/…`
  da mandare a chi deve pagare; i link di richiesta ricevuti si aprono
  come gli altri e, dopo la conferma, vengono pagati da questo portafoglio;
- **exchange** (Portafoglio ▸ Exchange…): elenco degli exchange
  conosciuti con valuta, condizioni di servizio e stato; aggiunta per
  indirizzo, lettura e accettazione delle condizioni, rimozione. Se un
  exchange ha ancora monete in questo portafoglio, SkeiWallet mostra
  l'importo che andrebbe perso e chiede una seconda conferma;
- **backup** (Portafoglio ▸ Backup del portafoglio…): il servizio wallet
  salva una copia del suo database (`.sqlite3`) dove si sceglie. Il file
  contiene le monete, quindi va custodito come il denaro;
  **ripristino** da un backup, dopo un avviso. Con wallet-core 1.6.52-187
  il backup è valido (aperto come database del wallet mostra saldo e
  storico al momento del backup), ma l'importazione fallisce dentro
  wallet-core (`FOREIGN KEY constraint failed`), anche da riga di comando,
  anche in un wallet vuoto e anche con un backup JSON: wallet-core lascia
  il portafoglio com'era e SkeiWallet lo dice. Finché non è corretto, per
  ripristinare si avvia il servizio wallet su una copia del file di backup
  (`taler-wallet-cli --wallet-db=<copia> advanced serve …`);
- **codice QR** per i link di invio e di richiesta, da inquadrare con un
  wallet GNU Taler sul telefono;
- **bonifico sul conto**: l'exchange riconverte le monete e le trasferisce
  su un conto bancario. Per gli euro si inserisce l'IBAN (controllato con le
  cifre di verifica prima dell'invio); la banca demo di GNU Taler usa
  invece conti con un nome (`x-taler-bank`), e SkeiWallet chiede quel tipo
  di conto quando l'exchange accetta solo quello.
- **prelievo con un bonifico** (Portafoglio ▸ Preleva con un bonifico…),
  per le banche che non offrono GNU Taler: si sceglie l'exchange e
  l'importo, SkeiWallet mostra le commissioni e poi i dati del bonifico
  (beneficiario, conto, importo, causale), ognuno con un pulsante per
  copiarlo. Le monete arrivano quando l'exchange riceve il denaro; fino ad
  allora i dati restano nei dettagli della transazione. Provato con
  wallet-core 1.6.52-187 e la banca demo: bonifico di 5 KUDOS, monete
  arrivate in un paio di minuti.

## Compilare ed eseguire su Haiku / RenkuOS

Requisiti di wallet-core, verificati su Haiku R1/beta6:

- `nodejs20` (`pkgman install nodejs20`);
- `taler-wallet-cli`, che non è su npm: va compilato dal rilascio GNU
  `taler-wallet-v*.tar.gz` (<https://ftp.gnu.org/gnu/taler/>) con
  `pnpm install --filter @gnu-taler/taler-wallet-cli...` e
  `pnpm run compile`, anche su un'altra macchina; su Haiku servono solo il
  bundle JavaScript e il launcher (la firma `.sig` del rilascio non è
  stata ancora controllata);
- `python3` con il modulo `sqlite3`, per lo script `taler-helper-sqlite3`
  che la CLI usa per il database.

wallet-core **1.2.1** (l'ultimo rilascio) è troppo vecchio per l'exchange
demo attuale (`WALLET_EXCHANGE_PROTOCOL_VERSION_INCOMPATIBLE`): per usare
<https://demo.taler.net/> serve wallet-core compilato dai sorgenti recenti
di taler-typescript-core (`pnpm install --filter
@gnu-taler/taler-wallet-cli...`, poi `pnpm run --filter
@gnu-taler/taler-wallet-cli... build`), da una copia git con la storia e
i tag (`git fetch --unshallow --tags`), da cui la build ricava la versione.

Il servizio wallet non va avviato a mano: se sul socket non risponde
nessuno, SkeiWallet cerca `taler-wallet-cli` nel `PATH` e nelle cartelle
`non-packaged/bin` e lo avvia da solo (con `nohup`, così resta attivo anche
dopo la chiusura dell'interfaccia), con il database predefinito della CLI.
L'output finisce in `~/config/settings/SkeiWallet/wallet-service.log`. Se
il servizio cade, SkeiWallet si ricollega e, se serve, lo riavvia; il
pulsante Riconnetti ricomincia da capo.

```sh
cd src/haiku
make            # requisiti: pkgman install gcc binutils make haiku_devel makefile_engine
./objects.*/SkeiWallet          # il percorso esatto dipende dall'architettura
```

Socket diverso da `~/.wallet-core.sock`: impostare `TALER_WALLET_CONNECTION`,
la stessa variabile usata da `taler-wallet-cli`. Un servizio avviato a mano
su quel socket (per esempio con `--wallet-db` per un altro database) viene
usato così com'è:

```sh
nohup taler-wallet-cli --wallet-db=$HOME/altro.sqlite3 advanced serve --no-init &
```

### wallet-core integrato, senza Node.js (facoltativo)

SkeiWallet può eseguire wallet-core al proprio interno con
`libtalerwalletcore` di [quickjs-tart](https://git.taler.net/quickjs-tart.git),
il motore delle app GNU Taler per Android e iOS: niente Node.js, niente
CLI, niente Python. Su Haiku quickjs-tart va compilato (meson, ninja,
cmake) con quattro modifiche:

- in `meson.build` la libreria `dl` deve essere facoltativa;
- in `quickjs/quickjs-libc.c`, `#include <sys/fcntl.h>` va escluso con
  `#if !defined(__HAIKU__)`;
- in `quickjs/quickjs.c` e `qtart.c` Haiku va aggiunto ai sistemi che usano
  `<malloc.h>` e `malloc_usable_size`;
- in `quickjs/quickjs-http.c` va aggiunto
  `/boot/system/data/ssl/CARootCertificates.pem` ai certificati cercati,
  altrimenti tutte le connessioni HTTPS falliscono.

Il bundle JavaScript incluso in quickjs-tart può essere vecchio: va
ricompilato dagli stessi sorgenti di taler-typescript-core usati per la
CLI (`pnpm --filter "@gnu-taler/taler-wallet-embedded..." run build`) e
copiato al suo posto prima di compilare la libreria.

```sh
cd src/haiku
make QTART=/percorso/di/quickjs-tart    # con build/libtalerwalletcore.so
mkdir -p objects.*/lib
cp /percorso/di/quickjs-tart/build/libtalerwalletcore.so \
   /percorso/di/quickjs-tart/build/subprojects/c-ares/libc_ares.so* objects.*/lib/
```

Con questa build SkeiWallet usa ancora un servizio che risponde sul
socket; se non ce n'è nessuno, avvia wallet-core al proprio interno sul
database predefinito della CLI (`~/.talerwalletdb.sqlite3`, oppure quello
indicato da `TALER_WALLET_DB`), così le monete sono le stesse. In questo
modo wallet-core lavora solo mentre SkeiWallet è aperto: un prelievo in
attesa del bonifico si completa alla riapertura. Un servizio avviato a
mano non deve usare lo stesso database insieme a SkeiWallet.

Il binario così ottenuto contiene codice AGPL e va distribuito come AGPL
(vedi Licenza).

Per le prove si usano i servizi demo <https://demo.taler.net/> con la valuta
di test KUDOS: prelevare dalla banca demo, poi pagare nel negozio demo.

L'interfaccia usa header privati di Haiku (`ColumnListView.h`,
`AboutWindow.h`, `AutoLocker.h`): su RenkuOS vanno verificati a ogni
aggiornamento del sistema.

## Test del core (Haiku, RenkuOS o Linux)

```sh
cd tests
make test          # unit test
make sockettest    # client + trasporto socket contro il server finto
```

`SocketTest` funziona anche contro un wallet-core reale:
`./objects/SocketTest ~/.wallet-core.sock`.

## Struttura

```
src/core/    core portabile in C++11 (nessuna dipendenza dalla Be API)
src/haiku/   applicazione Haiku: App, finestre, risorse, Makefile
src/thirdparty/qrcodegen/  generatore di codici QR di Project Nayuki (MIT)
tests/       unit test, test di integrazione socket, server finto
docs/        analisi e decisioni
```

Il codice segue le
[Haiku coding guidelines](https://www.haiku-os.org/development/coding-guidelines).

## Licenza

Tutto il codice di SkeiWallet è **MIT** (come Haiku): vedi [LICENSE](LICENSE).
Copyright 2026, Andrea Bernardi; SkeiWallet contributors.

Unico codice di terzi incluso: il generatore di codici QR di Project
Nayuki (`src/thirdparty/qrcodegen`, licenza MIT, avviso di copyright nei
file stessi).

GNU Taler wallet-core e `libtalerwalletcore` (AGPL-3.0-or-later) **non**
fanno parte di questo repository:

- la build predefinita (socket) li usa come processo separato;
- solo un binario compilato con `QTART` (`EW_WITH_EMBEDDED`), che collega
  `libtalerwalletcore`, va distribuito come AGPL.

I dettagli sono in docs/ANALISI.md §4.

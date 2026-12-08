# EuroWallet

Wallet nativo **GNU Taler** per **Haiku** e **RenkuOS**, scritto con la Be API.

> EuroWallet **non** è un wallet dell'euro digitale della BCE. Oggi non
> esistono interfacce pubbliche dell'euro digitale per wallet di terze parti:
> il pilota parte nella seconda metà del 2027 e l'SDK è solo per Android/iOS.
> I dettagli sono in [docs/ANALISI.md](docs/ANALISI.md).

## Stato (versione 0.1, sviluppo)

| Parte | Stato |
|-------|-------|
| Core portabile (`src/core`) | Compila senza warning con `-Wall -Wextra -Werror` su **Haiku R1/beta6** (gcc 15.3) e su Linux. 116 controlli unitari superati. Su Linux è pulito anche con ASan/UBSan e TSan. |
| Trasporto socket verso `taler-wallet-cli advanced serve` | Provato su Haiku contro **wallet-core 1.2.1 reale**: `initWallet`, `getBalances`, `getTransactionsV2` e `preparePayForUri` funzionano. Con le versioni 1.2.x si usa automaticamente `preparePayForUri` al posto di `preparePayForUriV2`. |
| Interfaccia Haiku (`src/haiku`) | Compila e si avvia su Haiku R1/beta6 x86_64 (in QEMU). Le schermate di storico, conferma di pagamento, termini di servizio e prelievo sono state provate con il server finto `tests/fake_wallet_server.py`. Un pagamento o prelievo reale non è ancora stato fatto (vedi sotto). |
| Trasporto embedded (`libtalerwalletcore`) | Bozza non verificata e non compilata: serve il port di quickjs-tart. |

![EuroWallet su Haiku R1/beta6](docs/screenshots/eurowallet-0.1-haiku-r1beta6.png)

![Conferma di pagamento](docs/screenshots/eurowallet-0.1-payment.png)

Gli screenshot usano i dati del server finto (valuta di test KUDOS), con il
sistema impostato in italiano.

Lingue: inglese e italiano (`src/haiku/locales`). La lingua segue le
impostazioni di sistema (Preferenze ▸ Lingua). Dopo aver cambiato il codice,
`make catkeys` rigenera `en.catkeys` e `make bindcatalogs` incorpora i
cataloghi nell'eseguibile.

Funzioni dell'interfaccia:

- saldo e storico delle transazioni;
- apertura di link `taler://` dal menu o dagli appunti (l'apertura
  dal sistema tramite `application/x-vnd.Be.URL.taler` non è ancora provata);
- pagamento, prelievo dalla banca con accettazione dei termini
  dell'exchange, ricezione di denaro P2P, rimborsi, aggiunta di exchange.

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

Limite noto: wallet-core **1.2.1** (l'ultimo rilascio) è troppo vecchio per
l'exchange demo attuale (`WALLET_EXCHANGE_PROTOCOL_VERSION_INCOMPATIBLE`):
per prelevare KUDOS veri serve un wallet-core compilato dai sorgenti
recenti di taler-typescript-core.

```sh
# 1. wallet-core
taler-wallet-cli advanced serve --no-init &

# 2. l'applicazione
cd src/haiku
make            # requisiti: pkgman install gcc binutils make haiku_devel makefile_engine
./objects.*/EuroWallet          # il percorso esatto dipende dall'architettura
```

Socket diverso da `~/.wallet-core.sock`: impostare `TALER_WALLET_CONNECTION`,
la stessa variabile usata da `taler-wallet-cli`.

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
tests/       unit test, test di integrazione socket, server finto
docs/        analisi e decisioni
```

Il codice segue le
[Haiku coding guidelines](https://www.haiku-os.org/development/coding-guidelines).

## Licenza

Tutto il codice di EuroWallet è **MIT** (come Haiku): vedi [LICENSE](LICENSE).
Copyright 2026, Andrea Bernardi; EuroWallet contributors.

GNU Taler wallet-core e `libtalerwalletcore` (AGPL-3.0-or-later) **non**
fanno parte di questo repository:

- la build predefinita (socket) li usa come processo separato;
- solo un binario compilato con `EW_WITH_EMBEDDED`, che li collega, va
  distribuito come AGPL.

I dettagli sono in docs/ANALISI.md §4.

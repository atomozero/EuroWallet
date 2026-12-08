# EuroWallet

Wallet nativo **GNU Taler** per **Haiku** e **RenkuOS**, scritto con la Be API.

> EuroWallet **non** è un wallet dell'euro digitale della BCE. Oggi non
> esistono interfacce pubbliche dell'euro digitale per wallet di terze parti:
> il pilota parte nella seconda metà del 2027 e l'SDK è solo per Android/iOS.
> I dettagli sono in [docs/ANALISI.md](docs/ANALISI.md).

## Stato (versione 0.1, sviluppo)

| Parte | Stato |
|-------|-------|
| Core portabile (`src/core`) | Compila senza warning con `-Wall -Wextra -Werror` su **Haiku R1/beta6** (gcc 15.3) e su Linux. 103 controlli unitari superati su entrambi. Su Linux è pulito anche con ASan/UBSan e TSan. |
| Trasporto socket verso `taler-wallet-cli advanced serve` | Framing verificato sul sorgente di wallet-core. Testato su Haiku e su Linux, ma solo contro il server finto `tests/fake_wallet_server.py`. Mai provato con un wallet-core reale. |
| Interfaccia Haiku (`src/haiku`) | **Compila e si avvia su Haiku R1/beta6 x86_64** (in QEMU). Saldo e transazioni vengono mostrati correttamente con il server finto. I flussi di pagamento, prelievo e ToS non sono ancora stati provati. |
| Trasporto embedded (`libtalerwalletcore`) | Bozza non verificata e non compilata: serve il port di quickjs-tart. |

![EuroWallet su Haiku R1/beta6](docs/screenshots/eurowallet-0.1-haiku-r1beta6.png)

Funzioni dell'interfaccia:

- saldo e storico delle transazioni;
- apertura di link `taler://` dal menu o dagli appunti (l'apertura
  dal sistema tramite `application/x-vnd.Be.URL.taler` non è ancora provata);
- pagamento, prelievo dalla banca con accettazione dei termini
  dell'exchange, ricezione di denaro P2P, rimborsi, aggiunta di exchange.

## Compilare ed eseguire su Haiku / RenkuOS

Requisiti di wallet-core, **non ancora verificati su Haiku**:

- `nodejs20` da HaikuDepot;
- `taler-wallet-cli` compilato da taler-typescript-core (non è su npm);
- `python3`, per lo script `taler-helper-sqlite3` che la CLI usa per il
  database.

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

# SkeiWallet for Haiku

Native **GNU Taler** wallet for Haiku and RenkuOS, built with the Be API: withdraw digital cash from your bank, pay in online shops, and send money to people. Buyers stay private, sellers stay accountable, and the wallet runs on your own machine.

![SkeiWallet on Haiku](docs/screenshots/skeiwallet-main.png)

If SkeiWallet saves you time, consider supporting development: [![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-atomozero-yellow?logo=buymeacoffee)](https://buymeacoffee.com/atomozero)

> SkeiWallet is **not** a wallet for the ECB's digital euro. There are no
> public digital euro interfaces for third-party wallets yet: the pilot
> starts in the second half of 2027, and its SDK targets Android and iOS
> only. See [`docs/ANALISI.md`](docs/ANALISI.md) (Italian).


## Features

* Native Haiku GUI built entirely with the Be API
* Balance and transaction history, with pending items highlighted; search it, filter money in, out or not finished, and export it as CSV
* Pay for orders with `taler://pay` links, with fees shown before you confirm; when the shop offers several ways to pay (a single item or a subscription, say), choose one

* Pay with a shop's `taler://pay-template` link, opened from the menu or the clipboard, choosing the amount and the purpose when the shop leaves them open
* Withdraw from banks that offer GNU Taler, accepting the exchange's terms in the app, and choosing the amount and the exchange when the bank leaves them to the wallet
* Withdraw by bank transfer from any bank: recipient, account, amount, and subject, each with a Copy button; a `taler://withdraw-exchange` link picks the exchange and the amount
* Send money to a person with a `taler://pay-push` link and QR code; it comes back if nobody accepts it in time
* Request money with a `taler://pay-pull` link, and pay requests you receive
* Transfer coins back to a bank account (IBAN checked before sending), choosing from the accounts the wallet remembers
* An **All** button fills in the most you can transfer or send, fees included
* Identity checks (KYC): opens the exchange's verification page, or shows the small transfer that proves a bank account is yours
* Refunds, from `taler://refund` links or on demand from a completed payment
* Statistics: money in and out by day, week or month, where the money went (by shop, people, bank transfers, fees), and a table of the same figures
* Exchange manager: add, read and accept terms, remove (with a warning when coins would be lost)
* Wallet backup and restore, and automatic backups shortly after money moves
* Desktop notifications when money arrives, a transfer to the bank completes, money sent comes back, or a transaction fails
* Opens `taler://` links from the menu or the clipboard
* Talks to wallet-core as a separate service (`taler-wallet-cli`), or runs it built in, without Node.js
* Localized: English and Italian
* No dependencies beyond Haiku system libraries and wallet-core

## Quick start

### Get some test money

The GNU Taler demo at <https://demo.taler.net/> uses KUDOS, a test currency.
Open an account at the demo bank, start a withdrawal there, and open the
`taler://withdraw` link it gives you with **Open Taler link…**. SkeiWallet
shows the exchange's terms and the fees, then asks you to confirm at the
bank.

### Pay

Open a `taler://pay` link from a shop. SkeiWallet shows the merchant, the
order, and the total with fees; the payment uses the coins in this wallet,
and the merchant does not learn who you are.

![Confirm a payment](docs/screenshots/skeiwallet-payment.png)

A shop can also give a fixed `taler://pay-template` link, for example
printed at the counter. When the shop leaves the amount or the purpose
open, SkeiWallet asks for them first, then shows the order to confirm as
above.

![Fill in an order from a shop's link](docs/screenshots/skeiwallet-pay-template.png)

### Send money

Click **Send money…**, enter the amount and a purpose, and choose how
long the offer stays valid. SkeiWallet gives you a link and a QR code to
pass on, for example by e-mail or in a chat. Whoever opens it first with
a GNU Taler wallet receives the money; if nobody does, it comes back to
you. **All** fills in the most you can send, fees included. **Request
money…** works the same way the other way round.

![The link to send to the recipient](docs/screenshots/skeiwallet-send-money.png)

### Withdraw by bank transfer

For banks without GNU Taler, choose **Wallet ▸ Withdraw by bank
transfer…**, pick the exchange and the amount, and confirm the fees.
SkeiWallet shows the details of the transfer to make from your bank
account. Copy the subject exactly: it tells the exchange which wallet the
money is for. The details stay in the transaction until the coins arrive.

![Bank transfer details](docs/screenshots/skeiwallet-bank-transfer.png)

### Transfer to a bank account

**Transfer to bank…** turns coins back into money on a bank account. The
wallet remembers the accounts you withdrew from, and those you ask it to
remember after a transfer: pick one, or **Another account…** to type a
new one. **All** fills in the most you can transfer, fees included.
**Wallet ▸ Bank accounts…** lists the remembered accounts and forgets
those you no longer use.

### Statistics

**Wallet ▸ Statistics…** shows how much money came into the wallet and
went out of it over the last 30 days, 3 months, 12 months or since the
first transaction, and where it went: each shop, money sent to people,
transfers to bank accounts, and the fees. The **By type** tab splits the
money in (withdrawals, money received, refunds) and the money out
(payments, money sent, transfers, fees) into two rings. Point at a
column, a bar or a slice, or select it with the arrow keys, to read its
figures; the **Table** tab lists them all. Money counts once it has arrived, and once it has left:
a transfer still on its way to the bank has left. Failed and cancelled
transactions count for nothing, and so do payments and requests you have
not accepted yet. Refunds count as money in; they are not taken off what
you spent at the shop.

![Statistics](docs/screenshots/skeiwallet-statistics.png)

The **By type** tab splits the same money in and out into two rings, by
kind of transaction.

![Money in and out by type](docs/screenshots/skeiwallet-statistics-by-type.png)

### Backups

**SkeiWallet ▸ Settings…** turns on automatic backups (they are on from
the start): a minute after money arrives or leaves, the wallet is saved
to a folder, `~/config/settings/SkeiWallet/Backups` unless you choose
another, and only the latest ones are kept (10 unless you choose).
Empty wallets are not backed up, so a new empty wallet never pushes the
backups of the old one out of the folder. The backups contain the coins:
whoever has the files can spend them.

**Wallet ▸ Restore from a backup…** puts a backup in place of the wallet.
With the built-in wallet-core, SkeiWallet stops it, sets the wallet's
database aside (renamed `….before-restore-<date>`, never deleted), copies
the backup in its place and starts it again; if the backup cannot be
opened, the old database is put back. With a separate wallet service,
the service imports the backup itself.

The same window turns the desktop notifications on or off.

### Export the history

**Wallet ▸ Export the history…** saves the whole history as a CSV file
for a spreadsheet: date, type, state, description, amount (negative when
money left), fees, currency and transaction ID. It also lists the
refreshes the list leaves out (wallet-core renewing coins, at a small
fee), whose amounts are part of what the wallet spent.

The screenshots show test data from the fake wallet service in `tests/`,
on Haiku R1/beta6 (x86_64, in QEMU).

## Build

```
cd src/haiku
make            # needs: pkgman install gcc binutils make haiku_devel makefile_engine
./objects.*/SkeiWallet
```

`make catkeys` regenerates `locales/en.catkeys` after code changes, and
`make bindcatalogs` embeds the catalogs in the executable. The language
follows the system settings (Preferences ▸ Locale).

The interface uses private Haiku headers (`ColumnListView.h`,
`AboutWindow.h`, `AutoLocker.h`): check them on each RenkuOS update.

### Wallet service (taler-wallet-cli)

SkeiWallet keeps no coins itself: GNU Taler wallet-core does. By default
SkeiWallet talks to `taler-wallet-cli advanced serve` over a Unix socket,
and starts it when nothing answers. It looks in the `PATH` and in the
`non-packaged/bin` folders, uses the CLI's default database, and keeps
the service running after the window closes. The service log goes to
`~/config/settings/SkeiWallet/wallet-service.log`.

Requirements, verified on Haiku R1/beta6:

* `nodejs20` (`pkgman install nodejs20`)
* `taler-wallet-cli`, which is not on npm. Build it from recent
  [taler-typescript-core](https://git.taler.net/taler-typescript-core.git)
  sources, from a git checkout with history and tags
  (`git fetch --unshallow --tags`), with
  `pnpm install --filter @gnu-taler/taler-wallet-cli...` and
  `pnpm run --filter @gnu-taler/taler-wallet-cli... build`. This can be
  done on another machine: Haiku only needs the JavaScript bundle and
  the launcher. The last release, 1.2.1, is too old for the current demo
  exchange.
* `python3` with the `sqlite3` module, for the CLI's
  `taler-helper-sqlite3`

To use another socket, set `TALER_WALLET_CONNECTION`, the variable
`taler-wallet-cli` uses. A service started by hand on that socket is used
as it is:

```
nohup taler-wallet-cli --wallet-db=$HOME/other.sqlite3 advanced serve --no-init &
```

### Built-in wallet-core, without Node.js (optional)

SkeiWallet can run wallet-core in-process with `libtalerwalletcore` from
[quickjs-tart](https://git.taler.net/quickjs-tart.git), the engine of the
GNU Taler apps for Android and iOS: no Node.js, no CLI, no Python.
quickjs-tart builds on Haiku (meson, ninja, cmake) with four changes:

* in `meson.build`, make the `dl` library optional;
* in `quickjs/quickjs-libc.c`, skip `#include <sys/fcntl.h>` with
  `#if !defined(__HAIKU__)`;
* in `quickjs/quickjs.c` and `qtart.c`, add Haiku to the systems that use
  `<malloc.h>` and `malloc_usable_size`;
* in `quickjs/quickjs-http.c`, add
  `/boot/system/data/ssl/CARootCertificates.pem` to the certificate
  bundles it looks for, or every HTTPS request fails.

The JavaScript bundle shipped with quickjs-tart may be old. Rebuild it
from the same taler-typescript-core sources as the CLI
(`pnpm --filter "@gnu-taler/taler-wallet-embedded..." run build`) and put
it in place before building the library. Then:

```
cd src/haiku
make QTART=/path/to/quickjs-tart          # with build/libtalerwalletcore.so
mkdir -p objects.*/lib
cp /path/to/quickjs-tart/build/libtalerwalletcore.so \
   /path/to/quickjs-tart/build/subprojects/c-ares/libc_ares.so* objects.*/lib/
```

This build still prefers a service that answers on the socket. When there
is none, it runs wallet-core in-process on the CLI's default database
(`~/.talerwalletdb.sqlite3`, or the one named by `TALER_WALLET_DB`), so
the coins are the same either way. wallet-core then works only while
SkeiWallet is open: a withdrawal waiting for a bank transfer completes the
next time you open it. Do not run a separate service on the same database
at the same time.

A binary built this way contains AGPL code and must be distributed under
the AGPL (see [License](#license)).

### Tests

```
cd tests
make test          # unit tests of the portable core
make sockettest    # client and socket transport against the fake service
```

`SocketTest` also runs against a real wallet-core:
`./objects/SocketTest ~/.wallet-core.sock`.

`make demotest QTART=<quickjs-tart tree>` runs the built-in wallet-core
through SkeiWallet's client against the public GNU Taler demo, with a new
demo bank account: a withdrawal from the bank, money sent by link, a
transfer back to the bank, a withdrawal by bank transfer, a payment to
the demo's sandbox shop with a partial refund, payments with
`taler://pay-template` links (on templates it creates and removes), a
`taler://withdraw-exchange` link, a withdrawal from the bank whose
amount the wallet chooses, the remembered bank accounts with the most
that can be transferred or sent, the statistics, whose money in
minus money out must give the balance, an order with two choices paid
with the second (a total other than the one shown is refused), the
notifications of what finished, and a backup that must open as a wallet
with the same balance and history. It needs
internet access and libtalerwalletcore (`QTART_BUILD` if it is not in
`<tree>/build`).

## Status

Version 0.1, in development.

* **Portable core** (`src/core`): builds without warnings with
  `-Wall -Wextra -Werror` on Haiku R1/beta6 (gcc 15.3) and Linux; 544
  unit checks pass, clean under ASan/UBSan and TSan on Linux.
* **Haiku x86_64** (R1/beta6, in QEMU), tested with real money from the
  GNU Taler demo (KUDOS) against wallet-core 1.2.1 and 1.6.52-187:
  * a withdrawal from the demo bank;
  * a withdrawal by bank transfer;
  * sending money to a second wallet;
  * money requests in both directions;
  * a transfer back to the bank;
  * exchange management, including a removal that would lose coins.

  Money received and cancellation were tested with the fake service
  only. Payments, refunds, `taler://pay-template` and
  `taler://withdraw-exchange` links were tested against the demo with
  `make demotest` (built-in wallet-core 1.6.52-187 on Linux); in the
  Haiku window, with the fake service only. The same goes for a bank
  withdrawal whose amount the wallet chooses, the remembered bank
  accounts, the **All** buttons and the statistics.

  Orders with several choices and backups were tested against the demo
  with `make demotest`; in the Haiku window, with the fake service, like
  the choice of the exchange (the demo bank offers only one), the
  search, the CSV export, the settings and a desktop notification for
  money received. Which wallet-core events trigger the notifications
  was measured against the demo.
* **Built-in wallet-core**: tested on Haiku x86_64 with quickjs-tart and
  wallet-core 1.6.52-187. It opened the CLI's database and completed a
  real withdrawal by bank transfer, with no Node.js running.
* **RenkuOS ARM**: cross-compiled with the RenkuOS ARM toolchain and run
  on a Toshiba AC100, against the fake service and with the built-in
  wallet-core on real demo money. There, restoring a backup over a
  copy of a wallet replaced the database and kept the old one; a
  backup wallet-core could not open was set aside and the old wallet put
  back; files that are not wallets were refused.
* **Known issue**: with a separate wallet service, restoring goes through
  wallet-core's `importDbFromFile`. With `taler-wallet-cli` 1.6.52-187 on
  Haiku that failed for one wallet (`FOREIGN KEY constraint failed`);
  wallet-core left the wallet unchanged and SkeiWallet says so. The
  built-in wallet-core of the same version imported other wallets
  without error, and with it SkeiWallet restores by replacing the
  database instead. With the service, the backup file is valid as a
  wallet: run the service on a copy of it
  (`taler-wallet-cli --wallet-db=<copy> advanced serve …`).
* **Not supported**: shop links for carts and paywalls
  (`inventory-cart` and `paivana` templates), and templates that offer
  choices (the demo merchant refuses them without an amount).

## Documentation

- [`docs/ANALISI.md`](docs/ANALISI.md): digital euro, GNU Taler, and the
  design of a wallet for Haiku (Italian)

Source layout:

```
src/core/                  portable C++11 core (no Be API)
src/haiku/                 Haiku application: windows, resources, Makefile
src/thirdparty/qrcodegen/  QR code generator by Project Nayuki (MIT)
tests/                     unit tests, socket tests, fake wallet service
artwork/                   icon generator
docs/                      analysis and decisions
```

The code follows the
[Haiku coding guidelines](https://www.haiku-os.org/development/coding-guidelines).

## License

All SkeiWallet code is **MIT**, like Haiku: see [LICENSE](LICENSE).
Copyright 2026, Andrea Bernardi; SkeiWallet contributors.

The only third-party code included is Project Nayuki's QR code generator
(`src/thirdparty/qrcodegen`, MIT).

GNU Taler wallet-core and `libtalerwalletcore` (AGPL-3.0-or-later) are
**not** part of this repository. The default build uses them as a
separate process. Only a binary built with `QTART` (`EW_WITH_EMBEDDED`),
which links `libtalerwalletcore`, must be distributed under the AGPL.

## Be careful

> **Developer's Note**: This software may contain traces of peanuts and LLM. It has been developed with passion for the Haiku platform and the GNU Taler community.

## Support

If you find this project useful, you can buy me a coffee: [![Buy Me A Coffee](https://img.shields.io/badge/Buy%20Me%20A%20Coffee-atomozero-yellow?logo=buymeacoffee)](https://buymeacoffee.com/atomozero)

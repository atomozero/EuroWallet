#!/usr/bin/env python3
# Copyright 2026, Andrea Bernardi.
# Copyright 2026, SkeiWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
"""Fake `taler-wallet-cli advanced serve` for testing the socket transport.

Speaks the documented framing (%hello-from-server / %request ... %end /
%message ... %end), answers a few operations with canned results, and
emits notifications. It does NOT implement Taler: it exercises the client's
protocol handling and gives the user interface varied data (pending,
failed and long rows) and canned answers for the pay, withdraw (with terms
of service) and peer-to-peer flows. A taler://pay-template link whose
template id starts with "open" leaves amount and summary to the buyer, and
so does a taler://withdraw link whose id starts with "open" with the
amount. Serves any number of clients until killed.

Usage: fake_wallet_server.py SOCKET_PATH
"""
import json
import os
import random
import socket
import sys
import threading
import time


def reply(conn, obj, pretty=False):
    text = json.dumps(obj, indent=2 if pretty else None)
    conn.sendall(("%message\n" + text + "\n%end\n").encode())


def handle(conn):
    conn.sendall(b"%hello-from-server\n")
    buf = b""
    state = "hello"
    body = []
    while True:
        chunk = conn.recv(4096)
        if not chunk:
            return
        buf += chunk
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            line = line.decode()
            if state == "hello":
                if line != "%hello-from-client":
                    conn.sendall(b"%error: invalid message\n")
                    return
                state = "idle"
            elif state == "idle":
                if line != "%request":
                    conn.sendall(b"%error: invalid message\n")
                    return
                state, body = "body", []
            elif state == "body":
                if line == "%end":
                    req = json.loads("\n".join(body))
                    state = "idle"
                    answer(conn, req)
                else:
                    body.append(line)


NOW = int(time.time())
EXCHANGE = "https://exchange.demo.taler.net/"


def tx(tid, ttype, age, major, raw, eff, minor=None, summary=None,
       merchant=None, actions=None):
    t = {"transactionId": tid, "type": ttype,
         "timestamp": {"t_s": NOW - age},
         "txState": {"major": major}, "amountRaw": raw,
         "amountEffective": eff, "exchangeBaseUrl": EXCHANGE,
         "txActions": actions or ["delete"]}
    if minor:
        t["txState"]["minor"] = minor
    if summary:
        t["info"] = {"summary": summary}
        if merchant:
            t["info"]["merchant"] = {"name": merchant}
    return t


# Varied rows: long text, pending, failed, waiting for the user, refunds.
TRANSACTIONS = [
    tx("txn:payment:P1", "payment", 2 * 3600, "done", "KUDOS:3.2",
       "KUDOS:3.21", summary="Cappuccino e cornetto", merchant="Caff\u00e8 "
       "Aurora"),
    tx("txn:withdrawal:W2", "withdrawal", 5 * 3600, "pending", "KUDOS:100",
       "KUDOS:99.8", minor="bank-confirm-transfer",
       actions=["abort", "suspend"]),
    tx("txn:peer-push-credit:C1", "peer-push-credit", 26 * 3600, "done",
       "KUDOS:15", "KUDOS:14.98", summary="Quota cena di venerd\u00ec"),
    tx("txn:refund:R1", "refund", 2 * 86400, "done", "KUDOS:4.5",
       "KUDOS:4.5", summary="Rimborso spese di spedizione",
       merchant="Libreria Centrale"),
    tx("txn:payment:P2", "payment", 2 * 86400 + 600, "done", "KUDOS:23.9",
       "KUDOS:24.02", summary="Il nome della rosa, edizione tascabile, "
       "e spedizione", merchant="Libreria Centrale"),
    tx("txn:payment:P3", "payment", 4 * 86400, "failed", "KUDOS:7",
       "KUDOS:0", summary="Biglietto museo", merchant="Musei Civici"),
    tx("txn:withdrawal:W1", "withdrawal", 6 * 86400, "done", "KUDOS:50",
       "KUDOS:49.9"),
]

# Identity checks (KYC): a withdrawal waiting for the exchange's web page,
# and a transfer to a bank account whose ownership must be proved by a
# small transfer from it.
KYC_ACCOUNT = "payto://iban/DE02120300000000202051?receiver-name=Anna+Bianchi"
KYC_PUB = "9QX4HZPBM1R3T6WVA0C5E8G2JKNSY7DF3H6M9P2R5T8W1Y4B7E0G"
EXCHANGE_IBAN = ("payto://iban/DE89370400440532013000"
                 "?receiver-name=Demo+Exchange+AG")


def kyc_transactions():
    w = tx("txn:withdrawal:K1", "withdrawal", 3 * 3600, "pending",
           "KUDOS:500", "KUDOS:499.5", minor="kyc",
           actions=["abort", "suspend"])
    w["kycUrl"] = EXCHANGE + "kyc-spa/T0K3N"
    d = tx("txn:deposit:K2", "deposit", 3600, "pending", "KUDOS:40",
           "KUDOS:40.3", minor="kyc-auth", actions=["abort", "suspend"])
    d["targetPaytoUri"] = KYC_ACCOUNT
    proof = (EXCHANGE_IBAN + "&amount=KUDOS:0.01&message=Taler%20KYC%20"
             + KYC_PUB)
    d["kycAuthTransferInfo"] = {
        "debitPaytoUri": KYC_ACCOUNT, "accountPub": KYC_PUB,
        "amount": "KUDOS:0.01", "creditPaytoUris": [proof],
        "transferOptions": [{"type": "payto", "paytoUri": proof}],
        "transferOptionsExt": [{
            "status": "ok", "paytoUri": EXCHANGE_IBAN, "priority": 1,
            "transferAmount": "KUDOS:0.01",
            "transferOptions": [{"type": "payto", "paytoUri": proof}]}]}
    return [w, d]


TRANSACTIONS = kyc_transactions() + TRANSACTIONS


def older_history():
    """About fourteen months of everyday use before the rows above, the
    same at every start, for the statistics."""
    rng = random.Random(7)
    shops = [("Caff\u00e8 Aurora", "Colazione"),
             ("Libreria Centrale", "Libri"),
             ("Mercato Bio", "Spesa della settimana"),
             ("Pizzeria da Gino", "Cena"),
             ("Cinema Odeon", "Biglietti"),
             ("Ferramenta Rossi", "Attrezzi"),
             ("Musei Civici", "Ingresso mostra")]
    weights = [9, 3, 6, 3, 2, 1, 1]
    history = []
    n = 0
    for month in range(14):
        base = 8 * 86400 + month * 30 * 86400
        n += 1
        amount = rng.choice([50, 80, 100, 120])
        history.append(tx("txn:withdrawal:H%d" % n, "withdrawal",
                          base + 27 * 86400, "done", "KUDOS:%d" % amount,
                          "KUDOS:%.2f" % (amount - 0.2)))
        for _ in range(rng.randint(4, 9)):
            n += 1
            shop, what = rng.choices(shops, weights)[0]
            price = round(rng.uniform(1.5, 18), 2)
            history.append(tx("txn:payment:H%d" % n, "payment",
                              base + rng.randint(0, 26 * 86400), "done",
                              "KUDOS:%.2f" % price,
                              "KUDOS:%.2f" % (price + 0.02),
                              summary=what, merchant=shop))
        if month % 2 == 1:
            n += 1
            sent = rng.choice([5, 10, 15])
            history.append(tx("txn:peer-push-debit:H%d" % n,
                              "peer-push-debit",
                              base + rng.randint(0, 26 * 86400), "done",
                              "KUDOS:%d" % sent, "KUDOS:%d.01" % sent,
                              summary="Regalo"))
        if month % 4 == 2:
            n += 1
            history.append(tx("txn:deposit:H%d" % n, "deposit",
                              base + 3 * 86400, "done", "KUDOS:40",
                              "KUDOS:40.3"))
        n += 1
        history.append(tx("txn:refresh:H%d" % n, "refresh",
                          base + 20 * 86400, "done", "KUDOS:0",
                          "KUDOS:0.03"))
    return history


HISTORY = older_history()

PENDING = {
    "txn:payment:NEW": tx("txn:payment:NEW", "payment", 0, "dialog",
        "KUDOS:12.5", "KUDOS:12.62", minor="proposed",
        summary="Abbonamento annuale alla rivista", merchant="Edizioni Nord",
        actions=["delete"]),
    "txn:withdrawal:NEW": tx("txn:withdrawal:NEW", "withdrawal", 0, "dialog",
        "KUDOS:100", "KUDOS:99.8", minor="proposed", actions=["abort"]),
    "txn:peer-push-credit:NEW": tx("txn:peer-push-credit:NEW",
        "peer-push-credit", 0, "dialog", "KUDOS:20", "KUDOS:19.98",
        minor="proposed", actions=["delete"]),
}

EXCHANGES = {
    EXCHANGE: {"exchangeBaseUrl": EXCHANGE, "currency": "KUDOS",
               "tosStatus": "accepted", "exchangeEntryStatus": "used",
               "exchangeUpdateStatus": "ready", "inUse": True},
    "https://exchange.test.taler.net/": {
        "exchangeBaseUrl": "https://exchange.test.taler.net/",
        "currency": "TESTKUDOS", "tosStatus": "proposed",
        "exchangeEntryStatus": "preset",
        "exchangeUpdateStatus": "unavailable-update", "inUse": False},
}

CLAIM_POLLS = [0]
# the order was prepared with preparePayForUriV2: like wallet-core 1.6, the
# transaction shows 0 as the total until a choice is made
PAY_V2 = [False]
# a pay URI with "choices" in it: an order that offers several (contract v1)
WITH_CHOICES = [False]
PURSE_POLLS = [0]
SENT = {}
# as wallet-core keeps them: the account withdrawn from without a label, one
# the user remembered, and one at a demo bank the deposit cannot go to
BANK_ACCOUNTS = [
    {"bankAccountId": "acct:1", "currencies": ["KUDOS"],
     "kycCompleted": False,
     "paytoUri": "payto://iban/DE02120300000000202051"
                 "?receiver-name=Anna%20Bianchi"},
    {"bankAccountId": "acct:2", "currencies": ["KUDOS"],
     "kycCompleted": False, "label": "Conto di casa",
     "paytoUri": "payto://iban/IT60X0542811101000000123456"
                 "?receiver-name=Anna+Bianchi"},
    {"bankAccountId": "acct:3", "currencies": ["KUDOS"],
     "kycCompleted": False,
     "paytoUri": "payto://x-taler-bank/bank.demo.taler.net/anna"
                 "?receiver-name=Anna+Bianchi"},
]

# hard-wrapped Markdown, as the demo exchange serves even for text/plain
TERMS = """# Terms of Service

Last update: 3.10.2024

Welcome! This exchange is operated for **demonstration** purposes
only. KUDOS have no monetary value.

## Highlights:

-   Coins are issued against a transfer from your bank account and
    can be spent at participating merchants.
-   The exchange does not learn what you buy; merchants do not learn
    who you are.

Questions: <legal@example.com>.
"""


def answer(conn, req):
    op, rid, args = req["operation"], req["id"], req.get("args", {})
    notify = False
    if op == "initWallet":
        result = {"versionInfo": {"implementationSemver": "fake"},
                  "databaseBackend": "sqlite"}
    elif op == "getBalances":
        result = {"balances": [{
            "scopeInfo": {"type": "exchange", "currency": "KUDOS",
                          "url": EXCHANGE},
            "available": "KUDOS:142.25", "pendingIncoming": "KUDOS:99.8",
            "pendingOutgoing": "KUDOS:0", "flags": []}, {
            # an exchange added without withdrawing from it
            "scopeInfo": {"type": "exchange", "currency": "TESTKUDOS",
                          "url": "https://exchange.test.taler.net/"},
            "available": "TESTKUDOS:0", "pendingIncoming": "TESTKUDOS:0",
            "pendingOutgoing": "TESTKUDOS:0", "flags": []}],
            "haveProdBalance": False}
        # a notification before the response, as wallet-core may do
        reply(conn, {"type": "notification",
                     "payload": {"type": "balance-change"}})
    elif op == "getTransactionsV2":
        # newest first, as with a negative limit; refreshes only on request
        rows = TRANSACTIONS + [t for t in HISTORY
                               if t["type"] != "refresh"
                               or args.get("includeRefreshes")]
        rows = sorted(rows, key=lambda t: -t["timestamp"]["t_s"])
        if args.get("limit"):
            rows = rows[:abs(args["limit"])]
        result = {"transactions": rows}
    elif op == "getTransactionById":
        tid = args.get("transactionId")
        # like newer wallet-cores: the order is claimed in the background
        if tid == "txn:payment:NEW" and CLAIM_POLLS[0] > 0:
            CLAIM_POLLS[0] -= 1
            result = dict(PENDING[tid], txState={"major": "pending",
                                                  "minor": "claim-proposal"})
            reply(conn, {"type": "response", "id": rid, "operation": op,
                         "result": result})
            return
        if tid in SENT:
            # the exchange creates the purse first, then the link exists
            result = dict(SENT[tid])
            if PURSE_POLLS[0] > 0:
                PURSE_POLLS[0] -= 1
                result["txState"] = {"major": "pending",
                                     "minor": "create-purse"}
            else:
                result["txState"] = {"major": "pending", "minor": "ready"}
                kind = ("pay-pull" if result["type"] == "peer-pull-credit"
                        else "pay-push")
                result["talerUri"] = ("taler://%s/exchange.demo.taler"
                                      ".net/7Q3R5XKZ0F7B1M2N4P6S8T0V2W4Y6A8C"
                                      % kind)
            reply(conn, {"type": "response", "id": rid, "operation": op,
                         "result": result})
            return
        found = [t for t in TRANSACTIONS if t["transactionId"] == tid]
        result = PENDING.get(tid) or (found[0] if found else None)
        if result is None:
            return error(conn, rid, op, 7003, "no such transaction")
        if (tid == "txn:payment:NEW" and PAY_V2[0]
                and result["txState"]["major"] == "dialog"):
            result = dict(result, amountEffective="KUDOS:0")
    elif op == "getChoicesForPayment":
        if args.get("transactionId") != "txn:payment:NEW":
            return error(conn, rid, op, 7003, "no such transaction")
        result = {"automaticExecution": False, "choices": [{
            "amountRaw": "KUDOS:12.5", "amountEffective": "KUDOS:12.62",
            "status": "payment-possible"}]}
        if WITH_CHOICES[0]:
            result = {"automaticExecution": False, "defaultChoiceIndex": 0,
                "choices": [
                    {"amountRaw": "KUDOS:3.5", "amountEffective": "KUDOS:3.52",
                     "status": "payment-possible"},
                    {"amountRaw": "KUDOS:30", "amountEffective": "KUDOS:30.1",
                     "status": "payment-possible"},
                    {"amountRaw": "KUDOS:0", "status": "insufficient-balance",
                     "tokenDetails": {"tokensRequested": 1,
                                      "tokensAvailable": 0}}],
                "contractTerms": {
                    "token_families": {"month": {"name": "Abbonamento mensile"}},
                    "choices": [
                        {"amount": "KUDOS:3.5", "description": "Un cappuccino",
                         "inputs": [], "outputs": []},
                        {"amount": "KUDOS:30", "description":
                         "Abbonamento di un mese, un cappuccino al giorno",
                         "inputs": [], "outputs": [{"type": "token",
                         "token_family_slug": "month", "count": 1}]},
                        {"amount": "KUDOS:0", "description":
                         "Con l'abbonamento", "inputs": [{"type": "token",
                         "token_family_slug": "month"}], "outputs": []}]}}
    elif op == "checkPayForTemplate":
        uri = args.get("talerPayTemplateUri", "")
        contract = {"template_type": "fixed-order"}
        defaults = {}
        if uri.rstrip("/").rsplit("/", 1)[-1].startswith("open"):
            defaults = {"amount": "KUDOS", "summary": "Offerta libera"}
        else:
            contract.update(amount="KUDOS:12.5",
                            summary="Abbonamento annuale alla rivista")
        result = {"supportedCurrencies": ["KUDOS"], "availableBalances": [],
                  "templateDetails": {"template_contract": contract,
                                      "editable_defaults": defaults,
                                      "merchant": {"name": "Edizioni Nord"}}}
    elif op == "prepareWithdrawExchange":
        uri = args.get("talerUri", "")
        result = {"exchangeBaseUrl": EXCHANGE}
        if "a=" in uri:
            result["amount"] = uri.split("a=", 1)[1].split("&")[0].replace(
                "%3A", ":").replace("%3a", ":")
    elif op in ("preparePayForUriV2", "preparePayForUri",
                "preparePayForTemplateV2"):
        if "invalid" in args.get("talerPayUri", ""):
            return error(conn, rid, op, 7005, "Error in HTTP request")
        # V2 answers with the transaction only, before the order is claimed
        CLAIM_POLLS[0] = 2
        PAY_V2[0] = op != "preparePayForUri"
        WITH_CHOICES[0] = "choices" in args.get("talerPayUri", "")
        result = {"transactionId": "txn:payment:NEW"}
        if op == "preparePayForUri":
            result["status"] = "payment-possible"
    elif op == "prepareBankIntegratedWithdrawal":
        result = {"transactionId": "txn:withdrawal:NEW", "info": {
            "operationId": "OP", "status": "selected", "currency": "KUDOS",
            "amount": "KUDOS:100", "editableAmount": False,
            "wireFee": "KUDOS:0", "defaultExchangeBaseUrl": EXCHANGE,
            "editableExchange": False, "possibleExchanges": []}}
        # a withdrawal whose id starts with "open" leaves the amount to
        # the wallet
        if "/open" in args.get("talerWithdrawUri", ""):
            info = result["info"]
            del info["amount"]
            info["editableAmount"] = True
            info["maxAmount"] = "KUDOS:500"
        # "/choose": the bank leaves the exchange to the wallet
        if "/choose" in args.get("talerWithdrawUri", ""):
            info = result["info"]
            info["editableExchange"] = True
            info["possibleExchanges"] = [
                {"exchangeBaseUrl": EXCHANGE, "currency": "KUDOS"},
                {"exchangeBaseUrl": "https://exchange.kudos.example/",
                 "currency": "KUDOS"}]
    elif op == "getExchangeTos":
        entry = EXCHANGES.get(args.get("exchangeBaseUrl"), {})
        result = {"tosStatus": entry.get("tosStatus", "proposed"),
                  "content": TERMS, "currentEtag": "1",
                  "contentType": "text/plain"}
    elif op == "setExchangeTosAccepted" and args.get(
            "exchangeBaseUrl") in EXCHANGES:
        EXCHANGES[args["exchangeBaseUrl"]]["tosStatus"] = "accepted"
        result = {}
        notify = True
    elif op == "listExchanges":
        result = {"exchanges": [dict((k, v) for k, v in e.items()
                                     if k != "inUse")
                                for e in EXCHANGES.values()]}
    elif op == "addExchange" and "exchangeBaseUrl" in args:
        url = args["exchangeBaseUrl"]
        if "invalid" in url:
            return error(conn, rid, op, 7001, "could not reach the exchange")
        EXCHANGES.setdefault(url, {
            "exchangeBaseUrl": url, "currency": "KUDOS",
            "tosStatus": "proposed", "exchangeEntryStatus": "ephemeral",
            "exchangeUpdateStatus": "ready", "inUse": False})
        result = {}
        notify = True
    elif op == "deleteExchange":
        url = args["exchangeBaseUrl"]
        if EXCHANGES.get(url, {}).get("inUse") and not args.get("purge"):
            return error(conn, rid, op, 7033, "Exchange in use.")
        EXCHANGES.pop(url, None)
        result = {}
        notify = True
    elif op == "preparePeerPushCredit":
        result = {"transactionId": "txn:peer-push-credit:NEW",
                  "amountRaw": "KUDOS:20", "amountEffective": "KUDOS:19.98",
                  "exchangeBaseUrl": EXCHANGE,
                  "contractTerms": {"amount": "KUDOS:20",
                                    "summary": "Regalo di compleanno"}}
    elif op == "preparePeerPullDebit":
        result = {"transactionId": "txn:peer-pull-debit:NEW",
                  "amountRaw": "KUDOS:8", "amountEffective": "KUDOS:8.02",
                  "amount": "KUDOS:8", "exchangeBaseUrl": EXCHANGE,
                  "contractTerms": {"amount": "KUDOS:8",
                                    "summary": "Biglietti del concerto",
                                    "purse_expiration":
                                        {"t_s": NOW + 3 * 86400}}}
    elif op in ("checkPeerPullCredit", "initiatePeerPullCredit") and not (
            args.get("restrictScope") or args.get("exchangeBaseUrl")):
        # like wallet-core 1.x: it does not choose the exchange itself
        return error(conn, rid, op, 7048, "either exchangeBaseUrl or "
                     "restrictScope must be specified")
    elif op == "checkPeerPullCredit":
        raw = args["amount"]
        value = float(raw.split(":")[1])
        result = {"exchangeBaseUrl": EXCHANGE, "amountRaw": raw,
                  "amountEffective": "KUDOS:%g" % (value - 0.01),
                  "numCoins": 1}
    elif op == "initiatePeerPullCredit":
        terms = args["partialContractTerms"]
        tid = "txn:peer-pull-credit:ASK%d" % (len(SENT) + 1)
        value = float(terms["amount"].split(":")[1])
        t = tx(tid, "peer-pull-credit", 0, "pending", terms["amount"],
               "KUDOS:%g" % (value - 0.01), actions=["abort"])
        t["info"] = {"summary": terms["summary"],
                     "expiration": terms.get("purse_expiration")}
        SENT[tid] = t
        PURSE_POLLS[0] = 2
        # newer wallet-cores leave the link out: it comes with the purse
        result = {"transactionId": tid}
        notify = True
    elif op in ("confirmPay", "confirmWithdrawal", "confirmPeerPushCredit",
                "confirmPeerPullDebit",
                "setExchangeTosAccepted", "abortTransaction",
                "deleteTransaction", "startRefundQueryForUri", "addExchange"):
        result = {"type": "done"} if op == "confirmPay" else {}
        notify = True
    elif op in ("checkPeerPushDebitV2", "checkPeerPushDebit"):
        raw = args["amount"]
        value = float(raw.split(":")[1])
        if value > 142.25:
            result = {"type": "insufficient-balance",
                      "insufficientBalanceDetails": {}}
        else:
            result = {"type": "ok", "amountRaw": raw,
                      "amountEffective": "KUDOS:%g" % (value + 0.02),
                      "exchangeBaseUrl": EXCHANGE,
                      "maxExpirationDate": {"t_s": NOW + 30 * 86400},
                      "defaultExpiration": {"d_us": 3 * 86400 * 10**6}}
    elif op == "initiatePeerPushDebit":
        terms = args["partialContractTerms"]
        tid = "txn:peer-push-debit:SENT%d" % (len(SENT) + 1)
        value = float(terms["amount"].split(":")[1])
        t = tx(tid, "peer-push-debit", 0, "pending", terms["amount"],
               "KUDOS:%g" % (value + 0.02), actions=["abort"])
        t["info"] = {"summary": terms["summary"],
                     "expiration": terms.get("purse_expiration")}
        SENT[tid] = t
        PURSE_POLLS[0] = 2
        result = {"transactionId": tid, "exchangeBaseUrl": EXCHANGE,
                  "pursePub": "P", "mergePriv": "M", "contractPriv": "C"}
        notify = True
    elif op == "getDepositWireTypes":
        result = {"wireTypeDetails": [{"paymentTargetType": "iban",
                                       "preferredEntryType": "iban"}]}
    elif op == "checkDeposit":
        raw = args["amount"]
        value = float(raw.split(":")[1])
        if value > 142.25:
            return error(conn, rid, op, 7026, "insufficient balance")
        result = {"totalDepositCost": "KUDOS:%g" % (value + 0.03),
                  "effectiveDepositAmount": "KUDOS:%g" % (value - 0.1),
                  "fees": {"coin": "KUDOS:0.03", "wire": "KUDOS:0.1",
                           "refresh": "KUDOS:0"}}
    elif op == "getMaxDepositAmount":
        best = {"instructedAmount": "KUDOS:142.12",
                "effectiveAmount": "KUDOS:142.25",
                "rawAmount": "KUDOS:142.02",
                "fees": {"coin": "KUDOS:0.13", "wire": "KUDOS:0.1",
                         "refresh": "KUDOS:0"}}
        result = {"material": best, "available": best,
                  "exchangeDiagnostics": {}}
    elif op == "getMaxPeerPushDebitAmount":
        result = {"rawAmount": "KUDOS:142.23",
                  "effectiveAmount": "KUDOS:142.25",
                  "exchangeBaseUrl": EXCHANGE}
    elif op == "listBankAccounts":
        result = {"accounts": BANK_ACCOUNTS}
    elif op == "addBankAccount":
        same = [a for a in BANK_ACCOUNTS
                if a["paytoUri"] == args["paytoUri"]
                or a["bankAccountId"] == args.get("replaceBankAccountId")]
        account = same[0] if same else {
            "bankAccountId": "acct:%d" % (len(BANK_ACCOUNTS) + 10),
            "kycCompleted": False}
        account.update({"paytoUri": args["paytoUri"], "label": args["label"],
                        "currencies": args.get("currencies") or []})
        if not same:
            BANK_ACCOUNTS.append(account)
        result = {"bankAccountId": account["bankAccountId"]}
    elif op == "forgetBankAccount":
        BANK_ACCOUNTS[:] = [a for a in BANK_ACCOUNTS
                            if a["bankAccountId"] != args["bankAccountId"]]
        result = {}
    elif op == "createDepositGroup":
        result = {"transactionId": "txn:deposit:NEW", "depositGroupId": "D",
                  "txState": {"major": "pending", "minor": "deposit"}}
        notify = True
    elif op == "getWithdrawalDetailsForAmount":
        value = float(args["amount"].split(":")[1])
        result = {"exchangeBaseUrl": args["exchangeBaseUrl"],
                  "amountRaw": args["amount"],
                  "amountEffective": "KUDOS:%g" % round(value - 0.06, 2),
                  "numCoins": 6, "withdrawalAccountsList": [],
                  "kycRequired": False}
    elif op == "acceptManualWithdrawal":
        reserve = "ABGEQ0CNRCYH37MW2QAF625T7E7D9MAW4H186B256R1J88E1XMAG"
        account = ("payto://iban/DE89370400440532013000?receiver-name="
                   "Demo%20Exchange%20AG")
        value = float(args["amount"].split(":")[1])
        t = tx("txn:withdrawal:M1", "withdrawal", 0, "pending",
               args["amount"], "KUDOS:%g" % round(value - 0.06, 2),
               minor="exchange-wait-reserve", actions=["abort", "suspend"])
        t["withdrawalDetails"] = {
            "type": "manual-transfer", "reservePub": reserve,
            "exchangePaytoUris": [account + "&message=Taler%20" + reserve],
            "exchangeCreditAccountDetails": [{
                "status": "ok", "paytoUri": account,
                "transferAmount": args["amount"], "transferOptions": [{
                    "type": "payto", "qrCodes": [],
                    "paytoUri": account + "&amount=" + args["amount"].replace(
                        ":", "%3A") + "&message=Taler%20" + reserve}]}]}
        TRANSACTIONS[:] = [x for x in TRANSACTIONS
                           if x["transactionId"] != "txn:withdrawal:M1"]
        TRANSACTIONS.insert(0, t)
        result = {"transactionId": t["transactionId"], "reservePub": reserve,
                  "withdrawalAccountsList": []}
        notify = True
    elif op == "startRefundQuery":
        # the bookshop refunds the shipping of the second order once
        if (args["transactionId"] == "txn:payment:P2" and not any(
                t["transactionId"] == "txn:refund:R2" for t in TRANSACTIONS)):
            TRANSACTIONS.insert(0, tx("txn:refund:R2", "refund", 0, "done",
                "KUDOS:3.9", "KUDOS:3.9", summary="Il nome della rosa, "
                "spedizione", merchant="Libreria Centrale"))
        result = {}
        notify = True
    elif op == "exportDbToFile":
        path = "%s/%s.sqlite3" % (args["directory"], args["stem"])
        # starts like an SQLite database, as the app checks
        open(path, "wb").write(b"SQLite format 3\0" + b"\0" * 84)
        result = {"path": path}
    elif op == "importDbFromFile":
        if not args["path"].endswith((".sqlite3", ".json")):
            return error(conn, rid, op, 7002, "DB file import only supports "
                         ".json and .sqlite3 files")
        result = {}
        notify = True
    elif op == "shutdown":
        result = {}
    else:
        return error(conn, rid, op, 7007, "unknown operation")
    # pretty=True makes the JSON span several lines, like the real server may
    reply(conn, {"type": "response", "id": rid, "operation": op,
                 "result": result}, pretty=True)
    if notify:
        reply(conn, {"type": "notification",
                     "payload": {"type": "transaction-state-transition"}})
    if op == "confirmPeerPushCredit":
        # the money arrives at once, as the desktop notification tells
        reply(conn, {"type": "notification", "payload": {
            "type": "transaction-state-transition",
            "transactionId": "txn:peer-push-credit:NEW",
            "oldTxState": {"major": "pending", "minor": "merge"},
            "newTxState": {"major": "done"}}})


def error(conn, rid, op, code, hint):
    reply(conn, {"type": "error", "id": rid, "operation": op,
                 "error": {"code": code, "hint": hint}})


def main():
    path = sys.argv[1]
    if os.path.exists(path):
        os.unlink(path)
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(path)
    srv.listen(4)
    print("ready", flush=True)
    # one thread per client, like the real server; runs until killed
    while True:
        conn, _ = srv.accept()
        threading.Thread(target=serve, args=(conn,), daemon=True).start()


def serve(conn):
    with conn:
        try:
            handle(conn)
        except (OSError, ValueError):
            pass


if __name__ == "__main__":
    main()

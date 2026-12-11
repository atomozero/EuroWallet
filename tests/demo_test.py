#!/usr/bin/env python3
# Copyright 2026, Andrea Bernardi.
# Copyright 2026, SkeiWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
"""End-to-end test against the public GNU Taler demo (KUDOS, no real money).

Runs the built-in wallet-core through EmbeddedDriver, with SkeiWallet's
client and parsers, and a new account at the demo bank. Checks:

  1. a withdrawal started at the bank;
  2. sending money with a taler://pay-push link, accepted by the same wallet;
  3. a transfer back to the bank account;
  4. a withdrawal by a bank transfer, made with the details the wallet shows;
  0. a taler://withdraw-exchange link (wallet-core fetches the exchange
     before it answers, so its currency is known);
  5. paying an order of the demo merchant's sandbox shop, and a refund of
     part of it;
  6. paying with taler://pay-template links: a fixed order, and one where
     the buyer chooses amount and summary (the templates are removed at
     the end);
  7. a withdrawal started at the bank without an amount, which the wallet
     chooses;
  8. the bank accounts the wallet remembers (the one withdrawn from, one
     remembered, replaced and forgotten), and the most that can be
     transferred or sent, which wallet-core then accepts;
  9. the statistics: money in minus money out is the balance;
 10. an order with two choices (contract v1), paid with the second as the
     payment dialog does, a total other than the one shown refused, and
     the payment told as finished;
 11. a backup (exportDbToFile) that opens as a wallet with the same
     balance and history, as a restore by replacing the database needs.

Usage: demo_test.py <EmbeddedDriver> <wallet database>
Needs internet access; takes a few minutes. The bank account's password is
random and never printed.
"""

import base64
import decimal
import json
import os
import secrets
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.request

BANK = "https://bank.demo.taler.net/"
EXCHANGE = "https://exchange.demo.taler.net/"
# the demo's public sandbox shop; its access token is published by GNU Taler
MERCHANT = "https://backend.demo.taler.net/instances/sandbox/"
MERCHANT_AUTH = "Bearer secret-token:sandbox"


class Failure(Exception):
    pass


class Bank:
    def __init__(self):
        self.user = "skeiwallet-" + secrets.token_hex(5)
        password = secrets.token_urlsafe(18)
        self.auth = "Basic " + base64.b64encode(
            f"{self.user}:{password}".encode()).decode()
        self.call("POST", "accounts", {"username": self.user,
            "password": password, "name": "SkeiWallet test"}, authed=False)

    def call(self, method, path, body=None, authed=True):
        request = urllib.request.Request(BANK + path, method=method,
            data=json.dumps(body).encode() if body is not None else None,
            headers={"Content-Type": "application/json"})
        if authed:
            request.add_header("Authorization", self.auth)
        with urllib.request.urlopen(request, timeout=60) as response:
            text = response.read()
            return json.loads(text) if text else None

    def balance(self):
        return self.call("GET", f"accounts/{self.user}")["balance"]["amount"]


class Merchant:
    def call(self, method, path, body=None):
        request = urllib.request.Request(MERCHANT + path, method=method,
            data=json.dumps(body).encode() if body is not None else None,
            headers={"Content-Type": "application/json",
                "Authorization": MERCHANT_AUTH})
        with urllib.request.urlopen(request, timeout=60) as response:
            text = response.read()
            return json.loads(text) if text else None

    def __init__(self):
        self.templates = []

    def order(self, order_id):
        return self.call("GET", f"private/orders/{order_id}")

    def template(self, contract):
        template_id = "skeiwallet-test-" + secrets.token_hex(5)
        self.call("POST", "private/templates", {"template_id": template_id,
            "template_description": "SkeiWallet test",
            "template_contract": contract})
        self.templates.append(template_id)
        return ("taler://pay-template/" + MERCHANT.split("://", 1)[1]
            + template_id)

    def remove_templates(self):
        for template_id in self.templates:
            self.call("DELETE", f"private/templates/{template_id}")


def value(amount):
    """KUDOS:1.5 -> Decimal("1.5")"""
    return decimal.Decimal(amount.split(":", 1)[1])


class Wallet:
    def __init__(self, driver, database):
        self.process = subprocess.Popen([driver, database],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self._answer("init")

    def _answer(self, operation):
        while True:
            line = self.process.stdout.readline()
            if not line:
                raise Failure(f"the driver exited during {operation}")
            if line.startswith("@@ "):
                answer = json.loads(line[3:])
                if not answer["ok"]:
                    raise Failure(f"{operation}: "
                        + json.dumps(answer["error"])[:400])
                return answer["result"]

    def call(self, operation, arguments=None):
        line = operation
        if arguments is not None:
            line += "\t" + json.dumps(arguments)
        self.process.stdin.write(line + "\n")
        self.process.stdin.flush()
        return self._answer(operation)

    def transaction(self, transaction_id):
        for row in self.call("transactions"):
            if row["id"] == transaction_id:
                return row
        raise Failure(f"{transaction_id} is not in the history")

    def available(self):
        return self.call("balances")[0]["available"]

    def close(self):
        self.process.stdin.close()
        self.process.wait(timeout=60)


def wait_for(condition, what, seconds=180):
    deadline = time.time() + seconds
    while time.time() < deadline:
        if condition():
            return
        time.sleep(3)
    raise Failure(f"timed out waiting for {what}")


def check(condition, what):
    if not condition:
        raise Failure(what)
    print(f"  ok: {what}")


def pay_template(wallet, uri, amount, summary, price, order):
    before = value(wallet.available())
    prepared = wallet.call("prepareTemplatePay", {"talerPayTemplateUri": uri,
        "amount": amount, "summary": summary})
    transaction_id = prepared["transactionId"]
    wait_for(lambda: wallet.call("payOffer", {"transactionId":
        transaction_id})["major"] != "pending", "the order", 60)
    shown = wallet.call("payOffer", {"transactionId": transaction_id})
    check(shown["status"] == "payment-possible" and shown["price"] == price
        and shown["summary"] == order, f"the order: {order}, {price}")
    wallet.call("confirmPay", {"transactionId": transaction_id})
    wait_for(lambda: wallet.transaction(transaction_id)["major"] == "done",
        "the payment to complete")
    wait_for(lambda: value(wallet.available()) == before
        - value(shown["total"]), "the total to leave the wallet")
    print(f"  ok: paid, {wallet.available()} left")


def run(wallet, bank, merchant):
    print("0. a taler://withdraw-exchange link")
    link = wallet.call("prepareWithdrawExchange", {"talerUri":
        "taler://withdraw-exchange/exchange.demo.taler.net/?a=KUDOS%3A3"})
    check(link["exchangeBaseUrl"] == EXCHANGE, "the exchange of the link")
    check(link.get("amount") == "KUDOS:3", "the amount of the link")
    known = [e for e in wallet.call("listExchanges", {})["exchanges"]
        if e["exchangeBaseUrl"] == EXCHANGE]
    check(known and known[0]["currency"] == "KUDOS",
        "the exchange is listed with its currency")
    link = wallet.call("prepareWithdrawExchange", {"talerUri":
        "taler://withdraw-exchange/exchange.demo.taler.net/"})
    check("amount" not in link, "a link without an amount")

    print("1. withdrawal started at the bank")
    withdrawal = bank.call("POST", f"accounts/{bank.user}/withdrawals",
        {"amount": "KUDOS:20"})
    prepared = wallet.call("prepareBankIntegratedWithdrawal",
        {"talerWithdrawUri": withdrawal["taler_withdraw_uri"]})
    transaction_id = prepared["transactionId"]
    wallet.call("addExchange", {"uri": EXCHANGE})
    wallet.call("setExchangeTosAccepted", {"exchangeBaseUrl": EXCHANGE})
    wallet.call("confirmWithdrawal", {"transactionId": transaction_id,
        "exchangeBaseUrl": EXCHANGE, "amount": "KUDOS:20"})
    # wallet-core tells the bank the exchange in the background
    path = f"withdrawals/{withdrawal['withdrawal_id']}"
    wait_for(lambda: bank.call("GET", path, authed=False)["status"]
        == "selected", "the bank to learn the exchange")
    bank.call("POST", f"accounts/{bank.user}/{path}/confirm", {})
    wait_for(lambda: wallet.transaction(transaction_id)["major"] == "done",
        "the coins")
    check(wallet.available() == "KUDOS:20", "20 KUDOS in the wallet")

    print("2. sending money with a link")
    pushed = wallet.call("initiatePeerPushDebit", {"partialContractTerms": {
        "amount": "KUDOS:3", "summary": "Test",
        "purse_expiration": {"t_s": int(time.time()) + 3600}}})
    wait_for(lambda: wallet.transaction(pushed["transactionId"])["talerUri"],
        "the link")
    link = wallet.transaction(pushed["transactionId"])["talerUri"]
    check(link.startswith("taler://pay-push/"), "a taler://pay-push link")
    accepted = wallet.call("preparePeerPushCredit", {"talerUri": link})
    wallet.call("confirmPeerPushCredit",
        {"transactionId": accepted["transactionId"]})
    wait_for(lambda: wallet.transaction(accepted["transactionId"])["major"]
        == "done", "the money to arrive")
    check(wallet.available() == "KUDOS:20", "the money came back")

    print("3. transfer to the bank account")
    payto = (f"payto://x-taler-bank/bank.demo.taler.net/{bank.user}"
        "?receiver-name=SkeiWallet+test")
    wallet.call("checkDeposit", {"depositPaytoUri": payto,
        "amount": "KUDOS:5"})
    deposit = wallet.call("createDepositGroup", {"depositPaytoUri": payto,
        "amount": "KUDOS:5"})
    wait_for(lambda: wallet.available() == "KUDOS:15", "the coins to go")
    row = wallet.transaction(deposit["transactionId"])
    check(row["type"] == "deposit" and row["major"] in ("pending",
        "finalizing", "done"), f"deposit {row['major']}/{row['minor']}")

    print("4. withdrawal by a bank transfer")
    manual = wallet.call("acceptManualWithdrawal",
        {"exchangeBaseUrl": EXCHANGE, "amount": "KUDOS:7"})
    row = wallet.transaction(manual["transactionId"])
    check(row["minor"] == "exchange-wait-reserve", "waiting for the transfer")
    check(row["transferSubject"].startswith("Taler "),
        "the subject names the reserve")
    check(row["transferAmount"] == "KUDOS:7", "the amount to transfer")
    check("message=" in row["transferPayto"], "the subject is in the URI")
    bank.call("POST", f"accounts/{bank.user}/transactions",
        {"payto_uri": row["transferPayto"]})
    wait_for(lambda: wallet.transaction(manual["transactionId"])["major"]
        == "done", "the coins", 300)
    check(wallet.available() == "KUDOS:22", "22 KUDOS in the wallet")

    print("5. paying an order, and a refund")

    def order_uri(amount, summary):
        created = merchant.call("POST", "private/orders",
            {"order": {"amount": amount, "summary": summary}})
        order_id = created["order_id"]
        return order_id, merchant.order(order_id)["taler_pay_uri"]

    def offer(pay_uri):
        transaction_id = wallet.call("preparePay",
            {"talerPayUri": pay_uri})["transactionId"]
        # wallet-core claims the order from the merchant in the background
        wait_for(lambda: wallet.call("payOffer", {"transactionId":
            transaction_id})["major"] != "pending", "the order", 60)
        return wallet.call("payOffer", {"transactionId": transaction_id})

    _, pay_uri = order_uri("KUDOS:400", "SkeiWallet test, too expensive")
    shown = offer(pay_uri)
    check(shown["status"] == "insufficient-balance",
        "an order above the balance cannot be paid")
    wallet.call("abortTransaction", {"transactionId": shown["transactionId"]})

    order_id, pay_uri = order_uri("KUDOS:4", "SkeiWallet test order")
    check(pay_uri.startswith("taler://pay/"), "a taler://pay link")
    shown = offer(pay_uri)
    check(shown["major"] == "dialog", "the order waits for the user")
    check(shown["status"] == "payment-possible", "the wallet can pay")
    check(shown["summary"] == "SkeiWallet test order", "the order")
    check(shown["merchant"], "the merchant's name")
    check(shown["price"] == "KUDOS:4", "the price")
    total = value(shown["total"])
    check(total >= 4, f"the total with fees: {shown['total']}")
    before = value(wallet.available())
    wallet.call("confirmPay", {"transactionId": shown["transactionId"]})
    wait_for(lambda: merchant.order(order_id)["order_status"] == "paid",
        "the merchant to see the payment")
    wait_for(lambda: wallet.transaction(shown["transactionId"])["major"]
        == "done", "the payment to complete")
    wait_for(lambda: value(wallet.available()) == before - total,
        "the total to leave the wallet")
    print(f"  ok: the total was paid, {wallet.available()} left")

    refund = merchant.call("POST", f"private/orders/{order_id}/refund",
        {"refund": "KUDOS:1", "reason": "SkeiWallet test refund"})
    refund_uri = refund["taler_refund_uri"]
    check(refund_uri.startswith("taler://refund/"), "a taler://refund link")
    paid = value(wallet.available())
    wallet.call("startRefundQueryForUri", {"talerRefundUri": refund_uri})
    wait_for(lambda: any(row["type"] == "refund" and row["major"] == "done"
        for row in wallet.call("transactions")), "the refund")
    row = next(row for row in wallet.call("transactions")
        if row["type"] == "refund")
    check(row["amountRaw"] == "KUDOS:1", "a refund of 1 KUDOS")
    received = value(row["amountEffective"])
    wait_for(lambda: value(wallet.available()) == paid + received,
        "the refund to reach the balance")
    print(f"  ok: the refund is in the wallet, {wallet.available()}")

    print("6. paying with template links")
    fixed = merchant.template({"amount": "KUDOS:2",
        "summary": "SkeiWallet test, fixed"})
    shown = wallet.call("templateOffer", {"talerPayTemplateUri": fixed})
    check(shown["supported"] and not shown["askAmount"]
        and not shown["askSummary"], "a fixed template asks for nothing")
    check(shown["amount"] == "KUDOS:2", "the fixed amount")
    pay_template(wallet, fixed, "", "", "KUDOS:2", "SkeiWallet test, fixed")

    free = merchant.template({"currency": "KUDOS"})
    shown = wallet.call("templateOffer", {"talerPayTemplateUri": free})
    check(shown["askAmount"] and shown["askSummary"],
        "an open template asks for amount and summary")
    check(shown["currency"] == "KUDOS", "the currency to ask for")
    pay_template(wallet, free, "KUDOS:1.5", "SkeiWallet test, open",
        "KUDOS:1.5", "SkeiWallet test, open")

    print("7. a withdrawal whose amount the wallet chooses")
    withdrawal = bank.call("POST", f"accounts/{bank.user}/withdrawals", {})
    shown = wallet.call("bankWithdrawal",
        {"talerWithdrawUri": withdrawal["taler_withdraw_uri"]})
    check(shown["askAmount"] and not shown["amount"],
        "the bank leaves the amount to the wallet")
    check(shown["currency"] == "KUDOS", "the currency to ask for")
    check(shown["exchange"] == EXCHANGE, "the exchange of the bank")
    print(f"  limits: {shown['minAmount'] or '-'} to "
        f"{shown['maxAmount'] or '-'}")
    before = value(wallet.available())
    wallet.call("confirmWithdrawal", {"transactionId": shown["transactionId"],
        "exchangeBaseUrl": shown["exchange"], "amount": "KUDOS:3"})
    path = f"withdrawals/{withdrawal['withdrawal_id']}"
    wait_for(lambda: bank.call("GET", path, authed=False)["status"]
        == "selected", "the bank to learn the exchange and amount")
    check(bank.call("GET", path, authed=False)["amount"] == "KUDOS:3",
        "the bank got the amount from the wallet")
    bank.call("POST", f"accounts/{bank.user}/{path}/confirm", {})
    wait_for(lambda: wallet.transaction(shown["transactionId"])["major"]
        == "done", "the coins")
    check(value(wallet.available()) == before + 3, "3 more KUDOS")

    print("8. remembered bank accounts, and the most that can go")
    own = f"payto://x-taler-bank/bank.demo.taler.net/{bank.user}"
    banks = {"currency": "KUDOS", "bankHosts": ["bank.demo.taler.net"]}
    shown = wallet.call("depositAccounts", banks)
    check([a for a in shown if a["paytoUri"].startswith(own + "?")],
        "the account withdrawn from is offered")
    other = (f"payto://x-taler-bank/bank.demo.taler.net/{bank.user}-other"
        "?receiver-name=Someone+else")
    added = wallet.call("rememberAccount", {"paytoUri": other,
        "label": "Someone else", "currency": "KUDOS", "replaceId": ""})
    renamed = other.replace("Someone+else", "Someone%20Else")
    wallet.call("rememberAccount", {"paytoUri": renamed,
        "label": "Someone Else", "currency": "KUDOS",
        "replaceId": added["bankAccountId"]})
    shown = wallet.call("depositAccounts", banks)
    mine = [a for a in shown if "-other" in a["paytoUri"]]
    check(len(mine) == 1 and mine[0]["holder"] == "Someone Else",
        "a remembered account, replaced with a new holder")
    check(not wallet.call("depositAccounts", {"currency": "KUDOS",
        "bankHosts": []}), "no IBAN account to offer")
    wallet.call("forgetAccount", {"id": mine[0]["id"]})
    check(not [a for a in wallet.call("depositAccounts", banks)
        if "-other" in a["paytoUri"]], "the account forgotten")

    payto = own + "?receiver-name=SkeiWallet+test"
    available = value(wallet.available())
    most = wallet.call("maxDeposit", {"currency": "KUDOS", "paytoUri": payto})
    check(0 < value(most["amount"]) <= available,
        f"the most that can be transferred: {most['amount']}")
    quote = wallet.call("checkDeposit", {"depositPaytoUri": payto,
        "amount": most["amount"]})
    check(value(quote["totalDepositCost"]) <= available,
        "wallet-core accepts it, fees included")
    most = wallet.call("maxSend", {"currency": "KUDOS"})
    check(0 < value(most["rawAmount"]) <= available,
        f"the most that can be sent: {most['rawAmount']}")
    quote = wallet.call("checkSend", {"amount": most["rawAmount"]})
    check(value(quote["amountEffective"]) <= available,
        "wallet-core accepts it, fees included")

    for row in wallet.call("transactions"):
        check(not row["kycUrl"] and not row["kycPayto"],
            f"{row['type']}: no identity check")

    print("9. statistics")
    # once the refreshes are over, money in minus money out is the balance
    def reconciles():
        stats = wallet.call("spending", {"currency": "KUDOS"})
        return (round(value(stats["in"]) - value(stats["out"]), 8)
                == value(wallet.available()))
    wait_for(reconciles, "money in minus money out to make the balance")
    stats = wallet.call("spending", {"currency": "KUDOS"})
    print(f"  in {stats['in']}, out {stats['out']}, fees {stats['fees']}, "
          f"{stats['count']} transactions, {stats['refreshes']} refreshes")
    print(f"  ok: money in minus money out is the balance, "
          f"{wallet.available()}")
    total = sum(value(c["amount"]) for c in stats["categories"])
    check(round(total, 8) == value(stats["out"]),
        "the destinations make up the money out")
    shops = [c["name"] for c in stats["categories"] if c["kind"] == 0]
    check(bool(shops), f"payments by shop: {', '.join(shops)}")
    # 100 - 20 - 7 - 3, plus the 5 transferred back once the exchange pays
    check(bank.balance() in ("KUDOS:70", "KUDOS:75"),
        "the bank account was charged for the three withdrawals")

    print("10. an order with choices, and what finished")
    wallet.call("notifications")
    created = merchant.call("POST", "private/orders", {"order": {
        "version": 1, "summary": "SkeiWallet test, choices",
        "choices": [
            {"amount": "KUDOS:2", "description": "Espresso"},
            {"amount": "KUDOS:3.5", "description": "Cappuccino"}]}})
    order_id = created["order_id"]
    pay_uri = merchant.order(order_id)["taler_pay_uri"]
    transaction_id = wallet.call("preparePay",
        {"talerPayUri": pay_uri})["transactionId"]
    wait_for(lambda: wallet.call("payOffer", {"transactionId":
        transaction_id})["major"] != "pending", "the order", 60)
    shown = wallet.call("payOffer", {"transactionId": transaction_id})
    choices = shown["choiceList"]
    check([c["description"] for c in choices] == ["Espresso", "Cappuccino"],
        "both choices, with the merchant's descriptions")
    check(all(c["payable"] for c in choices), "both can be paid")
    chosen = choices[1]
    check(value(chosen["total"]) >= 3.5, f"the total: {chosen['total']}")
    try:
        wallet.call("confirmChoice", {"transactionId": transaction_id,
            "choiceIndex": 1, "expectedTotal": "KUDOS:0.01"})
        raise Failure("a total other than the one shown was paid")
    except Failure as error:
        check("other than" not in str(error),
            "a total other than the one shown is refused")
    before = value(wallet.available())
    wallet.call("confirmChoice", {"transactionId": transaction_id,
        "choiceIndex": 1, "expectedTotal": chosen["total"]})
    wait_for(lambda: merchant.order(order_id)["order_status"] == "paid",
        "the merchant to see the payment")
    wait_for(lambda: value(wallet.available()) == before
        - value(chosen["total"]), "the second choice's total to leave")
    finished = wallet.call("notifications")["finished"]
    check(any(f["transactionId"] == transaction_id and f["state"] == "done"
        for f in finished), "the payment was told as finished")
    check(not any(f["type"] == "refresh" for f in finished),
        "refreshes are not told")

    print("11. a backup opens as a wallet")
    directory = tempfile.mkdtemp(prefix="skeiwallet-demotest-")
    exported = wallet.call("exportDbToFile", {"directory": directory,
        "stem": "backup"})["path"]
    with open(exported, "rb") as file:
        check(file.read(16) == b"SQLite format 3\0", "an SQLite file")
    copy = os.path.join(directory, "restored.sqlite3")
    shutil.copyfile(exported, copy)
    restored = Wallet(DRIVER, copy)
    try:
        check(restored.available() == wallet.available(),
            f"the backup holds the balance, {restored.available()}")
        check(len(restored.call("transactions"))
            == len(wallet.call("transactions")), "and the history")
    finally:
        restored.close()
        shutil.rmtree(directory)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    global DRIVER
    DRIVER = sys.argv[1]
    bank = Bank()
    merchant = Merchant()
    wallet = Wallet(sys.argv[1], sys.argv[2])
    try:
        run(wallet, bank, merchant)
    except (Failure, urllib.error.URLError) as error:
        print(f"FAIL: {error}")
        return 1
    finally:
        wallet.close()
        merchant.remove_templates()
    print("PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())

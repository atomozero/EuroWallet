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
  5. paying an order of the demo merchant's sandbox shop, and a refund of
     part of it.

Usage: demo_test.py <EmbeddedDriver> <wallet database>
Needs internet access; takes a few minutes. The bank account's password is
random and never printed.
"""

import base64
import decimal
import json
import secrets
import subprocess
import sys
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

    def order(self, order_id):
        return self.call("GET", f"private/orders/{order_id}")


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


def run(wallet, bank):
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
    merchant = Merchant()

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

    for row in wallet.call("transactions"):
        check(not row["kycUrl"] and not row["kycPayto"],
            f"{row['type']}: no identity check")
    # 100 - 20 - 7, plus the 5 transferred back once the exchange pays
    check(bank.balance() in ("KUDOS:73", "KUDOS:78"),
        "the bank account was charged for both withdrawals")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    bank = Bank()
    wallet = Wallet(sys.argv[1], sys.argv[2])
    try:
        run(wallet, bank)
    except (Failure, urllib.error.URLError) as error:
        print(f"FAIL: {error}")
        return 1
    finally:
        wallet.close()
    print("PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())

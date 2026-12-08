#!/usr/bin/env python3
# Copyright 2026, Andrea Bernardi.
# Copyright 2026, EuroWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
"""Fake `taler-wallet-cli advanced serve` for testing the socket transport.

Speaks the documented framing (%hello-from-server / %request ... %end /
%message ... %end), answers a few operations with canned results, and
emits one notification. It does NOT implement Taler: it only exercises our
client's protocol handling.

Usage: fake_wallet_server.py SOCKET_PATH
"""
import json
import os
import socket
import sys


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


def answer(conn, req):
    op, rid = req["operation"], req["id"]
    if op == "initWallet":
        result = {"versionInfo": {"implementationSemver": "fake"},
                  "databaseBackend": "sqlite"}
    elif op == "getBalances":
        result = {"balances": [{
            "scopeInfo": {"type": "exchange", "currency": "KUDOS",
                          "url": "https://exchange.demo.taler.net/"},
            "available": "KUDOS:42.25", "pendingIncoming": "KUDOS:0",
            "pendingOutgoing": "KUDOS:0", "flags": []}],
            "haveProdBalance": False}
        # a notification before the response, as wallet-core may do
        reply(conn, {"type": "notification",
                     "payload": {"type": "balance-change"}})
    elif op == "getTransactionsV2":
        result = {"transactions": [{
            "transactionId": "txn:withdrawal:FAKE", "type": "withdrawal",
            "timestamp": {"t_s": 1765200000}, "txState": {"major": "done"},
            "amountRaw": "KUDOS:50", "amountEffective": "KUDOS:49.9",
            "exchangeBaseUrl": "https://exchange.demo.taler.net/"}]}
    elif op == "shutdown":
        result = {}
    else:
        reply(conn, {"type": "error", "id": rid, "operation": op,
                     "error": {"code": 7002, "hint": "fake server: " + op}})
        return
    # pretty=True makes the JSON span several lines, like the real server may
    reply(conn, {"type": "response", "id": rid, "operation": op,
                 "result": result}, pretty=True)


def main():
    path = sys.argv[1]
    if os.path.exists(path):
        os.unlink(path)
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(path)
    srv.listen(1)
    print("ready", flush=True)
    conn, _ = srv.accept()
    with conn:
        handle(conn)
    srv.close()
    os.unlink(path)


if __name__ == "__main__":
    main()

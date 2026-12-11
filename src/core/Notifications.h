/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef NOTIFICATIONS_H
#define NOTIFICATIONS_H


#include <string>

#include "JsonValue.h"


// What a wallet-core notification calls for in the user interface.
enum {
	kRefreshNothing			= 0,
	kRefreshBalances		= 1 << 0,
	kRefreshTransactions	= 1 << 1,
	kRefreshExchanges		= 1 << 2,
	kRefreshBankAccounts	= 1 << 3,
	kRefreshEverything		= 0xff
};

// Which lists a notification may have changed. Progress and log events
// change none; a type this version does not know refreshes everything,
// since a stale balance is worse than a slow one.
int NotificationRefresh(const JsonValue& payload);


// A transaction that has just reached the end of its way, from a
// transaction-state-transition notification.
struct FinishedTransaction {
			std::string			transactionId;
			std::string			type;
				// "withdrawal", "payment", "peer-push-credit", ...
			std::string			state;
				// "done", "failed", "expired" or "aborted"
};

// Whether payload tells that a transaction has just finished (it was in
// another state before). Refreshes and lost coins are left out: they are
// the wallet's own housekeeping.
bool ParseFinishedTransaction(const JsonValue& payload,
	FinishedTransaction& _finished);

// Whether the user wants to hear of it when SkeiWallet is not in front:
// money that arrived, a transfer to the bank that completed, money sent or
// asked for that nobody took, and failures. Not what the user just did
// (payments, money sent) nor what the user cancelled.
bool ShouldAnnounce(const FinishedTransaction& finished);

// "txn:peer-push-credit:ABC" -> "peer-push-credit"
std::string TransactionTypeOfId(const std::string& transactionId);


#endif	// NOTIFICATIONS_H

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "Notifications.h"


struct NotificationRule {
	const char*	type;
	int			refresh;
};


// wallet-core 1.2 and 1.6 (taler-util notifications.ts); anything else
// refreshes everything
static const NotificationRule kRules[] = {
	{ "balance-change", kRefreshBalances | kRefreshTransactions },
	{ "transaction-state-transition",
		kRefreshBalances | kRefreshTransactions },
	{ "exchange-state-transition", kRefreshExchanges | kRefreshBalances },
	{ "bank-account-change", kRefreshBankAccounts },
	{ "user-attention-changed", kRefreshTransactions },
	{ "balance-refresh-info-changed", kRefreshNothing },
	// progress, logging and features SkeiWallet does not show
	{ "task-observability-event", kRefreshNothing },
	{ "request-observability-event", kRefreshNothing },
	{ "request-progress-error", kRefreshNothing },
	{ "request-progress-phase", kRefreshNothing },
	{ "observation-snapshot", kRefreshNothing },
	{ "observation-ended", kRefreshNothing },
	{ "observation-error", kRefreshNothing },
	{ "database-maintenance-progress", kRefreshNothing },
	{ "coin-recovery-progress", kRefreshNothing },
	{ "idle", kRefreshNothing },
	{ "backup-error", kRefreshNothing },
	{ "donau-config-changed", kRefreshNothing },
	{ "fountain-changed", kRefreshNothing },
	{ "contact-added", kRefreshNothing },
	{ "contact-deleted", kRefreshNothing },
	{ "mailbox-message-added", kRefreshNothing },
	{ "mailbox-message-deleted", kRefreshNothing },
};


int
NotificationRefresh(const JsonValue& payload)
{
	std::string type = payload.Get("type").AsString();
	for (size_t i = 0; i < sizeof(kRules) / sizeof(kRules[0]); i++) {
		if (type == kRules[i].type)
			return kRules[i].refresh;
	}
	return kRefreshEverything;
}


bool
ShouldAnnounce(const FinishedTransaction& finished)
{
	const std::string& type = finished.type;
	if (finished.state == "failed")
		return true;
	if (finished.state == "expired")
		return type == "peer-push-debit" || type == "peer-pull-credit";
	if (finished.state == "done") {
		return type == "withdrawal" || type == "peer-push-credit"
			|| type == "peer-pull-credit" || type == "refund"
			|| type == "deposit";
	}
	return false;
}


std::string
TransactionTypeOfId(const std::string& transactionId)
{
	if (transactionId.compare(0, 4, "txn:") != 0)
		return "";
	size_t end = transactionId.find(':', 4);
	if (end == std::string::npos)
		return "";
	return transactionId.substr(4, end - 4);
}


bool
ParseFinishedTransaction(const JsonValue& payload,
	FinishedTransaction& _finished)
{
	if (payload.Get("type").AsString() != "transaction-state-transition")
		return false;

	std::string state = payload.Get("newTxState").Get("major").AsString();
	if (state != "done" && state != "failed" && state != "expired"
		&& state != "aborted") {
		return false;
	}
	// a transition within the same state is no news
	if (payload.Get("oldTxState").Get("major").AsString() == state)
		return false;

	FinishedTransaction finished;
	finished.transactionId = payload.Get("transactionId").AsString();
	finished.type = TransactionTypeOfId(finished.transactionId);
	finished.state = state;
	if (finished.type.empty() || finished.type == "refresh"
		|| finished.type == "denom-loss" || finished.type == "recoup") {
		return false;
	}
	_finished = finished;
	return true;
}

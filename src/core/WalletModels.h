/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WALLET_MODELS_H
#define WALLET_MODELS_H


#include <string>
#include <vector>

#include "Amount.h"
#include "CoreDefs.h"
#include "JsonValue.h"


// Plain data extracted from wallet-core results, so that the user
// interface does not depend on JSON field names.

struct Balance {
			std::string			currency;
			std::string			scopeType;
				// "global", "exchange", "auditor", ...
			std::string			scopeUrl;
				// exchange or auditor URL for scoped balances
			Amount				available;
			Amount				pendingIncoming;
			Amount				pendingOutgoing;
			std::vector<std::string> flags;
				// e.g. "incoming-kyc"
};


// What to put in the bank transfer that funds a withdrawal from an
// exchange: the coins are issued once the exchange receives it.
struct BankTransfer {
			std::string			payto;
				// the exchange's account; empty if no transfer is expected
			std::string			receiverName;
			std::string			subject;
				// must be used as it is: it names this wallet's reserve
			std::string			amount;
				// AmountString, in the currency of the account
};


struct TransactionSummary {
								TransactionSummary();

			std::string			transactionId;
				// "txn:<type>:<id>"
			std::string			type;
				// "withdrawal", "payment", "refund", ...
			int64				timestamp;
				// seconds since the epoch, 0 if unknown or "never"
			std::string			stateMajor;
			std::string			stateMinor;
			Amount				amountRaw;
			Amount				amountEffective;
			bool				incoming;
				// money flows into the wallet
			std::string			summary;
				// one line for lists: "merchant – order" or the exchange
			std::string			description;
				// order or purse summary, may be empty
			std::string			merchant;
			std::string			exchangeBaseUrl;
			std::vector<std::string> actions;
				// txActions: "abort", "delete", "suspend", "resume", ...
			std::string			talerUri;
				// money sent to someone: the link for the recipient, once
				// the exchange has it
			std::string			targetPayto;
				// transfer to a bank account: the account
			int64				expiration;
				// money sent to someone: when it comes back if unclaimed;
				// 0 if unknown
			BankTransfer		transfer;
				// withdrawal by bank transfer

			bool				HasAction(const std::string& action) const;
};


struct ExchangeSummary {
			std::string			baseUrl;
			std::string			currency;
			std::string			tosStatus;
				// "pending", "proposed", "accepted", "missing-tos"
			std::string			entryStatus;
				// "preset", "ephemeral", "used"
			std::string			updateStatus;
				// "ready", "unavailable-update", "initial-update", ...
};


bool ParseBalances(const JsonValue& result, std::vector<Balance>& _balances);
bool ParseTransactions(const JsonValue& result,
	std::vector<TransactionSummary>& _transactions);
bool ParseTransaction(const JsonValue& transaction,
	TransactionSummary& _summary);
bool ParseExchanges(const JsonValue& result,
	std::vector<ExchangeSummary>& _exchanges);

bool IsIncomingTransactionType(const std::string& type);


#endif	// WALLET_MODELS_H

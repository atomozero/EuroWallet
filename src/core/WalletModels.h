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


// What to put in a bank transfer to an exchange: the one that funds a
// withdrawal (the coins are issued once the exchange receives it), or the
// small one that proves a bank account belongs to the user (KYC auth).
struct BankTransfer {
			std::string			payto;
				// the exchange's account; empty if no transfer is expected
			std::string			receiverName;
			std::string			subject;
				// must be used as it is: it names this wallet's reserve or
				// account key
			std::string			amount;
				// AmountString, in the currency of the account
			std::string			debitPayto;
				// the account the transfer must come from; empty if any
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
			std::string			kycUrl;
				// identity check: the exchange's page for it
			BankTransfer		kycTransfer;
				// identity check by a small transfer from the user's
				// account ("kyc-auth")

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


// An order waiting for the user to pay it, as the payment dialog shows it.
// wallet-core 1.2.x tells the status in the prepare result and the total
// in the transaction; later versions leave both to getChoicesForPayment.
struct PaymentOffer {
								PaymentOffer();

			std::string			transactionId;
			std::string			stateMajor;
				// "dialog" once the order is claimed from the merchant
			std::string			merchant;
			std::string			summary;
			std::string			status;
				// "payment-possible", "insufficient-balance", ... or empty
				// if unknown
			std::string			price;
				// AmountString asked by the merchant
			std::string			total;
				// AmountString with fees; empty if unknown
			int32				choiceCount;
				// orders with several choices (contract v1); 0 if unknown
};


// What a payment template (taler://pay-template) leaves to the user, from
// checkPayForTemplate. The link's own amount and summary are already
// applied by wallet-core.
struct TemplateOffer {
								TemplateOffer();

			bool				supported;
				// a plain order; carts, paywalls and orders with several
				// choices are not
			std::string			merchant;
			std::string			amount;
				// AmountString fixed by the merchant, empty if askAmount
			std::string			summary;
				// fixed by the merchant, empty if askSummary
			bool				askAmount;
			bool				askSummary;
				// the merchant refuses an order without a summary
			std::string			currency;
				// of the amount to ask for; empty if unknown
			std::string			defaultAmount;
				// AmountString proposed for the amount, may be empty
			std::string			defaultSummary;
};


bool ParseBalances(const JsonValue& result, std::vector<Balance>& _balances);
bool ParseTransactions(const JsonValue& result,
	std::vector<TransactionSummary>& _transactions);
bool ParseTransaction(const JsonValue& transaction,
	TransactionSummary& _summary);
bool ParsePaymentOffer(const JsonValue& transaction,
	const std::string& prepareStatus, const JsonValue& choices,
	PaymentOffer& _offer);
	// choices: the result of getChoicesForPayment, or null
bool ParseTemplateOffer(const JsonValue& result, TemplateOffer& _offer);
bool ParseExchanges(const JsonValue& result,
	std::vector<ExchangeSummary>& _exchanges);

bool IsIncomingTransactionType(const std::string& type);
bool IsIdentityCheckState(const std::string& minor);
	// the exchange needs to know who the customer is (KYC)


#endif	// WALLET_MODELS_H

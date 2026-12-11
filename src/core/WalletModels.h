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
// One of the choices of an order (contract v1): a price, possibly tokens
// to give, possibly tokens to get. Orders without choices have one.
struct PaymentChoice {
								PaymentChoice();

			int32				index;
				// what confirmPay takes as choiceIndex
			std::string			description;
				// the merchant's, may be empty
			std::string			price;
				// AmountString asked by the merchant
			std::string			total;
				// AmountString with fees; empty when it cannot be paid
			std::string			status;
				// "payment-possible", "insufficient-balance", ...
			int32				tokensRequested;
			int32				tokensAvailable;
				// tokens the choice uses (a subscription, a voucher)
			std::vector<std::string> receives;
				// what else comes with it: "2 × Monthly subscription"

			bool				Payable() const;
};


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
			std::vector<PaymentChoice> choices;
				// from getChoicesForPayment, in the contract's order
			int32				defaultChoice;
				// index into choices to propose, -1 if none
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


// A withdrawal started at the bank (taler://withdraw), from
// prepareBankIntegratedWithdrawal.
struct BankWithdrawal {
								BankWithdrawal();

			std::string			transactionId;
			std::string			status;
				// "pending", "selected", "confirmed", "aborted"
			std::string			exchange;
				// proposed by the bank, else the first possible one
			std::vector<std::string> exchanges;
				// the bank lets the user choose among these (base URLs, of
				// the withdrawal's currency); empty if it does not
			std::string			amount;
				// AmountString; the bank's suggestion if askAmount, may be
				// empty
			bool				askAmount;
				// the bank leaves the amount to the wallet
			std::string			currency;
			std::string			minAmount;
			std::string			maxAmount;
				// AmountStrings, empty if the bank sets no limit (or a
				// minimum of 0)
			std::string			wireFee;
};


// A bank account the wallet remembers (listBankAccounts).
struct BankAccount {
			std::string			id;
			std::string			paytoUri;
				// to be used as it is: identity checks are tied to it
			std::string			label;
				// may be empty: wallet-core adds the accounts the user
				// withdrew from without one
			std::string			holder;
				// receiver-name of the payto URI, may be empty
			std::vector<std::string> currencies;
				// empty if unknown
};


// What the history shows: everything, money in or out, or what is not
// finished yet.
enum HistoryFilter {
	kHistoryAll,
	kHistoryIn,
	kHistoryOut,
	kHistoryUnfinished
};

bool MatchesHistoryFilter(const TransactionSummary& transaction,
	HistoryFilter filter);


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
bool ParseBankWithdrawal(const JsonValue& result, BankWithdrawal& _withdrawal);
bool ParseBankAccounts(const JsonValue& result,
	std::vector<BankAccount>& _accounts);
// The accounts a transfer of this currency can go to: IBANs, or accounts
// at one of bankHosts if it is not empty; one per account, labelled ones
// first among duplicates.
std::vector<BankAccount> DepositAccounts(
	const std::vector<BankAccount>& accounts, const std::string& currency,
	const std::vector<std::string>& bankHosts);
// The amount to pass to checkDeposit for the most that can be transferred
// (getMaxDepositAmount); empty if unknown.
std::string MaxDepositAmount(const JsonValue& result);
bool ParseExchanges(const JsonValue& result,
	std::vector<ExchangeSummary>& _exchanges);

bool IsIncomingTransactionType(const std::string& type);
bool IsIdentityCheckState(const std::string& minor);
	// the exchange needs to know who the customer is (KYC)


#endif	// WALLET_MODELS_H

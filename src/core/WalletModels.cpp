/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WalletModels.h"

#include "Payto.h"


static Amount
ParseAmountField(const JsonValue& value)
{
	// stays zero without a currency when the field is missing or malformed
	Amount amount;
	Amount::Parse(value.AsString(), amount);
	return amount;
}


TransactionSummary::TransactionSummary()
	:
	timestamp(0),
	incoming(false),
	expiration(0)
{
}


bool
IsIncomingTransactionType(const std::string& type)
{
	return type == "withdrawal" || type == "internal-withdrawal"
		|| type == "refund" || type == "peer-push-credit"
		|| type == "peer-pull-credit" || type == "recoup";
}


bool
ParseBalances(const JsonValue& result, std::vector<Balance>& _balances)
{
	const JsonValue& list = result.Get("balances");
	if (!list.IsArray())
		return false;

	_balances.clear();
	for (size_t i = 0; i < list.Size(); i++) {
		const JsonValue& entry = list.At(i);
		const JsonValue& scope = entry.Get("scopeInfo");

		Balance balance;
		balance.available = ParseAmountField(entry.Get("available"));
		balance.pendingIncoming = ParseAmountField(entry.Get("pendingIncoming"));
		balance.pendingOutgoing = ParseAmountField(entry.Get("pendingOutgoing"));
		balance.currency = scope.Get("currency").AsString();
		if (balance.currency.empty())
			balance.currency = balance.available.Currency();
		balance.scopeType = scope.Get("type").AsString();
		balance.scopeUrl = scope.Get("url").AsString();

		const JsonValue& flags = entry.Get("flags");
		for (size_t j = 0; j < flags.Size(); j++)
			balance.flags.push_back(flags.At(j).AsString());

		_balances.push_back(balance);
	}
	return true;
}


bool
ParseTransaction(const JsonValue& transaction, TransactionSummary& _summary)
{
	if (!transaction.IsObject())
		return false;

	TransactionSummary summary;
	summary.transactionId = transaction.Get("transactionId").AsString();
	summary.type = transaction.Get("type").AsString();
	if (summary.transactionId.empty() || summary.type.empty())
		return false;

	// TalerPreciseTimestamp: {"t_s": <seconds> | "never", "off_us"?: <n>}
	summary.timestamp = transaction.Get("timestamp").Get("t_s").AsInt(0);

	const JsonValue& state = transaction.Get("txState");
	summary.stateMajor = state.Get("major").AsString();
	summary.stateMinor = state.Get("minor").AsString();

	summary.amountRaw = ParseAmountField(transaction.Get("amountRaw"));
	summary.amountEffective = ParseAmountField(transaction.Get("amountEffective"));
	summary.incoming = IsIncomingTransactionType(summary.type);

	const JsonValue& info = transaction.Get("info");
	summary.exchangeBaseUrl = transaction.Get("exchangeBaseUrl").AsString();
	summary.merchant = info.Get("merchant").Get("name").AsString();
	// payments (OrderShortInfo) and peer transactions (PeerInfoShort) both
	// carry it in info.summary
	summary.description = info.Get("summary").AsString();
	summary.talerUri = transaction.Get("talerUri").AsString();
	summary.targetPayto = transaction.Get("targetPaytoUri").AsString();
	summary.expiration = info.Get("expiration").Get("t_s").AsInt(0);
	if (!summary.description.empty()) {
		summary.summary = summary.description;
		if (!summary.merchant.empty())
			summary.summary = summary.merchant + " – " + summary.description;
	} else if (!summary.targetPayto.empty())
		summary.summary = PaytoDisplayName(summary.targetPayto);
	else
		summary.summary = summary.exchangeBaseUrl;

	const JsonValue& actions = transaction.Get("txActions");
	for (size_t i = 0; i < actions.Size(); i++)
		summary.actions.push_back(actions.At(i).AsString());

	_summary = summary;
	return true;
}


bool
TransactionSummary::HasAction(const std::string& action) const
{
	for (size_t i = 0; i < actions.size(); i++) {
		if (actions[i] == action)
			return true;
	}
	return false;
}


bool
ParseTransactions(const JsonValue& result,
	std::vector<TransactionSummary>& _transactions)
{
	const JsonValue& list = result.Get("transactions");
	if (!list.IsArray())
		return false;

	_transactions.clear();
	for (size_t i = 0; i < list.Size(); i++) {
		TransactionSummary summary;
		if (ParseTransaction(list.At(i), summary))
			_transactions.push_back(summary);
	}
	return true;
}


bool
ParseExchanges(const JsonValue& result, std::vector<ExchangeSummary>& _exchanges)
{
	const JsonValue& list = result.Get("exchanges");
	if (!list.IsArray())
		return false;

	_exchanges.clear();
	for (size_t i = 0; i < list.Size(); i++) {
		const JsonValue& entry = list.At(i);
		ExchangeSummary exchange;
		exchange.baseUrl = entry.Get("exchangeBaseUrl").AsString();
		exchange.currency = entry.Get("currency").AsString();
		exchange.tosStatus = entry.Get("tosStatus").AsString();
		exchange.entryStatus = entry.Get("exchangeEntryStatus").AsString();
		exchange.updateStatus = entry.Get("exchangeUpdateStatus").AsString();
		if (!exchange.baseUrl.empty())
			_exchanges.push_back(exchange);
	}
	return true;
}

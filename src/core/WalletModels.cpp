/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WalletModels.h"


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
	incoming(false)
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
	const std::string& exchange = transaction.Get("exchangeBaseUrl").AsString();
	if (!info.Get("summary").AsString().empty()) {
		summary.summary = info.Get("summary").AsString();
		const std::string& merchant = info.Get("merchant").Get("name").AsString();
		if (!merchant.empty())
			summary.summary = merchant + " – " + summary.summary;
	} else if (!exchange.empty())
		summary.summary = exchange;

	_summary = summary;
	return true;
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
		if (!exchange.baseUrl.empty())
			_exchanges.push_back(exchange);
	}
	return true;
}

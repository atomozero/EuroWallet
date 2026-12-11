/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WalletClient.h"

#include <stdio.h>

#include "PosixLocker.h"


WalletResult::WalletResult()
	:
	ok(false),
	errorCode(0)
{
}


WalletClient::WalletClient()
	:
	fTransport(NULL),
	fNextRequestId(1)
{
	pthread_mutex_init(&fLock, NULL);
}


WalletClient::~WalletClient()
{
	Disconnect();
	pthread_mutex_destroy(&fLock);
}


void
WalletClient::SetNotificationHandler(NotificationHandler handler)
{
	fNotificationHandler = handler;
}


void
WalletClient::SetClosedHandler(ClosedHandler handler)
{
	fClosedHandler = handler;
}


bool
WalletClient::Connect(WalletTransport* transport, std::string& _error)
{
	Disconnect();

	if (!transport->Start(this, _error)) {
		delete transport;
		return false;
	}
	fTransport = transport;
	return true;
}


void
WalletClient::Disconnect()
{
	if (fTransport != NULL) {
		fTransport->Stop();
		delete fTransport;
		fTransport = NULL;
	}
	_FailAllPending("disconnected");
}


std::string
WalletClient::Request(const std::string& operation, const JsonValue& arguments,
	ResultHandler handler)
{
	std::string id;
	{
		PosixLocker locker(&fLock);
		char buffer[32];
		snprintf(buffer, sizeof(buffer), "ew-%llu",
			static_cast<unsigned long long>(fNextRequestId++));
		id = buffer;
		fPending[id] = handler;
	}

	JsonValue envelope = JsonValue::MakeObject();
	envelope.Set("id", JsonValue::MakeString(id));
	envelope.Set("operation", JsonValue::MakeString(operation));
	envelope.Set("args", arguments.IsNull() ? JsonValue::MakeObject() : arguments);

	if (fTransport != NULL && fTransport->Send(envelope.Serialize()))
		return id;

	// The request did not go out: fail it right away, unless a concurrent
	// TransportClosed() already did.
	ResultHandler pendingHandler;
	{
		PosixLocker locker(&fLock);
		HandlerMap::iterator found = fPending.find(id);
		if (found != fPending.end()) {
			pendingHandler = found->second;
			fPending.erase(found);
		}
	}
	if (pendingHandler) {
		WalletResult result;
		result.operation = operation;
		result.errorCode = kTransportErrorCode;
		result.errorHint = "wallet-core is not connected";
		pendingHandler(result);
	}
	return std::string();
}


void
WalletClient::TransportMessage(const std::string& json)
{
	JsonValue message;
	if (!JsonValue::Parse(json, message) || !message.IsObject())
		return;

	const std::string& type = message.Get("type").AsString();
	if (type == "notification") {
		if (fNotificationHandler)
			fNotificationHandler(message.Get("payload"));
		return;
	}
	if (type != "response" && type != "error")
		return;

	ResultHandler handler;
	{
		PosixLocker locker(&fLock);
		HandlerMap::iterator found = fPending.find(message.Get("id").AsString());
		if (found == fPending.end())
			return;
		handler = found->second;
		fPending.erase(found);
	}

	WalletResult result;
	result.operation = message.Get("operation").AsString();
	if (type == "response") {
		result.ok = true;
		result.result = message.Get("result");
	} else {
		result.error = message.Get("error");
		result.errorCode = result.error.Get("code").AsInt(0);
		result.errorHint = result.error.Get("hint").AsString();
		if (result.errorHint.empty())
			result.errorHint = result.error.Get("message").AsString();
	}

	if (handler)
		handler(result);
}


void
WalletClient::TransportClosed(const std::string& reason)
{
	_FailAllPending(reason);
	if (fClosedHandler)
		fClosedHandler(reason);
}


void
WalletClient::_FailAllPending(const std::string& reason)
{
	HandlerMap pending;
	{
		PosixLocker locker(&fLock);
		pending.swap(fPending);
	}

	for (HandlerMap::iterator iterator = pending.begin();
			iterator != pending.end(); iterator++) {
		if (!iterator->second)
			continue;
		WalletResult result;
		result.errorCode = kTransportErrorCode;
		result.errorHint = reason;
		iterator->second(result);
	}
}


// #pragma mark - typed helpers


static JsonValue
StringValue(const std::string& text)
{
	return JsonValue::MakeString(text);
}


static JsonValue
ArgumentsWith(const char* key, const std::string& value)
{
	JsonValue arguments = JsonValue::MakeObject();
	arguments.Set(key, StringValue(value));
	return arguments;
}


// {partialContractTerms: {amount, summary, purse_expiration}}, for the
// peer-to-peer operations that create a purse
static JsonValue
PeerContractArguments(const std::string& amount, const std::string& summary,
	int64 expiration)
{
	JsonValue terms = ArgumentsWith("amount", amount);
	terms.Set("summary", StringValue(summary));
	JsonValue timestamp = JsonValue::MakeObject();
	timestamp.Set("t_s", JsonValue::MakeNumber(expiration));
	terms.Set("purse_expiration", timestamp);
	JsonValue arguments = JsonValue::MakeObject();
	arguments.Set("partialContractTerms", terms);
	return arguments;
}


static JsonValue
InitArguments(bool allowHttp)
{
	JsonValue features = JsonValue::MakeObject();
	features.Set("allowHttp", JsonValue::MakeBool(allowHttp));
	JsonValue config = JsonValue::MakeObject();
	config.Set("features", features);
	JsonValue arguments = JsonValue::MakeObject();
	arguments.Set("config", config);
	return arguments;
}


void
WalletClient::InitWallet(bool allowHttp, ResultHandler handler)
{
	Request("initWallet", InitArguments(allowHttp), handler);
}


void
WalletClient::InitEmbeddedWallet(const std::string& databasePath, bool allowHttp,
	ResultHandler handler)
{
	// taler-wallet-embedded (wallet-qjs.ts) handles "init" itself: its
	// arguments go to createNativeWalletHost2(), then "config" is passed on
	// to initWallet.
	JsonValue arguments = InitArguments(allowHttp);
	arguments.Set("persistentStoragePath", StringValue(databasePath));
	Request("init", arguments, handler);
}


void
WalletClient::Shutdown(ResultHandler handler)
{
	Request("shutdown", JsonValue::MakeObject(), handler);
}


void
WalletClient::GetVersion(ResultHandler handler)
{
	Request("getVersion", JsonValue::MakeObject(), handler);
}


void
WalletClient::GetBalances(ResultHandler handler)
{
	Request("getBalances", JsonValue::MakeObject(), handler);
}


void
WalletClient::GetTransactions(int32 limit, ResultHandler handler)
{
	JsonValue arguments = JsonValue::MakeObject();
	if (limit != 0)
		arguments.Set("limit", JsonValue::MakeNumber(static_cast<int64>(limit)));
	Request("getTransactionsV2", arguments, handler);
}


void
WalletClient::GetAllTransactions(ResultHandler handler,
	bool includeRefreshes)
{
	JsonValue arguments = JsonValue::MakeObject();
	if (includeRefreshes)
		arguments.Set("includeRefreshes", JsonValue::MakeBool(true));
	Request("getTransactionsV2", arguments, handler);
}


void
WalletClient::GetTransactionById(const std::string& transactionId,
	ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("transactionId", transactionId);
	arguments.Set("includeContractTerms", JsonValue::MakeBool(true));
	Request("getTransactionById", arguments, handler);
}


void
WalletClient::DeleteTransaction(const std::string& transactionId,
	ResultHandler handler)
{
	Request("deleteTransaction", ArgumentsWith("transactionId", transactionId),
		handler);
}


void
WalletClient::AbortTransaction(const std::string& transactionId,
	ResultHandler handler)
{
	Request("abortTransaction", ArgumentsWith("transactionId", transactionId),
		handler);
}


void
WalletClient::ListExchanges(ResultHandler handler)
{
	Request("listExchanges", JsonValue::MakeObject(), handler);
}


void
WalletClient::AddExchange(const std::string& uri, ResultHandler handler)
{
	Request("addExchange", ArgumentsWith("uri", uri), handler);
}


void
WalletClient::AddExchangeUrl(const std::string& exchangeBaseUrl,
	ResultHandler handler)
{
	Request("addExchange", ArgumentsWith("exchangeBaseUrl", exchangeBaseUrl),
		handler);
}


void
WalletClient::DeleteExchange(const std::string& exchangeBaseUrl, bool purge,
	ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("exchangeBaseUrl", exchangeBaseUrl);
	if (purge)
		arguments.Set("purge", JsonValue::MakeBool(true));
	Request("deleteExchange", arguments, handler);
}


void
WalletClient::ExportDbToFile(const std::string& directory,
	const std::string& stem, ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("directory", directory);
	arguments.Set("stem", StringValue(stem));
	Request("exportDbToFile", arguments, handler);
}


void
WalletClient::ImportDbFromFile(const std::string& path, ResultHandler handler)
{
	Request("importDbFromFile", ArgumentsWith("path", path), handler);
}


void
WalletClient::GetExchangeTos(const std::string& exchangeBaseUrl,
	const std::string& language, ResultHandler handler)
{
	JsonValue formats = JsonValue::MakeArray();
	formats.Append(StringValue("text/plain"));
	formats.Append(StringValue("text/markdown"));

	JsonValue arguments = ArgumentsWith("exchangeBaseUrl", exchangeBaseUrl);
	arguments.Set("acceptedFormat", formats);
	if (!language.empty())
		arguments.Set("acceptLanguage", StringValue(language));
	Request("getExchangeTos", arguments, handler);
}


void
WalletClient::SetExchangeTosAccepted(const std::string& exchangeBaseUrl,
	ResultHandler handler)
{
	Request("setExchangeTosAccepted",
		ArgumentsWith("exchangeBaseUrl", exchangeBaseUrl), handler);
}


void
WalletClient::_RequestWithFallback(const std::string& operation,
	const std::string& fallbackOperation, const JsonValue& arguments,
	ResultHandler handler)
{
	Request(operation, arguments,
		[this, fallbackOperation, arguments, handler](const WalletResult& result) {
			if (!result.ok && result.errorCode == kOperationUnknownErrorCode) {
				Request(fallbackOperation, arguments, handler);
				return;
			}
			if (handler)
				handler(result);
		});
}


void
WalletClient::PreparePayForUri(const std::string& talerPayUri,
	ResultHandler handler)
{
	// wallet-core 1.2.x only has the v1 operation. Every v1 result variant
	// also carries "transactionId", which is all the caller relies on.
	_RequestWithFallback("preparePayForUriV2", "preparePayForUri",
		ArgumentsWith("talerPayUri", talerPayUri), handler);
}


void
WalletClient::GetChoicesForPayment(const std::string& transactionId,
	ResultHandler handler)
{
	Request("getChoicesForPayment",
		ArgumentsWith("transactionId", transactionId), handler);
}


void
WalletClient::CheckPayForTemplate(const std::string& talerPayTemplateUri,
	ResultHandler handler)
{
	Request("checkPayForTemplate",
		ArgumentsWith("talerPayTemplateUri", talerPayTemplateUri), handler);
}


void
WalletClient::PreparePayForTemplate(const std::string& talerPayTemplateUri,
	const std::string& amount, const std::string& summary,
	ResultHandler handler)
{
	JsonValue params = JsonValue::MakeObject();
	if (!amount.empty())
		params.Set("amount", StringValue(amount));
	if (!summary.empty())
		params.Set("summary", StringValue(summary));
	JsonValue arguments = ArgumentsWith("talerPayTemplateUri",
		talerPayTemplateUri);
	arguments.Set("templateParams", params);
	// wallet-core 1.2.x only has the v1 operation, whose result also
	// carries "transactionId" (and "status")
	_RequestWithFallback("preparePayForTemplateV2", "preparePayForTemplate",
		arguments, handler);
}


void
WalletClient::PrepareWithdrawExchange(const std::string& talerUri,
	ResultHandler handler)
{
	Request("prepareWithdrawExchange", ArgumentsWith("talerUri", talerUri),
		handler);
}


void
WalletClient::ConfirmPay(const std::string& transactionId, ResultHandler handler)
{
	Request("confirmPay", ArgumentsWith("transactionId", transactionId), handler);
}


void
WalletClient::ConfirmPayChoice(const std::string& transactionId,
	int32 choiceIndex, const std::string& expectedTotal,
	ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("transactionId", transactionId);
	arguments.Set("choiceIndex", JsonValue::MakeNumber((int64)choiceIndex));
	if (!expectedTotal.empty())
		arguments.Set("expectedAmountEffective", StringValue(expectedTotal));
	Request("confirmPay", arguments, handler);
}


void
WalletClient::PrepareBankIntegratedWithdrawal(const std::string& talerWithdrawUri,
	ResultHandler handler)
{
	Request("prepareBankIntegratedWithdrawal",
		ArgumentsWith("talerWithdrawUri", talerWithdrawUri), handler);
}


void
WalletClient::GetWithdrawalDetailsForAmount(
	const std::string& exchangeBaseUrl, const std::string& amount,
	ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("exchangeBaseUrl", exchangeBaseUrl);
	arguments.Set("amount", StringValue(amount));
	Request("getWithdrawalDetailsForAmount", arguments, handler);
}


void
WalletClient::AcceptManualWithdrawal(const std::string& exchangeBaseUrl,
	const std::string& amount, ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("exchangeBaseUrl", exchangeBaseUrl);
	arguments.Set("amount", StringValue(amount));
	Request("acceptManualWithdrawal", arguments, handler);
}


void
WalletClient::ConfirmWithdrawal(const std::string& transactionId,
	const std::string& exchangeBaseUrl, const std::string& amount,
	ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("transactionId", transactionId);
	arguments.Set("exchangeBaseUrl", StringValue(exchangeBaseUrl));
	if (!amount.empty())
		arguments.Set("amount", StringValue(amount));
	Request("confirmWithdrawal", arguments, handler);
}


void
WalletClient::GetMaxDepositAmount(const std::string& currency,
	const std::string& paytoUri, ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("currency", currency);
	if (!paytoUri.empty())
		arguments.Set("depositPaytoUri", StringValue(paytoUri));
	Request("getMaxDepositAmount", arguments, handler);
}


void
WalletClient::GetMaxPeerPushDebitAmount(const std::string& currency,
	ResultHandler handler)
{
	Request("getMaxPeerPushDebitAmount", ArgumentsWith("currency", currency),
		handler);
}


void
WalletClient::ListBankAccounts(ResultHandler handler)
{
	// all of them: with a currency, wallet-core leaves out the accounts
	// whose currencies it does not know
	Request("listBankAccounts", JsonValue::MakeObject(), handler);
}


void
WalletClient::AddBankAccount(const std::string& paytoUri,
	const std::string& label, const std::string& currency,
	const std::string& replaceId, ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("paytoUri", paytoUri);
	arguments.Set("label", StringValue(label));
	if (!currency.empty()) {
		JsonValue currencies = JsonValue::MakeArray();
		currencies.Append(StringValue(currency));
		arguments.Set("currencies", currencies);
	}
	if (!replaceId.empty())
		arguments.Set("replaceBankAccountId", StringValue(replaceId));
	Request("addBankAccount", arguments, handler);
}


void
WalletClient::ForgetBankAccount(const std::string& id, ResultHandler handler)
{
	Request("forgetBankAccount", ArgumentsWith("bankAccountId", id), handler);
}


void
WalletClient::CheckPeerPushDebit(const std::string& amount, ResultHandler handler)
{
	// wallet-cores before 0.14 know only the first version
	_RequestWithFallback("checkPeerPushDebitV2", "checkPeerPushDebit",
		ArgumentsWith("amount", amount), handler);
}


void
WalletClient::InitiatePeerPushDebit(const std::string& amount,
	const std::string& summary, int64 expiration, ResultHandler handler)
{
	Request("initiatePeerPushDebit",
		PeerContractArguments(amount, summary, expiration), handler);
}


void
WalletClient::CheckPeerPullCredit(const std::string& amount,
	const std::string& scopeType, const std::string& scopeUrl,
	ResultHandler handler)
{
	// wallet-core does not pick an exchange for incoming money by itself
	JsonValue arguments = ArgumentsWith("amount", amount);
	if (!scopeType.empty()) {
		JsonValue scope = ArgumentsWith("type", scopeType);
		std::string currency = amount.substr(0, amount.find(':'));
		scope.Set("currency", StringValue(currency));
		if (!scopeUrl.empty())
			scope.Set("url", StringValue(scopeUrl));
		arguments.Set("restrictScope", scope);
	}
	Request("checkPeerPullCredit", arguments, handler);
}


void
WalletClient::InitiatePeerPullCredit(const std::string& amount,
	const std::string& summary, int64 expiration,
	const std::string& exchangeBaseUrl, ResultHandler handler)
{
	JsonValue arguments = PeerContractArguments(amount, summary, expiration);
	if (!exchangeBaseUrl.empty())
		arguments.Set("exchangeBaseUrl", StringValue(exchangeBaseUrl));
	Request("initiatePeerPullCredit", arguments, handler);
}


void
WalletClient::PreparePeerPullDebit(const std::string& talerUri,
	ResultHandler handler)
{
	Request("preparePeerPullDebit", ArgumentsWith("talerUri", talerUri),
		handler);
}


void
WalletClient::ConfirmPeerPullDebit(const std::string& transactionId,
	ResultHandler handler)
{
	Request("confirmPeerPullDebit",
		ArgumentsWith("transactionId", transactionId), handler);
}


void
WalletClient::GetDepositWireTypes(const std::string& currency,
	ResultHandler handler)
{
	Request("getDepositWireTypes", ArgumentsWith("currency", currency),
		handler);
}


void
WalletClient::CheckDeposit(const std::string& paytoUri,
	const std::string& amount, ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("depositPaytoUri", paytoUri);
	arguments.Set("amount", StringValue(amount));
	Request("checkDeposit", arguments, handler);
}


void
WalletClient::CreateDepositGroup(const std::string& paytoUri,
	const std::string& amount, ResultHandler handler)
{
	JsonValue arguments = ArgumentsWith("depositPaytoUri", paytoUri);
	arguments.Set("amount", StringValue(amount));
	Request("createDepositGroup", arguments, handler);
}


void
WalletClient::PreparePeerPushCredit(const std::string& talerUri,
	ResultHandler handler)
{
	Request("preparePeerPushCredit", ArgumentsWith("talerUri", talerUri), handler);
}


void
WalletClient::ConfirmPeerPushCredit(const std::string& transactionId,
	ResultHandler handler)
{
	Request("confirmPeerPushCredit", ArgumentsWith("transactionId", transactionId),
		handler);
}


void
WalletClient::StartRefundQuery(const std::string& transactionId,
	ResultHandler handler)
{
	Request("startRefundQuery", ArgumentsWith("transactionId", transactionId),
		handler);
}


void
WalletClient::StartRefundQueryForUri(const std::string& talerRefundUri,
	ResultHandler handler)
{
	Request("startRefundQueryForUri",
		ArgumentsWith("talerRefundUri", talerRefundUri), handler);
}

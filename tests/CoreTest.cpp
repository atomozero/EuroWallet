/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


// Unit tests for the portable core: "make test" on Haiku, RenkuOS or Linux.


#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "Amount.h"
#include "HistoryCsv.h"
#include "JsonValue.h"
#include "MarkdownText.h"
#include "Notifications.h"
#include "Payto.h"
#include "Spending.h"
#include "TalerUri.h"
#include "WalletClient.h"
#include "WalletFiles.h"
#include "WalletModels.h"
#include "WalletSocketCodec.h"


static int32 sFailures = 0;
static int32 sChecks = 0;


#define CHECK(condition) \
	do { \
		sChecks++; \
		if (!(condition)) { \
			sFailures++; \
			fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
		} \
	} while (false)

#define CHECK_EQUAL(actual, expected) \
	do { \
		sChecks++; \
		std::string actualText = (actual); \
		std::string expectedText = (expected); \
		if (actualText != expectedText) { \
			sFailures++; \
			fprintf(stderr, "FAIL %s:%d: '%s' != '%s'\n", __FILE__, __LINE__, \
				actualText.c_str(), expectedText.c_str()); \
		} \
	} while (false)


// Transport double: records the requests and lets the test inject replies.
class FakeTransport : public WalletTransport {
public:
								FakeTransport()
									:
									sink(NULL)
								{
								}

	virtual	bool				Start(TransportSink* newSink, std::string& /*_error*/)
								{
									sink = newSink;
									return true;
								}

	virtual	bool				Send(const std::string& json)
								{
									sent.push_back(json);
									return true;
								}

	virtual	void				Stop() {}

			std::vector<std::string> sent;
			TransportSink*		sink;
};


static void
TestAmount()
{
	Amount amount;
	CHECK(Amount::Parse("EUR:1.50", amount));
	CHECK_EQUAL(amount.Currency(), "EUR");
	CHECK(amount.Value() == 1 && amount.Fraction() == 50000000);
	CHECK_EQUAL(amount.ToString(), "EUR:1.5");
	CHECK_EQUAL(amount.FormatNumber(2, ','), "1,50");

	CHECK(Amount::Parse("EUR:0.00000001", amount));
	CHECK(amount.Fraction() == 1);
	CHECK_EQUAL(amount.FormatNumber(2), "0.00000001");

	CHECK(Amount::Parse("KUDOS:10", amount));
	CHECK_EQUAL(amount.ToString(), "KUDOS:10");
	CHECK_EQUAL(amount.FormatNumber(2), "10.00");

	CHECK(!Amount::Parse("EUR:", amount));
	CHECK(!Amount::Parse("EUR:1.", amount));
	CHECK(!Amount::Parse("EUR:1.123456789", amount));
	CHECK(!Amount::Parse(":1", amount));
	CHECK(!Amount::Parse("EUR1.0", amount));
	CHECK(!Amount::Parse("EUR:-1", amount));
	CHECK(!Amount::Parse("EUR:1e3", amount));
	CHECK(!Amount::Parse("EUR:4503599627370497", amount));

	Amount first;
	Amount second;
	Amount result;
	Amount::Parse("EUR:0.7", first);
	Amount::Parse("EUR:0.6", second);
	CHECK(Amount::Add(first, second, result));
	CHECK_EQUAL(result.ToString(), "EUR:1.3");
	CHECK(Amount::Subtract(first, second, result));
	CHECK_EQUAL(result.ToString(), "EUR:0.1");
	CHECK(!Amount::Subtract(second, first, result));

	Amount::Parse("EUR:1.2", first);
	Amount::Parse("EUR:0.3", second);
	CHECK(Amount::Subtract(first, second, result));
	CHECK_EQUAL(result.ToString(), "EUR:0.9");
	CHECK(Amount::Compare(first, second) > 0);

	Amount swiss;
	Amount::Parse("CHF:1", swiss);
	CHECK(!Amount::Add(first, swiss, result));
}


static bool
Normalized(const char* text, const char* decimal, const char* group,
	const char* expected)
{
	std::string number;
	if (!NormalizeAmountInput(text, decimal, group, number))
		return expected == NULL;
	return expected != NULL && number == expected;
}


static void
TestAmountInput()
{
	// English: "," groups digits
	CHECK(Normalized("20", ".", ",", "20"));
	CHECK(Normalized("  20 ", ".", ",", "20"));
	CHECK(Normalized("1,234.5", ".", ",", "1234.5"));
	CHECK(Normalized("1,234,567", ".", ",", "1234567"));
	CHECK(Normalized(".5", ".", ",", "0.5"));
	CHECK(Normalized("5.", ".", ",", "5"));
	CHECK(Normalized("1 000", ".", ",", "1000"));
	CHECK(Normalized("12,5", ".", ",", NULL));
		// a decimal comma, not 125
	CHECK(Normalized("1,23", ".", ",", NULL));
	CHECK(Normalized(",123", ".", ",", NULL));
	CHECK(Normalized("1234,567", ".", ",", NULL));
	CHECK(Normalized("1.2.3", ".", ",", NULL));
	CHECK(Normalized("1.123456789", ".", ",", NULL));
	CHECK(Normalized("1.12345678", ".", ",", "1.12345678"));
	CHECK(Normalized(".", ".", ",", NULL));
	CHECK(Normalized("", ".", ",", NULL));
	CHECK(Normalized("-5", ".", ",", NULL));
	CHECK(Normalized("5 KUDOS", ".", ",", NULL));

	// Italian: "." groups digits
	CHECK(Normalized("12,5", ",", ".", "12.5"));
	CHECK(Normalized("1.500", ",", ".", "1500"));
	CHECK(Normalized("1.234.567,89", ",", ".", "1234567.89"));
	CHECK(Normalized("1.5", ",", ".", NULL));
		// a decimal point, not 15
	CHECK(Normalized("1,5,0", ",", ".", NULL));

	// French: a no-break space groups digits; no grouping at all
	CHECK(Normalized("1\xc2\xa0" "000,5", ",", "\xc2\xa0", "1000.5"));
	CHECK(Normalized("1,5", ",", "", "1.5"));
	CHECK(Normalized("1,5", ",", ",", "1.5"));
}


static void
TestJson()
{
	JsonValue value;
	std::string error;
	CHECK(JsonValue::Parse("{\"a\": [1, -2.5e3, true, null, "
		"\"x\\n\\u00e8\\ud83d\\ude00\"], \"b\": {}}", value, &error));
	CHECK(value.IsObject());
	CHECK(value.Get("a").Size() == 5);
	CHECK(value.Get("a").At(0).AsInt() == 1);
	CHECK_EQUAL(value.Get("a").At(1).NumberText(), "-2.5e3");
	CHECK(value.Get("a").At(2).AsBool());
	CHECK(value.Get("a").At(3).IsNull());
	CHECK_EQUAL(value.Get("a").At(4).AsString(), "x\n\xC3\xA8\xF0\x9F\x98\x80");
	CHECK(value.Get("missing").Get("deeper").IsNull());

	JsonValue object = JsonValue::MakeObject();
	object.Set("s", JsonValue::MakeString("line1\nline2 \"q\""));
	object.Set("n", JsonValue::MakeNumber("12.30"));
	CHECK_EQUAL(object.Serialize(),
		"{\"n\":12.30,\"s\":\"line1\\nline2 \\\"q\\\"\"}");
	CHECK(object.Serialize().find('\n') == std::string::npos);

	CHECK(!JsonValue::Parse("{\"a\":}", value));
	CHECK(!JsonValue::Parse("[1,2", value));
	CHECK(!JsonValue::Parse("{} x", value));
	CHECK(!JsonValue::Parse("\"unterminated", value));
	CHECK(!JsonValue::Parse(std::string(300, '['), value));
}


static void
TestTalerUri()
{
	TalerUri uri = ParseTalerUri("  TALER://Pay/backend.demo.taler.net/order/1/  ");
	CHECK(uri.action == TALER_URI_PAY);
	CHECK_EQUAL(uri.normalized, "taler://pay/backend.demo.taler.net/order/1/");
	CHECK(!uri.insecureHttp);

	uri = ParseTalerUri("taler+http://withdraw/localhost:8082/abc");
	CHECK(uri.action == TALER_URI_WITHDRAW);
	CHECK(uri.insecureHttp);

	CHECK(ParseTalerUri("taler://pay-push/ex.example/abc").action
		== TALER_URI_PAY_PUSH);
	CHECK(ParseTalerUri("taler://pay-template/m.example/t").action
		== TALER_URI_PAY_TEMPLATE);
	CHECK(ParseTalerUri("taler://refund/m.example/o/").action
		== TALER_URI_REFUND);
	CHECK(ParseTalerUri("taler://restore/xyz").action == TALER_URI_UNSUPPORTED);
	CHECK(ParseTalerUri("https://taler.net").action == TALER_URI_INVALID);
	CHECK(ParseTalerUri("taler://").action == TALER_URI_INVALID);
	CHECK(ParseTalerUri("taler://pay").action == TALER_URI_INVALID);
	CHECK_EQUAL(TalerUriActionName(TALER_URI_PAY_PULL), "pay-pull");
}


static void
TestCodec()
{
	CHECK_EQUAL(WalletSocketCodec::EncodeRequest("{\"a\":1}"),
		"%request\n{\"a\":1}\n%end\n");

	// one byte at a time, multi-line JSON, CRLF line endings
	std::string stream = "%hello-from-server\n"
		"%message\r\n"
		"{\"type\":\"response\",\n"
		" \"id\":\"ew-1\"}\n"
		"%end\n"
		"%message\n{\"type\":\"notification\",\"payload\":{}}\n%end\n";

	WalletSocketCodec codec;
	std::vector<WalletSocketCodec::Event> events;
	for (size_t i = 0; i < stream.size(); i++)
		codec.Feed(&stream[i], 1, events);

	CHECK(events.size() == 3);
	CHECK(events[0].type == WalletSocketCodec::kServerHello);
	CHECK(events[1].type == WalletSocketCodec::kMessage);
	CHECK_EQUAL(events[1].payload, "{\"type\":\"response\",\n \"id\":\"ew-1\"}");
	JsonValue parsed;
	CHECK(JsonValue::Parse(events[1].payload, parsed));
	CHECK(events[2].type == WalletSocketCodec::kMessage);

	WalletSocketCodec errorCodec;
	events.clear();
	std::string errorStream = "%error: invalid message\n%message\n";
	errorCodec.Feed(errorStream.data(), errorStream.size(), events);
	CHECK(events.size() == 1);
	CHECK(events[0].type == WalletSocketCodec::kProtocolError);
}


static void
TestClient()
{
	WalletClient client;
	FakeTransport* transport = new FakeTransport;
	std::string error;
	CHECK(client.Connect(transport, error));

	int32 notifications = 0;
	client.SetNotificationHandler([&](const JsonValue&) { notifications++; });

	WalletResult balanceResult;
	WalletResult payResult;
	client.GetBalances([&](const WalletResult& result) { balanceResult = result; });
	client.PreparePayForUri("taler://pay/x/y/",
		[&](const WalletResult& result) { payResult = result; });
	CHECK(transport->sent.size() == 2);

	JsonValue balanceRequest;
	JsonValue payRequest;
	CHECK(JsonValue::Parse(transport->sent[0], balanceRequest));
	CHECK(JsonValue::Parse(transport->sent[1], payRequest));
	CHECK_EQUAL(balanceRequest.Get("operation").AsString(), "getBalances");
	CHECK(balanceRequest.Get("args").IsObject());
	CHECK_EQUAL(payRequest.Get("operation").AsString(), "preparePayForUriV2");
	CHECK_EQUAL(payRequest.Get("args").Get("talerPayUri").AsString(),
		"taler://pay/x/y/");
	std::string balanceId = balanceRequest.Get("id").AsString();
	std::string payId = payRequest.Get("id").AsString();
	CHECK(balanceId != payId);

	client.InitEmbeddedWallet("/boot/home/config/settings/SkeiWallet/wallet.sqlite3",
		false, WalletClient::ResultHandler());
	JsonValue initRequest;
	CHECK(JsonValue::Parse(transport->sent.back(), initRequest));
	CHECK_EQUAL(initRequest.Get("operation").AsString(), "init");
	CHECK_EQUAL(initRequest.Get("args").Get("persistentStoragePath").AsString(),
		"/boot/home/config/settings/SkeiWallet/wallet.sqlite3");
	CHECK(!initRequest.Get("args").Get("config").Get("features")
		.Get("allowHttp").AsBool(true));

	// answers arrive out of order, with a notification in between
	transport->sink->TransportMessage("{\"type\":\"error\",\"id\":\"" + payId
		+ "\",\"operation\":\"preparePayForUriV2\",\"error\":{\"code\":7001,"
		"\"hint\":\"bad uri\"}}");
	transport->sink->TransportMessage("{\"type\":\"notification\",\"payload\":"
		"{\"type\":\"balance-change\"}}");
	transport->sink->TransportMessage("{\"type\":\"response\",\"id\":\""
		+ balanceId + "\",\"operation\":\"getBalances\",\"result\":{"
		"\"balances\":[{\"scopeInfo\":{\"type\":\"exchange\","
		"\"currency\":\"KUDOS\",\"url\":\"https://exchange.demo.taler.net/\"},"
		"\"available\":\"KUDOS:12.5\",\"pendingIncoming\":\"KUDOS:0\","
		"\"pendingOutgoing\":\"KUDOS:0\",\"flags\":[]}],"
		"\"haveProdBalance\":false}}");

	CHECK(!payResult.ok);
	CHECK(payResult.errorCode == 7001);
	CHECK_EQUAL(payResult.errorHint, "bad uri");
	CHECK(balanceResult.ok);
	CHECK(notifications == 1);

	std::vector<Balance> balances;
	CHECK(ParseBalances(balanceResult.result, balances));
	CHECK(balances.size() == 1);
	CHECK_EQUAL(balances[0].currency, "KUDOS");
	CHECK_EQUAL(balances[0].available.FormatNumber(2, ','), "12,50");
	CHECK_EQUAL(balances[0].scopeUrl, "https://exchange.demo.taler.net/");

	// an older wallet-core without preparePayForUriV2: retried with v1
	WalletResult fallbackResult;
	size_t before = transport->sent.size();
	client.PreparePayForUri("taler://pay/x/y/",
		[&](const WalletResult& result) { fallbackResult = result; });
	JsonValue v2Request;
	CHECK(JsonValue::Parse(transport->sent[before], v2Request));
	transport->sink->TransportMessage("{\"type\":\"error\",\"id\":\""
		+ v2Request.Get("id").AsString() + "\",\"error\":{\"code\":7007,"
		"\"hint\":\"unknown operation\"}}");
	CHECK(transport->sent.size() == before + 2);
	JsonValue v1Request;
	CHECK(JsonValue::Parse(transport->sent[before + 1], v1Request));
	CHECK_EQUAL(v1Request.Get("operation").AsString(), "preparePayForUri");
	CHECK_EQUAL(v1Request.Get("args").Get("talerPayUri").AsString(),
		"taler://pay/x/y/");
	transport->sink->TransportMessage("{\"type\":\"response\",\"id\":\""
		+ v1Request.Get("id").AsString() + "\",\"result\":{\"status\":"
		"\"payment-possible\",\"transactionId\":\"txn:payment:P1\"}}");
	CHECK(fallbackResult.ok);
	CHECK_EQUAL(fallbackResult.result.Get("transactionId").AsString(),
		"txn:payment:P1");

	// an answer to an unknown id is ignored
	transport->sink->TransportMessage("{\"type\":\"response\",\"id\":\"nope\"}");

	// pending requests fail when the transport goes away
	WalletResult pendingResult;
	client.GetVersion([&](const WalletResult& result) { pendingResult = result; });
	transport->sink->TransportClosed("gone");
	CHECK(!pendingResult.ok);
	CHECK(pendingResult.errorCode == kTransportErrorCode);
	CHECK_EQUAL(pendingResult.errorHint, "gone");
}


static void
TestBankAccountRequests()
{
	WalletClient client;
	FakeTransport* transport = new FakeTransport;
	std::string error;
	CHECK(client.Connect(transport, error));

	JsonValue request;
	client.AddBankAccount("payto://iban/DE89370400440532013000?receiver-name=A",
		"A", "EUR", "", WalletClient::ResultHandler());
	CHECK(JsonValue::Parse(transport->sent.back(), request));
	CHECK_EQUAL(request.Get("operation").AsString(), "addBankAccount");
	CHECK_EQUAL(request.Get("args").Get("label").AsString(), "A");
	CHECK_EQUAL(request.Get("args").Get("currencies").At(0).AsString(), "EUR");
	CHECK(request.Get("args").Get("replaceBankAccountId").IsNull());

	client.AddBankAccount("payto://iban/DE89370400440532013000?receiver-name=B",
		"B", "EUR", "acct:1", WalletClient::ResultHandler());
	CHECK(JsonValue::Parse(transport->sent.back(), request));
	CHECK_EQUAL(request.Get("args").Get("replaceBankAccountId").AsString(),
		"acct:1");

	client.ListBankAccounts(WalletClient::ResultHandler());
	CHECK(JsonValue::Parse(transport->sent.back(), request));
	CHECK_EQUAL(request.Get("operation").AsString(), "listBankAccounts");
	CHECK(request.Get("args").Get("currency").IsNull());

	client.GetMaxDepositAmount("EUR", "", WalletClient::ResultHandler());
	CHECK(JsonValue::Parse(transport->sent.back(), request));
	CHECK_EQUAL(request.Get("operation").AsString(), "getMaxDepositAmount");
	CHECK(request.Get("args").Get("depositPaytoUri").IsNull());
	client.GetMaxDepositAmount("EUR", "payto://iban/X",
		WalletClient::ResultHandler());
	CHECK(JsonValue::Parse(transport->sent.back(), request));
	CHECK_EQUAL(request.Get("args").Get("depositPaytoUri").AsString(),
		"payto://iban/X");
}


static void
TestBankAccounts()
{
	CHECK_EQUAL(PaytoAccountKey("payto://iban/de89 3704 0044 0532 0130 00"
		"?receiver-name=A"), "iban:DE89370400440532013000");
	CHECK_EQUAL(PaytoAccountKey("payto://iban/COBADEFFXXX/DE89370400440532013000"),
		"iban:DE89370400440532013000");
	CHECK_EQUAL(PaytoAccountKey("payto://x-taler-bank/Bank.Demo.Taler.Net/al%20ice"
		"?receiver-name=A"), "x-taler-bank:bank.demo.taler.net:al ice");
	CHECK_EQUAL(PaytoAccountKey("payto://void/x"), "");
	CHECK_EQUAL(PaytoTalerBankHost("payto://x-taler-bank/bank.demo.taler.net/a"),
		"bank.demo.taler.net");
	CHECK_EQUAL(PaytoTalerBankHost("payto://x-taler-bank/bank.demo.taler.net/"),
		"");
	CHECK_EQUAL(PaytoTalerBankHost("payto://iban/DE89370400440532013000"), "");

	// as the demo answers: the account withdrawn from, added by wallet-core
	// without a label, and the same account added again with another
	// encoding of the name
	JsonValue result;
	CHECK(JsonValue::Parse("{\"accounts\": [{\"bankAccountId\": \"acct:B\", "
		"\"currencies\": [\"KUDOS\"], \"kycCompleted\": false, \"paytoUri\": "
		"\"payto://x-taler-bank/bank.demo.taler.net/alice?receiver-name="
		"Alice%20Doe\"}, {\"bankAccountId\": \"acct:N\", \"currencies\": [], "
		"\"kycCompleted\": false, \"label\": \"Mine\", \"paytoUri\": "
		"\"payto://x-taler-bank/bank.demo.taler.net/alice?receiver-name="
		"Alice+Doe\"}, {\"bankAccountId\": \"acct:I\", \"paytoUri\": "
		"\"payto://iban/DE89370400440532013000?receiver-name=Alice%20Doe\", "
		"\"currencies\": [\"EUR\"]}, {\"bankAccountId\": \"acct:O\", "
		"\"paytoUri\": \"payto://x-taler-bank/other.example/bob\"}, "
		"{\"paytoUri\": \"payto://iban/nothing\"}]}", result));
	std::vector<BankAccount> accounts;
	CHECK(ParseBankAccounts(result, accounts));
	CHECK(accounts.size() == 4);
	CHECK_EQUAL(accounts[0].id, "acct:B");
	CHECK_EQUAL(accounts[0].label, "");
	CHECK_EQUAL(accounts[0].holder, "Alice Doe");
	CHECK(accounts[0].currencies.size() == 1);
	CHECK_EQUAL(accounts[1].label, "Mine");
	CHECK_EQUAL(accounts[1].holder, "Alice Doe");

	std::vector<std::string> demo;
	demo.push_back("bank.demo.taler.net");
	std::vector<BankAccount> usable = DepositAccounts(accounts, "KUDOS", demo);
	CHECK(usable.size() == 1);
	if (usable.size() == 1) {
		// the labelled one of the two
		CHECK_EQUAL(usable[0].id, "acct:N");
	}
	CHECK(DepositAccounts(accounts, "CHF", demo).size() == 1);
		// the one without currencies

	std::vector<std::string> none;
	usable = DepositAccounts(accounts, "EUR", none);
	CHECK(usable.size() == 1);
	if (usable.size() == 1)
		CHECK_EQUAL(usable[0].id, "acct:I");
	CHECK(DepositAccounts(accounts, "CHF", none).empty());

	CHECK(JsonValue::Parse("{\"rawAmount\": \"KUDOS:1\"}", result));
	CHECK(!ParseBankAccounts(result, accounts));

	// wallet-core 1.6, as the demo answers
	CHECK(JsonValue::Parse("{\"available\": {\"instructedAmount\": "
		"\"KUDOS:19\"}, \"material\": {\"effectiveAmount\": \"KUDOS:18\", "
		"\"instructedAmount\": \"KUDOS:18\", \"rawAmount\": \"KUDOS:17.9\"}}",
		result));
	CHECK_EQUAL(MaxDepositAmount(result), "KUDOS:18");
	// wallet-core 1.2
	CHECK(JsonValue::Parse("{\"effectiveAmount\": \"KUDOS:18\", "
		"\"rawAmount\": \"KUDOS:17.5\"}", result));
	CHECK_EQUAL(MaxDepositAmount(result), "KUDOS:17.5");
	CHECK(JsonValue::Parse("{}", result));
	CHECK_EQUAL(MaxDepositAmount(result), "");
}


static TransactionSummary
SpendingTransaction(const char* type, int64 timestamp, const char* major,
	const char* raw, const char* effective, const char* merchant = "")
{
	TransactionSummary transaction;
	transaction.type = type;
	transaction.timestamp = timestamp;
	transaction.stateMajor = major;
	Amount::Parse(raw, transaction.amountRaw);
	Amount::Parse(effective, transaction.amountEffective);
	transaction.incoming = IsIncomingTransactionType(type);
	transaction.merchant = merchant;
	return transaction;
}


static void
TestSpending()
{
	const char* oldZone = getenv("TZ");
	std::string savedZone = oldZone != NULL ? oldZone : "";
	setenv("TZ", "UTC", 1);
	tzset();

	// 2026-03-18 (a Wednesday) 15:30:00 UTC
	const int64 kTime = 1773847800;
	CHECK(SpendingIntervalStart(kTime, kSpendingDay) == 1773792000);
	CHECK(SpendingIntervalStart(kTime, kSpendingWeek) == 1773619200);
		// Monday 16
	CHECK(SpendingIntervalStart(kTime, kSpendingMonth) == 1772323200);
	CHECK(SpendingIntervalStart(kTime, kSpendingYear) == 1767225600);
	CHECK(NextSpendingInterval(1772323200, kSpendingMonth) == 1775001600);
		// April 1
	CHECK(NextSpendingInterval(1767225600, kSpendingYear) == 1798761600);
	CHECK(NextSpendingInterval(1773619200, kSpendingWeek) == 1774224000);
	// a week that starts in December ends in January
	CHECK(SpendingIntervalStart(1767225600, kSpendingWeek) == 1766966400);
	CHECK(NextSpendingInterval(1766966400, kSpendingWeek) == 1767571200);

	const int64 kJanuary = 1767225600;
	const int64 kFebruary = 1769904000;
	const int64 kMarch = 1772323200;
	const int64 kApril = 1775001600;
	std::vector<TransactionSummary> transactions;
	// January: 50 withdrawn with a fee of 0.1, a payment with a fee
	transactions.push_back(SpendingTransaction("withdrawal", kJanuary + 100,
		"done", "KUDOS:50", "KUDOS:49.9"));
	transactions.push_back(SpendingTransaction("payment", kJanuary + 200,
		"done", "KUDOS:10", "KUDOS:10.02", "Libreria"));
	// February: more payments, money sent, a transfer still on its way,
	// a refund, a refresh, a payment that failed, a payment not made
	transactions.push_back(SpendingTransaction("payment", kFebruary + 1,
		"done", "KUDOS:3", "KUDOS:3", "Bar"));
	transactions.push_back(SpendingTransaction("payment", kFebruary + 2,
		"done", "KUDOS:2", "KUDOS:2", "Libreria"));
	transactions.push_back(SpendingTransaction("payment", kFebruary + 3,
		"done", "KUDOS:1", "KUDOS:1", "Edicola"));
	transactions.push_back(SpendingTransaction("payment", kFebruary + 3,
		"done", "KUDOS:0.5", "KUDOS:0.5", ""));
	transactions.push_back(SpendingTransaction("peer-push-debit",
		kFebruary + 4, "done", "KUDOS:5", "KUDOS:5.01"));
	transactions.push_back(SpendingTransaction("peer-pull-debit",
		kFebruary + 5, "done", "KUDOS:1", "KUDOS:1"));
	transactions.push_back(SpendingTransaction("deposit", kFebruary + 6,
		"pending", "KUDOS:8", "KUDOS:8.3"));
	transactions.push_back(SpendingTransaction("refund", kFebruary + 7,
		"done", "KUDOS:2", "KUDOS:1.99", "Libreria"));
	transactions.push_back(SpendingTransaction("refresh", kFebruary + 8,
		"done", "KUDOS:0", "KUDOS:0.03"));
	transactions.push_back(SpendingTransaction("payment", kFebruary + 9,
		"failed", "KUDOS:7", "KUDOS:0", "Museo"));
	transactions.push_back(SpendingTransaction("payment", kFebruary + 10,
		"dialog", "KUDOS:4", "KUDOS:0", "Museo"));
	// waiting for the user, with the amounts wallet-core gives them
	transactions.push_back(SpendingTransaction("peer-pull-debit",
		kFebruary + 10, "dialog", "KUDOS:6", "KUDOS:6"));
	transactions.push_back(SpendingTransaction("payment", kFebruary + 10,
		"dialog", "KUDOS:4", "KUDOS:4.01", "Museo"));
	// money still on its way in, and another currency
	transactions.push_back(SpendingTransaction("withdrawal", kFebruary + 11,
		"pending", "KUDOS:100", "KUDOS:99.8"));
	transactions.push_back(SpendingTransaction("payment", kFebruary + 12,
		"done", "EUR:9", "EUR:9", "Bar"));
	// outside the period
	transactions.push_back(SpendingTransaction("payment", kApril,
		"done", "KUDOS:1", "KUDOS:1", "Bar"));

	CHECK(FirstSpendingTime(transactions, "KUDOS") == kJanuary + 100);
	CHECK(FirstSpendingTime(transactions, "EUR") == kFebruary + 12);
	CHECK(FirstSpendingTime(transactions, "CHF") == 0);

	SpendingReport report;
	CHECK(BuildSpendingReport(transactions, "KUDOS", kJanuary, kApril,
		kSpendingMonth, 2, report));
	CHECK(report.buckets.size() == 3u);
	CHECK(report.count == 11);
	CHECK_EQUAL(report.in.ToString(), "KUDOS:51.89");
	CHECK_EQUAL(report.out.ToString(), "KUDOS:30.86");
	// 0.1 + 0.01 on money in, 0.02 + 0.01 + 0.3 + 0.03 on money out
	CHECK_EQUAL(report.fees.ToString(), "KUDOS:0.47");
	if (report.buckets.size() == 3) {
		CHECK(report.buckets[0].start == kJanuary);
		CHECK(report.buckets[0].end == kFebruary);
		CHECK_EQUAL(report.buckets[0].in.ToString(), "KUDOS:49.9");
		CHECK_EQUAL(report.buckets[0].out.ToString(), "KUDOS:10.02");
		CHECK_EQUAL(report.buckets[0].fees.ToString(), "KUDOS:0.12");
		CHECK_EQUAL(report.buckets[1].in.ToString(), "KUDOS:1.99");
		CHECK_EQUAL(report.buckets[1].out.ToString(), "KUDOS:20.84");
		CHECK(report.buckets[2].start == kMarch);
		CHECK(report.buckets[2].end == kApril);
		CHECK_EQUAL(report.buckets[2].out.ToString(), "KUDOS:0");
	}

	// Libreria 12, bank 8, people 6, Bar 3, then the fees; Edicola and the
	// shop without a name are the other shops, last
	CHECK(report.categories.size() == 6u);
	if (report.categories.size() == 6) {
		CHECK(report.categories[0].kind == kSpendingMerchant);
		CHECK_EQUAL(report.categories[0].name, "Libreria");
		CHECK_EQUAL(report.categories[0].amount.ToString(), "KUDOS:12");
		CHECK(report.categories[0].count == 2);
		CHECK(report.categories[1].kind == kSpendingBank);
		CHECK_EQUAL(report.categories[1].amount.ToString(), "KUDOS:8");
		CHECK(report.categories[2].kind == kSpendingPeople);
		CHECK_EQUAL(report.categories[2].amount.ToString(), "KUDOS:6");
		CHECK(report.categories[2].count == 2);
		CHECK_EQUAL(report.categories[3].name, "Bar");
		CHECK(report.categories[4].kind == kSpendingFees);
		CHECK_EQUAL(report.categories[4].amount.ToString(), "KUDOS:0.36");
		CHECK(report.categories[5].kind == kSpendingOtherMerchants);
		CHECK_EQUAL(report.categories[5].amount.ToString(), "KUDOS:1.5");
		CHECK(report.categories[5].count == 2);
	}
	// by kind: payments, people, bank and fees go out; withdrawals and
	// refunds come in
	CHECK(report.outTypes.size() == 4u);
	if (report.outTypes.size() == 4) {
		CHECK(report.outTypes[0].kind == kSpendingPayments);
		CHECK_EQUAL(report.outTypes[0].amount.ToString(), "KUDOS:16.5");
		CHECK(report.outTypes[0].count == 5);
		CHECK(report.outTypes[1].kind == kSpendingPeople);
		CHECK(report.outTypes[2].kind == kSpendingBank);
		CHECK(report.outTypes[3].kind == kSpendingFees);
		CHECK_EQUAL(report.outTypes[3].amount.ToString(), "KUDOS:0.36");
	}
	CHECK(report.inTypes.size() == 2u);
	if (report.inTypes.size() == 2) {
		CHECK(report.inTypes[0].kind == kSpendingWithdrawn);
		CHECK_EQUAL(report.inTypes[0].amount.ToString(), "KUDOS:49.9");
		CHECK(report.inTypes[1].kind == kSpendingRefunds);
		CHECK_EQUAL(report.inTypes[1].amount.ToString(), "KUDOS:1.99");
		CHECK(report.inTypes[1].count == 1);
	}

	// the categories make up the money out
	Amount sum = Amount::Zero("KUDOS");
	for (size_t i = 0; i < report.categories.size(); i++)
		Amount::Add(sum, report.categories[i].amount, sum);
	CHECK(sum.ToString() == report.out.ToString());

	// a period without transactions
	CHECK(BuildSpendingReport(transactions, "KUDOS", kMarch, kApril,
		kSpendingWeek, 5, report));
	CHECK(report.count == 0);
	CHECK_EQUAL(report.out.ToString(), "KUDOS:0");
	CHECK(report.categories.empty());
	CHECK(report.buckets.size() == 5u);
		// from Sunday March 1: Feb 23 is not included, the weeks start at
		// the period's start

	// money received from people, and coins paid back by the exchange
	std::vector<TransactionSummary> received;
	received.push_back(SpendingTransaction("peer-push-credit", kMarch + 1,
		"done", "KUDOS:5", "KUDOS:4.99"));
	received.push_back(SpendingTransaction("peer-pull-credit", kMarch + 2,
		"done", "KUDOS:2", "KUDOS:2"));
	received.push_back(SpendingTransaction("recoup", kMarch + 3,
		"done", "KUDOS:1", "KUDOS:1"));
	CHECK(BuildSpendingReport(received, "KUDOS", kMarch, kApril,
		kSpendingMonth, 5, report));
	CHECK(report.inTypes.size() == 2u && report.outTypes.empty());
	if (report.inTypes.size() == 2) {
		CHECK(report.inTypes[0].kind == kSpendingReceived);
		CHECK_EQUAL(report.inTypes[0].amount.ToString(), "KUDOS:6.99");
		CHECK(report.inTypes[0].count == 2);
		CHECK(report.inTypes[1].kind == kSpendingRecouped);
	}

	if (oldZone != NULL)
		setenv("TZ", savedZone.c_str(), 1);
	else
		unsetenv("TZ");
	tzset();
}


static void
TestModels()
{
	JsonValue result;
	CHECK(JsonValue::Parse("{\"transactions\":["
		"{\"transactionId\":\"txn:payment:ABC\",\"type\":\"payment\","
		" \"timestamp\":{\"t_s\":1765200000},"
		" \"txState\":{\"major\":\"done\"},"
		" \"amountRaw\":\"EUR:2\",\"amountEffective\":\"EUR:2.01\","
		" \"info\":{\"summary\":\"Caff\\u00e8\",\"merchant\":{\"name\":\"Bar\"}},"
		" \"txActions\":[\"delete\"]},"
		"{\"transactionId\":\"txn:withdrawal:XYZ\",\"type\":\"withdrawal\","
		" \"timestamp\":{\"t_s\":\"never\"},"
		" \"txState\":{\"major\":\"pending\",\"minor\":\"bank-confirm-transfer\"},"
		" \"amountRaw\":\"EUR:10\",\"amountEffective\":\"EUR:9.9\","
		" \"exchangeBaseUrl\":\"https://exchange.example/\"},"
		"{\"type\":\"broken\"}"
		"]}", result));

	std::vector<TransactionSummary> transactions;
	CHECK(ParseTransactions(result, transactions));
	CHECK(transactions.size() == 2);
	CHECK(!transactions[0].incoming);
	CHECK(transactions[0].timestamp == 1765200000);
	CHECK_EQUAL(transactions[0].summary, "Bar – Caff\xC3\xA8");
	CHECK_EQUAL(transactions[0].amountEffective.ToString(), "EUR:2.01");
	CHECK(transactions[1].incoming);
	CHECK(transactions[1].timestamp == 0);
	CHECK_EQUAL(transactions[1].stateMinor, "bank-confirm-transfer");
	CHECK_EQUAL(transactions[1].summary, "https://exchange.example/");
	CHECK_EQUAL(transactions[0].merchant, "Bar");
	CHECK_EQUAL(transactions[0].description, "Caff\xC3\xA8");
	CHECK(transactions[0].HasAction("delete"));
	CHECK(!transactions[0].HasAction("abort"));
	CHECK(transactions[1].description.empty());
	CHECK_EQUAL(transactions[1].exchangeBaseUrl, "https://exchange.example/");

	CHECK(JsonValue::Parse("{\"transactions\":["
		"{\"transactionId\":\"txn:peer-push-debit:P\","
		" \"type\":\"peer-push-debit\",\"txState\":{\"major\":\"pending\"},"
		" \"amountRaw\":\"EUR:5\",\"amountEffective\":\"EUR:5.1\","
		" \"info\":{\"summary\":\"Pizza\",\"expiration\":{\"t_s\":1765900000}},"
		" \"talerUri\":\"taler://pay-push/ex.example/ABC\"},"
		"{\"transactionId\":\"txn:deposit:D\",\"type\":\"deposit\","
		" \"txState\":{\"major\":\"done\"},"
		" \"amountRaw\":\"EUR:20\",\"amountEffective\":\"EUR:20.2\","
		" \"targetPaytoUri\":\"payto://iban/DE89370400440532013000"
		"?receiver-name=Mario\"}"
		"]}", result));
	transactions.clear();
	CHECK(ParseTransactions(result, transactions));
	CHECK(transactions.size() == 2);
	CHECK_EQUAL(transactions[0].talerUri, "taler://pay-push/ex.example/ABC");
	CHECK(transactions[0].expiration == 1765900000);
	CHECK(!transactions[0].incoming);
	CHECK_EQUAL(transactions[1].summary, "DE89 3704 0044 0532 0130 00");

	CHECK(JsonValue::Parse("{\"exchanges\":["
		"{\"exchangeBaseUrl\":\"https://exchange.example/\","
		" \"currency\":\"EUR\",\"tosStatus\":\"accepted\","
		" \"exchangeEntryStatus\":\"used\","
		" \"exchangeUpdateStatus\":\"ready\"},"
		"{\"currency\":\"KUDOS\"}"
		"]}", result));
	std::vector<ExchangeSummary> exchanges;
	CHECK(ParseExchanges(result, exchanges));
	CHECK(exchanges.size() == 1);
	CHECK_EQUAL(exchanges[0].baseUrl, "https://exchange.example/");
	CHECK_EQUAL(exchanges[0].tosStatus, "accepted");
	CHECK_EQUAL(exchanges[0].updateStatus, "ready");
}


static void
TestPayto()
{
	CHECK_EQUAL(NormalizeIban(" de89 3704 0044\t0532 0130 00 "),
		"DE89370400440532013000");
	CHECK(IsValidIban("DE89370400440532013000"));
	CHECK(IsValidIban("IT60X0542811101000000123456"));
	CHECK(!IsValidIban("IT60X0542811101000000123457"));
	CHECK(!IsValidIban("DE8937040044"));
	CHECK(!IsValidIban("de89370400440532013000"));
	CHECK(!IsValidIban("DE89-370400440532013000"));
	CHECK_EQUAL(FormatIban("IT60X0542811101000000123456"),
		"IT60 X054 2811 1010 0000 0123 456");
	CHECK_EQUAL(PercentEncode("Rossi & Figli"), "Rossi%20%26%20Figli");
	CHECK_EQUAL(IbanPayto("DE89370400440532013000", "Anna M\xC3\xBCller"),
		"payto://iban/DE89370400440532013000?receiver-name=Anna%20M%C3%BCller");
	CHECK_EQUAL(TalerBankPayto("bank.demo.taler.net", "ewtest", "Test"),
		"payto://x-taler-bank/bank.demo.taler.net/ewtest?receiver-name=Test");
	CHECK_EQUAL(PaytoDisplayName("payto://iban/BICXXXXX/DE89370400440532013000"),
		"DE89 3704 0044 0532 0130 00");
	CHECK_EQUAL(PaytoDisplayName(
		"payto://x-taler-bank/bank.demo.taler.net/ewtest?receiver-name=T"),
		"ewtest (bank.demo.taler.net)");
	CHECK_EQUAL(PaytoDisplayName("payto://other/x"), "payto://other/x");
}


static void
TestBankTransfer()
{
	CHECK_EQUAL(PercentDecode("Sandcastle+Exchange%20Inc%3A%zz"),
		"Sandcastle Exchange Inc:%zz");
	const char* uri = "payto://x-taler-bank/sandcastle/exchange"
		"?receiver-name=Sandcastle%20Exchange%20Inc&amount=KUDOS%3A5"
		"&message=Taler%20ABGEQ0CN";
	CHECK_EQUAL(PaytoParameter(uri, "message"), "Taler ABGEQ0CN");
	CHECK_EQUAL(PaytoParameter(uri, "amount"), "KUDOS:5");
	CHECK_EQUAL(PaytoParameter(uri, "receiver"), "");
	CHECK_EQUAL(PaytoParameter("payto://iban/X", "message"), "");
	CHECK_EQUAL(PaytoAccount(uri), "exchange");
	CHECK_EQUAL(PaytoAccount("payto://iban/BICXXXXX/DE89370400440532013000"
		"?receiver-name=A"), "DE89370400440532013000");

	// wallet-core 1.6: the subject is in the transfer options
	JsonValue transaction;
	CHECK(JsonValue::Parse("{\"transactionId\":\"txn:withdrawal:M\","
		" \"type\":\"withdrawal\","
		" \"txState\":{\"major\":\"pending\","
		"  \"minor\":\"exchange-wait-reserve\"},"
		" \"amountRaw\":\"KUDOS:5\",\"amountEffective\":\"KUDOS:5\","
		" \"withdrawalDetails\":{\"type\":\"manual-transfer\","
		"  \"reservePub\":\"ABGEQ0CN\","
		"  \"exchangePaytoUris\":[\"payto://x-taler-bank/sandcastle/exchange"
		"?receiver-name=Old&message=Taler%20ABGEQ0CN\"],"
		"  \"exchangeCreditAccountDetails\":["
		"   {\"status\":\"error\",\"paytoUri\":\"payto://iban/BAD\"},"
		"   {\"status\":\"ok\",\"priority\":0,"
		"    \"paytoUri\":\"payto://x-taler-bank/sandcastle/exchange"
		"?receiver-name=Sandcastle+Exchange+Inc\","
		"    \"transferAmount\":\"KUDOS:5\","
		"    \"transferOptions\":[{\"type\":\"payto\","
		"     \"paytoUri\":\"payto://x-taler-bank/sandcastle/exchange"
		"?receiver-name=Sandcastle%20Exchange%20Inc&amount=KUDOS%3A5"
		"&message=Taler%20ABGEQ0CN\",\"qrCodes\":[]}]}]}}", transaction));
	TransactionSummary summary;
	CHECK(ParseTransaction(transaction, summary));
	CHECK_EQUAL(PaytoAccount(summary.transfer.payto), "exchange");
	CHECK_EQUAL(summary.transfer.receiverName, "Sandcastle Exchange Inc");
	CHECK_EQUAL(summary.transfer.subject, "Taler ABGEQ0CN");
	CHECK_EQUAL(summary.transfer.amount, "KUDOS:5");

	// wallet-core 1.2: only exchangePaytoUris
	CHECK(JsonValue::Parse("{\"transactionId\":\"txn:withdrawal:N\","
		" \"type\":\"withdrawal\",\"amountRaw\":\"EUR:20\","
		" \"withdrawalDetails\":{\"type\":\"manual-transfer\","
		"  \"reservePub\":\"RESERVE\","
		"  \"exchangePaytoUris\":[\"payto://iban/DE89370400440532013000"
		"?receiver-name=Exchange%20AG\"]}}", transaction));
	CHECK(ParseTransaction(transaction, summary));
	CHECK_EQUAL(PaytoAccount(summary.transfer.payto),
		"DE89370400440532013000");
	CHECK_EQUAL(summary.transfer.receiverName, "Exchange AG");
	CHECK_EQUAL(summary.transfer.subject, "RESERVE");
	CHECK_EQUAL(summary.transfer.amount, "EUR:20");

	// a withdrawal started at the bank needs no transfer from the user
	CHECK(JsonValue::Parse("{\"transactionId\":\"txn:withdrawal:B\","
		" \"type\":\"withdrawal\",\"withdrawalDetails\":"
		" {\"type\":\"taler-bank-integration-api\"}}", transaction));
	CHECK(ParseTransaction(transaction, summary));
	CHECK(summary.transfer.payto.empty());
}


static void
TestPaymentOffer()
{
	// wallet-core 1.6 (shapes captured from the GNU Taler demo): the total
	// is 0 until a choice is made, the status is in the choices
	JsonValue transaction;
	CHECK(JsonValue::Parse("{\"type\": \"payment\", \"transactionId\": "
		"\"txn:payment:A\", \"amountRaw\": \"KUDOS:4\", \"amountEffective\": "
		"\"KUDOS:0\", \"txState\": {\"major\": \"dialog\", \"minor\": "
		"\"proposed\"}, \"info\": {\"merchant\": {\"name\": \"Demo Sandbox "
		"merchant\"}, \"summary\": \"Test order\"}}", transaction));

	PaymentOffer offer;
	CHECK(ParsePaymentOffer(transaction, "", JsonValue(), offer));
	CHECK_EQUAL(offer.transactionId, "txn:payment:A");
	CHECK_EQUAL(offer.stateMajor, "dialog");
	CHECK_EQUAL(offer.merchant, "Demo Sandbox merchant");
	CHECK_EQUAL(offer.summary, "Test order");
	CHECK_EQUAL(offer.price, "KUDOS:4");
	CHECK_EQUAL(offer.status, "");
	CHECK_EQUAL(offer.total, "");
	CHECK(offer.choiceCount == 0);

	JsonValue choices;
	CHECK(JsonValue::Parse("{\"automaticExecution\": false, \"choices\": "
		"[{\"amountRaw\": \"KUDOS:4\", \"amountEffective\": \"KUDOS:4.01\", "
		"\"status\": \"payment-possible\"}]}", choices));
	CHECK(ParsePaymentOffer(transaction, "", choices, offer));
	CHECK_EQUAL(offer.status, "payment-possible");
	CHECK_EQUAL(offer.price, "KUDOS:4");
	CHECK_EQUAL(offer.total, "KUDOS:4.01");
	CHECK(offer.choiceCount == 1);

	CHECK(JsonValue::Parse("{\"choices\": [{\"amountRaw\": \"KUDOS:400\", "
		"\"status\": \"insufficient-balance\", \"balanceDetails\": "
		"{\"amountRequested\": \"KUDOS:400\"}}]}", choices));
	CHECK(ParsePaymentOffer(transaction, "", choices, offer));
	CHECK_EQUAL(offer.status, "insufficient-balance");
	CHECK_EQUAL(offer.price, "KUDOS:400");
	CHECK_EQUAL(offer.total, "");

	// orders with several choices: the dialog must not pick one silently
	CHECK(JsonValue::Parse("{\"choices\": [{\"amountRaw\": \"KUDOS:4\", "
		"\"amountEffective\": \"KUDOS:4\", \"status\": \"payment-possible\"}, "
		"{\"amountRaw\": \"KUDOS:3\", \"amountEffective\": \"KUDOS:3\", "
		"\"status\": \"payment-possible\"}]}", choices));
	CHECK(ParsePaymentOffer(transaction, "", choices, offer));
	CHECK(offer.choiceCount == 2);

	// each choice with what the contract says about it, as the demo
	// merchant sends a v1 order
	CHECK(JsonValue::Parse("{\"automaticExecution\": false, "
		"\"defaultChoiceIndex\": 1, \"choices\": ["
		"{\"amountRaw\": \"KUDOS:2\", \"amountEffective\": \"KUDOS:2.01\", "
		"\"status\": \"payment-possible\", \"tokenDetails\": "
		"{\"tokensRequested\": 0, \"tokensAvailable\": 0}}, "
		"{\"amountRaw\": \"KUDOS:30\", \"amountEffective\": \"KUDOS:30.1\", "
		"\"status\": \"payment-possible\"}, "
		"{\"amountRaw\": \"KUDOS:0\", \"status\": \"insufficient-balance\", "
		"\"tokenDetails\": {\"tokensRequested\": 1, \"tokensAvailable\": 0}}], "
		"\"contractTerms\": {\"token_families\": {\"month\": {\"name\": "
		"\"Monthly pass\"}}, \"choices\": ["
		"{\"amount\": \"KUDOS:2\", \"description\": \"One coffee\", "
		"\"inputs\": [], \"outputs\": []}, "
		"{\"amount\": \"KUDOS:30\", \"description\": \"A month\", "
		"\"inputs\": [], \"outputs\": [{\"type\": \"token\", "
		"\"token_family_slug\": \"month\", \"count\": 1}, {\"type\": "
		"\"token\", \"token_family_slug\": \"cup\", \"count\": 3}]}, "
		"{\"amount\": \"KUDOS:0\", \"inputs\": [{\"type\": \"token\", "
		"\"token_family_slug\": \"month\"}], \"outputs\": []}]}}",
		choices));
	CHECK(ParsePaymentOffer(transaction, "", choices, offer));
	CHECK(offer.choices.size() == 3u && offer.defaultChoice == 1);
	if (offer.choices.size() == 3) {
		CHECK(offer.choices[0].index == 0);
		CHECK_EQUAL(offer.choices[0].description, "One coffee");
		CHECK_EQUAL(offer.choices[0].total, "KUDOS:2.01");
		CHECK(offer.choices[0].Payable());
		CHECK_EQUAL(offer.choices[1].price, "KUDOS:30");
		CHECK(offer.choices[1].receives.size() == 2u);
		if (offer.choices[1].receives.size() == 2) {
			CHECK_EQUAL(offer.choices[1].receives[0], "Monthly pass");
			CHECK_EQUAL(offer.choices[1].receives[1], "3 × cup");
		}
		CHECK(!offer.choices[2].Payable());
		CHECK(offer.choices[2].tokensRequested == 1
			&& offer.choices[2].tokensAvailable == 0);
		CHECK_EQUAL(offer.choices[2].description, "");
	}

	// wallet-core 1.2.x: status from the prepare result, total in the
	// transaction
	CHECK(JsonValue::Parse("{\"type\": \"payment\", \"transactionId\": "
		"\"txn:payment:B\", \"amountRaw\": \"KUDOS:4\", \"amountEffective\": "
		"\"KUDOS:4.02\", \"txState\": {\"major\": \"dialog\"}}", transaction));
	CHECK(ParsePaymentOffer(transaction, "payment-possible", JsonValue(),
		offer));
	CHECK_EQUAL(offer.status, "payment-possible");
	CHECK_EQUAL(offer.total, "KUDOS:4.02");

	// a free order really costs nothing
	CHECK(JsonValue::Parse("{\"transactionId\": \"txn:payment:C\", "
		"\"amountRaw\": \"KUDOS:0\", \"amountEffective\": \"KUDOS:0\"}",
		transaction));
	CHECK(ParsePaymentOffer(transaction, "", JsonValue(), offer));
	CHECK_EQUAL(offer.total, "KUDOS:0");

	CHECK(JsonValue::Parse("{\"amountRaw\": \"KUDOS:1\"}", transaction));
	CHECK(!ParsePaymentOffer(transaction, "", JsonValue(), offer));
}


static void
TestBankWithdrawal()
{
	// the bank fixed the amount and proposes an exchange
	JsonValue result;
	CHECK(JsonValue::Parse("{\"transactionId\": \"txn:withdrawal:A\", "
		"\"info\": {\"status\": \"pending\", \"currency\": \"KUDOS\", "
		"\"amount\": \"KUDOS:20\", \"editableAmount\": false, "
		"\"maxAmount\": \"KUDOS:100\", \"wireFee\": \"KUDOS:0\", "
		"\"defaultExchangeBaseUrl\": \"https://exchange.demo.taler.net/\", "
		"\"editableExchange\": false, \"possibleExchanges\": []}}", result));
	BankWithdrawal withdrawal;
	CHECK(ParseBankWithdrawal(result, withdrawal));
	CHECK_EQUAL(withdrawal.transactionId, "txn:withdrawal:A");
	CHECK_EQUAL(withdrawal.status, "pending");
	CHECK_EQUAL(withdrawal.exchange, "https://exchange.demo.taler.net/");
	CHECK_EQUAL(withdrawal.amount, "KUDOS:20");
	CHECK(!withdrawal.askAmount);
	CHECK_EQUAL(withdrawal.currency, "KUDOS");
	CHECK_EQUAL(withdrawal.minAmount, "");
	CHECK_EQUAL(withdrawal.maxAmount, "KUDOS:100");
	CHECK_EQUAL(withdrawal.wireFee, "KUDOS:0");

	// the wallet chooses the amount; the exchange comes from the list
	CHECK(JsonValue::Parse("{\"transactionId\": \"txn:withdrawal:B\", "
		"\"info\": {\"status\": \"pending\", \"currency\": \"KUDOS\", "
		"\"editableAmount\": true, \"minAmount\": \"KUDOS:1\", "
		"\"editableExchange\": true, \"possibleExchanges\": "
		"[{\"exchangeBaseUrl\": \"https://exchange.example/\"}]}}", result));
	CHECK(ParseBankWithdrawal(result, withdrawal));
	CHECK(withdrawal.askAmount);
	CHECK_EQUAL(withdrawal.amount, "");
	CHECK_EQUAL(withdrawal.exchange, "https://exchange.example/");
	CHECK_EQUAL(withdrawal.minAmount, "KUDOS:1");
	CHECK_EQUAL(withdrawal.maxAmount, "");
	// one exchange is no choice
	CHECK(withdrawal.exchanges.empty());

	// the bank leaves the exchange open: those of its currency, once each
	CHECK(JsonValue::Parse("{\"transactionId\": \"txn:withdrawal:C\", "
		"\"info\": {\"status\": \"pending\", \"currency\": \"KUDOS\", "
		"\"amount\": \"KUDOS:5\", \"defaultExchangeBaseUrl\": "
		"\"https://b.example/\", \"editableExchange\": true, "
		"\"possibleExchanges\": [{\"exchangeBaseUrl\": \"https://a.example/\", "
		"\"currency\": \"KUDOS\"}, {\"exchangeBaseUrl\": "
		"\"https://b.example/\", \"currency\": \"KUDOS\"}, "
		"{\"exchangeBaseUrl\": \"https://a.example/\", \"currency\": "
		"\"KUDOS\"}, {\"exchangeBaseUrl\": \"https://chf.example/\", "
		"\"currency\": \"CHF\"}]}}", result));
	CHECK(ParseBankWithdrawal(result, withdrawal));
	CHECK_EQUAL(withdrawal.exchange, "https://b.example/");
	CHECK(withdrawal.exchanges.size() == 2u);
	if (withdrawal.exchanges.size() == 2) {
		CHECK_EQUAL(withdrawal.exchanges[0], "https://a.example/");
		CHECK_EQUAL(withdrawal.exchanges[1], "https://b.example/");
	}
	// the same list when the bank fixes the exchange: no choice
	CHECK(JsonValue::Parse("{\"transactionId\": \"txn:withdrawal:D\", "
		"\"info\": {\"status\": \"pending\", \"currency\": \"KUDOS\", "
		"\"amount\": \"KUDOS:5\", \"editableExchange\": false, "
		"\"possibleExchanges\": [{\"exchangeBaseUrl\": \"https://a.example/\"}, "
		"{\"exchangeBaseUrl\": \"https://b.example/\"}]}}", result));
	CHECK(ParseBankWithdrawal(result, withdrawal));
	CHECK(withdrawal.exchanges.empty());

	// an editable amount with the bank's suggestion, to fill in the field
	CHECK(JsonValue::Parse("{\"transactionId\": \"txn:withdrawal:E\", "
		"\"info\": {\"status\": \"pending\", \"currency\": \"KUDOS\", "
		"\"amount\": \"KUDOS:10\", \"editableAmount\": true, "
		"\"defaultExchangeBaseUrl\": \"https://exchange.demo.taler.net/\"}}",
		result));
	CHECK(ParseBankWithdrawal(result, withdrawal));
	CHECK(withdrawal.askAmount);
	CHECK_EQUAL(withdrawal.amount, "KUDOS:10");

	// as the demo bank answers: a minimum of 0 is no minimum
	CHECK(JsonValue::Parse("{\"transactionId\": \"txn:withdrawal:D\", "
		"\"info\": {\"status\": \"pending\", \"currency\": \"KUDOS\", "
		"\"editableAmount\": true, \"minAmount\": \"KUDOS:0\", "
		"\"maxAmount\": \"KUDOS:573\", \"defaultExchangeBaseUrl\": "
		"\"https://exchange.demo.taler.net/\"}}", result));
	CHECK(ParseBankWithdrawal(result, withdrawal));
	CHECK_EQUAL(withdrawal.minAmount, "");
	CHECK_EQUAL(withdrawal.maxAmount, "KUDOS:573");

	// not a withdrawal
	CHECK(JsonValue::Parse("{\"transactionId\": \"txn:withdrawal:C\"}",
		result));
	CHECK(!ParseBankWithdrawal(result, withdrawal));
}


static void
TestTemplateOffer()
{
	// shapes captured from the GNU Taler demo (wallet-core 1.6)
	JsonValue result;
	CHECK(JsonValue::Parse("{\"supportedCurrencies\": [\"CHF\", \"KUDOS\"], "
		"\"templateDetails\": {\"editable_defaults\": {}, \"merchant\": "
		"{\"name\": \"Demo Sandbox merchant\"}, \"template_contract\": "
		"{\"amount\": \"KUDOS:2\", \"summary\": \"Fixed coffee\", "
		"\"template_type\": \"fixed-order\"}}}", result));
	TemplateOffer offer;
	CHECK(ParseTemplateOffer(result, offer));
	CHECK(offer.supported);
	CHECK_EQUAL(offer.merchant, "Demo Sandbox merchant");
	CHECK_EQUAL(offer.amount, "KUDOS:2");
	CHECK_EQUAL(offer.summary, "Fixed coffee");
	CHECK(!offer.askAmount);
	CHECK(!offer.askSummary);
	CHECK_EQUAL(offer.currency, "KUDOS");

	// the buyer chooses the amount; the defaults name only the currency
	CHECK(JsonValue::Parse("{\"supportedCurrencies\": [\"CHF\", \"KUDOS\"], "
		"\"templateDetails\": {\"editable_defaults\": {\"amount\": \"KUDOS\", "
		"\"summary\": \"Donation\"}, \"exchange_candidates\": [{\"base_url\": "
		"\"https://exchange.demo.taler.net/\", \"currency\": \"KUDOS\"}], "
		"\"template_contract\": {\"template_type\": \"fixed-order\"}}}",
		result));
	CHECK(ParseTemplateOffer(result, offer));
	CHECK(offer.supported);
	CHECK(offer.askAmount);
	CHECK(offer.askSummary);
	CHECK_EQUAL(offer.currency, "KUDOS");
	CHECK_EQUAL(offer.defaultAmount, "");
	CHECK_EQUAL(offer.defaultSummary, "Donation");

	// an editable amount from the link becomes the default
	CHECK(JsonValue::Parse("{\"templateDetails\": {\"editable_defaults\": "
		"{\"amount\": \"KUDOS:1.5\"}, \"template_contract\": "
		"{\"template_type\": \"fixed-order\"}}}", result));
	CHECK(ParseTemplateOffer(result, offer));
	CHECK_EQUAL(offer.defaultAmount, "KUDOS:1.5");
	CHECK_EQUAL(offer.currency, "KUDOS");

	// a required currency, no summary anywhere: the merchant needs one
	CHECK(JsonValue::Parse("{\"supportedCurrencies\": [\"CHF\", \"KUDOS\"], "
		"\"templateDetails\": {\"editable_defaults\": {}, "
		"\"required_currency\": \"KUDOS\", \"template_contract\": "
		"{\"currency\": \"KUDOS\", \"template_type\": \"fixed-order\"}}}",
		result));
	CHECK(ParseTemplateOffer(result, offer));
	CHECK(offer.askAmount);
	CHECK(offer.askSummary);
	CHECK_EQUAL(offer.defaultSummary, "");
	CHECK_EQUAL(offer.currency, "KUDOS");

	// no template type, as wallet-core 1.2.1 passes on a template (read
	// from its sources, not run against it)
	CHECK(JsonValue::Parse("{\"supportedCurrencies\": [\"KUDOS\"], "
		"\"templateDetails\": {\"template_contract\": {\"summary\": \"Tip\"}}}",
		result));
	CHECK(ParseTemplateOffer(result, offer));
	CHECK(offer.supported);
	CHECK(offer.askAmount);
	CHECK(!offer.askSummary);
	CHECK_EQUAL(offer.currency, "KUDOS");

	// carts, paywalls and choices are not supported
	CHECK(JsonValue::Parse("{\"templateDetails\": {\"template_contract\": "
		"{\"template_type\": \"inventory-cart\"}}}", result));
	CHECK(ParseTemplateOffer(result, offer));
	CHECK(!offer.supported);
	CHECK(JsonValue::Parse("{\"templateDetails\": {\"template_contract\": "
		"{\"template_type\": \"fixed-order\", \"choices\": [{\"amount\": "
		"\"KUDOS:1\"}]}}}", result));
	CHECK(ParseTemplateOffer(result, offer));
	CHECK(!offer.supported);

	CHECK(!ParseTemplateOffer(JsonValue::MakeObject(), offer));
}


static void
TestIdentityCheck()
{
	CHECK(IsIdentityCheckState("kyc"));
	CHECK(IsIdentityCheckState("kyc-auth"));
	CHECK(IsIdentityCheckState("balance-kyc"));
	CHECK(!IsIdentityCheckState("exchange-wait-reserve"));
	CHECK(!IsIdentityCheckState(""));

	// identity check on the exchange's web page
	JsonValue transaction;
	CHECK(JsonValue::Parse("{\"transactionId\":\"txn:withdrawal:K\","
		" \"type\":\"withdrawal\","
		" \"txState\":{\"major\":\"pending\",\"minor\":\"kyc\"},"
		" \"kycUrl\":\"https://exchange.example/kyc-spa/T0K3N\"}",
		transaction));
	TransactionSummary summary;
	CHECK(ParseTransaction(transaction, summary));
	CHECK_EQUAL(summary.kycUrl, "https://exchange.example/kyc-spa/T0K3N");
	CHECK(summary.kycTransfer.payto.empty());

	// proof of a bank account: transferOptionsExt (wallet-core 1.6)
	CHECK(JsonValue::Parse("{\"transactionId\":\"txn:deposit:D\","
		" \"type\":\"deposit\","
		" \"txState\":{\"major\":\"pending\",\"minor\":\"kyc-auth\"},"
		" \"kycAuthTransferInfo\":{"
		"  \"debitPaytoUri\":\"payto://iban/DE02120300000000202051"
		"?receiver-name=Anna\","
		"  \"accountPub\":\"ACCOUNTPUB\",\"amount\":\"EUR:0.01\","
		"  \"creditPaytoUris\":[\"payto://iban/OLD?message=Old\"],"
		"  \"transferOptionsExt\":[{\"status\":\"ok\",\"priority\":1,"
		"   \"paytoUri\":\"payto://iban/DE89370400440532013000"
		"?receiver-name=Exchange%20AG\","
		"   \"transferAmount\":\"EUR:0.01\","
		"   \"transferOptions\":[{\"type\":\"payto\","
		"    \"paytoUri\":\"payto://iban/DE89370400440532013000"
		"?receiver-name=Exchange%20AG&amount=EUR:0.01"
		"&message=Taler%20KYC%20ACCOUNTPUB\"}]}]}}", transaction));
	CHECK(ParseTransaction(transaction, summary));
	CHECK(summary.kycUrl.empty());
	CHECK_EQUAL(PaytoAccount(summary.kycTransfer.payto),
		"DE89370400440532013000");
	CHECK_EQUAL(summary.kycTransfer.receiverName, "Exchange AG");
	CHECK_EQUAL(summary.kycTransfer.subject, "Taler KYC ACCOUNTPUB");
	CHECK_EQUAL(summary.kycTransfer.amount, "EUR:0.01");
	CHECK_EQUAL(PaytoAccount(summary.kycTransfer.debitPayto),
		"DE02120300000000202051");

	// older wallet-cores: creditPaytoUris only, subject from the key
	CHECK(JsonValue::Parse("{\"transactionId\":\"txn:deposit:E\","
		" \"type\":\"deposit\","
		" \"kycAuthTransferInfo\":{"
		"  \"debitPaytoUri\":\"payto://iban/DE02120300000000202051\","
		"  \"accountPub\":\"ACCOUNTPUB\",\"amount\":\"EUR:0.01\","
		"  \"creditPaytoUris\":[\"payto://iban/DE89370400440532013000"
		"?receiver-name=Exchange%20AG\"]}}", transaction));
	CHECK(ParseTransaction(transaction, summary));
	CHECK_EQUAL(PaytoAccount(summary.kycTransfer.payto),
		"DE89370400440532013000");
	CHECK_EQUAL(summary.kycTransfer.subject, "Taler KYC ACCOUNTPUB");
	CHECK_EQUAL(summary.kycTransfer.amount, "EUR:0.01");
}


static void
TestMarkdown()
{
	const char* terms =
		"# Terms of Service\n"
		"\n"
		"Welcome! Taler Systems SA (\"we\") provides a payment\n"
		"service through our **Internet** presence.\n"
		"\n"
		"## Highlights:\n"
		"\n"
		"-   You are responsible for keeping the data\n"
		"    under your control.\n"
		"-   We may charge `fees`.\n"
		"    -   Nested item.\n"
		"\n"
		"---\n"
		"\n"
		"Write to <legal@taler-systems.com> or see\n"
		"[the site](https://taler.net/) and \\*stars\\*.\n"
		"\n"
		"Second\n"
		"======\n"
		"1. first\n"
		"2) second\n";

	CHECK(LooksLikeMarkdown(terms));
	CHECK(!LooksLikeMarkdown("Plain terms\n#hashtag is no heading\n"));

	std::vector<TextHeading> headings;
	std::string text = MarkdownToText(terms, headings);
	CHECK_EQUAL(text,
		"Terms of Service\n"
		"\n"
		"Welcome! Taler Systems SA (\"we\") provides a payment service "
		"through our Internet presence.\n"
		"\n"
		"Highlights:\n"
		"\n"
		"\xE2\x80\xA2 You are responsible for keeping the data under your "
		"control.\n"
		"\xE2\x80\xA2 We may charge fees.\n"
		"    \xE2\x80\xA2 Nested item.\n"
		"\n"
		"Write to legal@taler-systems.com or see the site "
		"(https://taler.net/) and *stars*.\n"
		"\n"
		"Second\n"
		"\n"
		"1. first\n"
		"2. second");
	CHECK(headings.size() == 3);
	if (headings.size() == 3) {
		CHECK(headings[0].offset == 0 && headings[0].length == 16
			&& headings[0].level == 1);
		CHECK_EQUAL(text.substr(headings[1].offset, headings[1].length),
			"Highlights:");
		CHECK(headings[1].level == 2);
		CHECK_EQUAL(text.substr(headings[2].offset, headings[2].length),
			"Second");
		CHECK(headings[2].level == 1);
	}

	headings.clear();
	CHECK_EQUAL(MarkdownToText("", headings), "");
	CHECK(headings.empty());
}


static void
WriteFile(const std::string& path, const std::string& content)
{
	FILE* file = fopen(path.c_str(), "wb");
	if (file != NULL) {
		fwrite(content.data(), 1, content.size(), file);
		fclose(file);
	}
}


static std::string
ReadFile(const std::string& path)
{
	std::string content;
	FILE* file = fopen(path.c_str(), "rb");
	if (file == NULL)
		return "(missing)";
	char buffer[256];
	size_t length;
	while ((length = fread(buffer, 1, sizeof(buffer), file)) > 0)
		content.append(buffer, length);
	fclose(file);
	return content;
}


static bool
FileExists(const std::string& path)
{
	return access(path.c_str(), F_OK) == 0;
}


static void
TestWalletFiles()
{
	char pattern[] = "/tmp/skeiwallet-files-XXXXXX";
	const char* made = mkdtemp(pattern);
	CHECK(made != NULL);
	if (made == NULL)
		return;
	std::string directory(made);
	std::string database = directory + "/wallet.sqlite3";
	std::string backup = directory + "/backup.sqlite3";
	std::string sqlite("SQLite format 3", 16);

	WriteFile(database, sqlite + "current");
	WriteFile(database + "-journal", "journal");
	WriteFile(backup, sqlite + "backup");
	WriteFile(directory + "/corrupt.sqlite3", "\x8f\x12random bytes, no header");
	CHECK(IsSqliteFile(backup));
	CHECK(!IsSqliteFile(directory + "/corrupt.sqlite3"));
	CHECK(!IsSqliteFile(directory + "/none.sqlite3"));

	// only one with wallet-core's tables is a wallet
	WriteFile(directory + "/other.sqlite3",
		sqlite + "CREATE TABLE recipes(name TEXT)");
	WriteFile(directory + "/wallet-like.sqlite3", sqlite
		+ "CREATE TABLE object_stores(id) CREATE TABLE object_data(id)");
	CHECK(!IsWalletDatabase(directory + "/other.sqlite3"));
	CHECK(IsWalletDatabase(directory + "/wallet-like.sqlite3"));
	CHECK(!IsWalletDatabase(directory + "/corrupt.sqlite3"));

	// a file that is no database is refused, and nothing moves
	DatabaseSwap swap;
	std::string error;
	CHECK(!ReplaceDatabase(database, directory + "/corrupt.sqlite3", ".old",
		swap, error));
	CHECK(!error.empty());
	CHECK_EQUAL(ReadFile(database), sqlite + "current");
	CHECK(FileExists(database + "-journal"));

	// the database and its journal are set aside, the backup copied
	CHECK(ReplaceDatabase(database, backup, ".old", swap, error));
	CHECK_EQUAL(ReadFile(database), sqlite + "backup");
	CHECK_EQUAL(ReadFile(database + ".old"), sqlite + "current");
	CHECK_EQUAL(ReadFile(database + ".old-journal"), "journal");
	CHECK(!FileExists(database + "-journal"));
	CHECK_EQUAL(ReadFile(backup), sqlite + "backup");
	CHECK(swap.moved.size() == 2u);

	// a name already taken stops it before anything moves
	DatabaseSwap again;
	CHECK(!ReplaceDatabase(database, backup, ".old", again, error));
	CHECK_EQUAL(ReadFile(database), sqlite + "backup");

	// undone: the old files are back, the restored one is kept aside
	WriteFile(database + "-wal", "made by wallet-core");
	CHECK(UndoReplaceDatabase(swap, error));
	CHECK_EQUAL(ReadFile(database), sqlite + "current");
	CHECK_EQUAL(ReadFile(database + "-journal"), "journal");
	CHECK_EQUAL(ReadFile(database + ".failed"), sqlite + "backup");
	CHECK_EQUAL(ReadFile(database + "-wal.failed"), "made by wallet-core");
	CHECK(!FileExists(database + "-wal"));
	CHECK(!FileExists(database + ".old"));

	// automatic backups: only their own names are listed and pruned
	time_t now = 1796990000;
	std::string stem = AutoBackupStem(now);
	CHECK(stem.compare(0, 16, "SkeiWallet-auto-") == 0 && stem.size() == 31);
	CHECK(IsAutoBackupName(stem + ".sqlite3"));
	CHECK(!IsAutoBackupName(stem));
	CHECK(!IsAutoBackupName("SkeiWallet-2026-12-11.sqlite3"));
	CHECK(!IsAutoBackupName("SkeiWallet-auto-2026121-1530001.sqlite3"));
	const char* names[] = { "SkeiWallet-auto-20261201-100000.sqlite3",
		"SkeiWallet-auto-20261203-100000.sqlite3",
		"SkeiWallet-auto-20261202-100000.sqlite3",
		"SkeiWallet-2026-12-01.sqlite3", "notes.txt" };
	for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		WriteFile(directory + "/" + names[i], sqlite);
	std::vector<std::string> listed = ListAutoBackups(directory);
	CHECK(listed.size() == 3u);
	if (listed.size() == 3)
		CHECK_EQUAL(listed[0], names[0]);
	CHECK(PruneAutoBackups(directory, 2) == 1);
	CHECK(!FileExists(directory + "/" + names[0]));
	CHECK(FileExists(directory + "/" + names[1]));
	CHECK(FileExists(directory + "/SkeiWallet-2026-12-01.sqlite3"));
	CHECK(PruneAutoBackups(directory, 5) == 0);

	DIR* dir = opendir(directory.c_str());
	if (dir != NULL) {
		while (struct dirent* entry = readdir(dir)) {
			if (strcmp(entry->d_name, ".") != 0
				&& strcmp(entry->d_name, "..") != 0)
				unlink((directory + "/" + entry->d_name).c_str());
		}
		closedir(dir);
	}
	rmdir(directory.c_str());
}


static JsonValue
Notification(const char* json)
{
	JsonValue value;
	JsonValue::Parse(json, value);
	return value;
}


static void
TestNotifications()
{
	// what each notification refreshes; progress refreshes nothing, an
	// unknown type everything
	CHECK(NotificationRefresh(Notification("{\"type\":\"idle\"}"))
		== kRefreshNothing);
	CHECK(NotificationRefresh(Notification(
		"{\"type\":\"balance-refresh-info-changed\"}")) == kRefreshNothing);
	CHECK(NotificationRefresh(Notification(
		"{\"type\":\"task-observability-event\"}")) == kRefreshNothing);
	CHECK(NotificationRefresh(Notification(
		"{\"type\":\"balance-change\"}"))
		== (kRefreshBalances | kRefreshTransactions));
	CHECK((NotificationRefresh(Notification(
		"{\"type\":\"exchange-state-transition\"}")) & kRefreshExchanges)
		!= 0);
	CHECK(NotificationRefresh(Notification(
		"{\"type\":\"bank-account-change\"}")) == kRefreshBankAccounts);
	CHECK(NotificationRefresh(Notification(
		"{\"type\":\"something-new\"}")) == kRefreshEverything);
	CHECK(NotificationRefresh(Notification("{}")) == kRefreshEverything);

	CHECK_EQUAL(TransactionTypeOfId("txn:peer-push-credit:ABC"),
		"peer-push-credit");
	CHECK_EQUAL(TransactionTypeOfId("txn:withdrawal"), "");
	CHECK_EQUAL(TransactionTypeOfId("withdrawal:ABC"), "");

	// a withdrawal that has just finished, as wallet-core 1.6 tells it
	FinishedTransaction finished;
	CHECK(ParseFinishedTransaction(Notification("{\"type\":"
		"\"transaction-state-transition\",\"transactionId\":"
		"\"txn:withdrawal:4Z2F\",\"oldTxState\":{\"major\":\"pending\","
		"\"minor\":\"withdraw-coins\"},\"newTxState\":{\"major\":"
		"\"done\"}}"), finished));
	CHECK_EQUAL(finished.type, "withdrawal");
	CHECK_EQUAL(finished.state, "done");
	CHECK_EQUAL(finished.transactionId, "txn:withdrawal:4Z2F");
	CHECK(ShouldAnnounce(finished));

	// not finished, finished before, or housekeeping
	CHECK(!ParseFinishedTransaction(Notification("{\"type\":"
		"\"transaction-state-transition\",\"transactionId\":"
		"\"txn:payment:X\",\"oldTxState\":{\"major\":\"dialog\"},"
		"\"newTxState\":{\"major\":\"pending\"}}"), finished));
	CHECK(!ParseFinishedTransaction(Notification("{\"type\":"
		"\"transaction-state-transition\",\"transactionId\":"
		"\"txn:payment:X\",\"oldTxState\":{\"major\":\"done\"},"
		"\"newTxState\":{\"major\":\"done\"}}"), finished));
	CHECK(!ParseFinishedTransaction(Notification("{\"type\":"
		"\"transaction-state-transition\",\"transactionId\":"
		"\"txn:refresh:X\",\"oldTxState\":{\"major\":\"pending\"},"
		"\"newTxState\":{\"major\":\"done\"}}"), finished));
	CHECK(!ParseFinishedTransaction(Notification(
		"{\"type\":\"balance-change\"}"), finished));

	// what is announced
	FinishedTransaction payment;
	payment.type = "payment";
	payment.state = "done";
	CHECK(!ShouldAnnounce(payment));
	payment.state = "failed";
	CHECK(ShouldAnnounce(payment));
	payment.state = "aborted";
	CHECK(!ShouldAnnounce(payment));
	FinishedTransaction sent;
	sent.type = "peer-push-debit";
	sent.state = "done";
	CHECK(!ShouldAnnounce(sent));
	sent.state = "expired";
	CHECK(ShouldAnnounce(sent));
	FinishedTransaction deposit;
	deposit.type = "deposit";
	deposit.state = "done";
	CHECK(ShouldAnnounce(deposit));
}


static void
TestHistoryCsv()
{
	TransactionSummary filtered;
	filtered.incoming = true;
	filtered.stateMajor = "pending";
	CHECK(MatchesHistoryFilter(filtered, kHistoryAll));
	CHECK(MatchesHistoryFilter(filtered, kHistoryIn));
	CHECK(!MatchesHistoryFilter(filtered, kHistoryOut));
	CHECK(MatchesHistoryFilter(filtered, kHistoryUnfinished));
	filtered.stateMajor = "dialog";
	CHECK(MatchesHistoryFilter(filtered, kHistoryUnfinished));
	filtered.stateMajor = "done";
	CHECK(!MatchesHistoryFilter(filtered, kHistoryUnfinished));
	filtered.stateMajor = "expired";
	CHECK(!MatchesHistoryFilter(filtered, kHistoryUnfinished));

	CHECK_EQUAL(CsvField("plain"), "plain");
	CHECK_EQUAL(CsvField("a, b"), "\"a, b\"");
	CHECK_EQUAL(CsvField("say \"hi\""), "\"say \"\"hi\"\"\"");
	CHECK_EQUAL(CsvField("two\nlines"), "\"two\nlines\"");
	// formulas from a merchant's text stay text
	CHECK_EQUAL(CsvField("=HYPERLINK(1)"), "'=HYPERLINK(1)");
	CHECK_EQUAL(CsvField("+39 123"), "'+39 123");
	CHECK_EQUAL(CsvField("-5"), "'-5");
	CHECK_EQUAL(CsvField("@sum"), "'@sum");
	CHECK_EQUAL(CsvField("=a,b"), "\"'=a,b\"");

	const char* savedZone = getenv("TZ");
	std::string oldZone(savedZone != NULL ? savedZone : "");
	setenv("TZ", "UTC", 1);
	tzset();

	std::vector<TransactionSummary> rows(2);
	rows[0].transactionId = "txn:payment:A";
	rows[0].type = "payment";
	rows[0].stateMajor = "done";
	rows[0].timestamp = 1796990000;
	rows[0].incoming = false;
	Amount::Parse("KUDOS:4", rows[0].amountRaw);
	Amount::Parse("KUDOS:4.25", rows[0].amountEffective);
	rows[0].summary = "Demo shop – Book, \"used\"";
	rows[1].transactionId = "txn:withdrawal:B";
	rows[1].type = "withdrawal";
	rows[1].stateMajor = "done";
	rows[1].timestamp = 1796980000;
	rows[1].incoming = true;
	Amount::Parse("KUDOS:20", rows[1].amountRaw);
	Amount::Parse("KUDOS:19.9", rows[1].amountEffective);
	rows[1].summary = "exchange.demo.taler.net";
	CHECK_EQUAL(HistoryCsv(rows),
		"date,type,state,description,amount,fees,currency,transaction id\r\n"
		"2026-12-11 11:53:20,payment,done,\"Demo shop – Book, \"\"used\"\"\","
			"-4.25,0.25,KUDOS,txn:payment:A\r\n"
		"2026-12-11 09:06:40,withdrawal,done,exchange.demo.taler.net,"
			"19.90,0.10,KUDOS,txn:withdrawal:B\r\n");

	if (savedZone != NULL)
		setenv("TZ", oldZone.c_str(), 1);
	else
		unsetenv("TZ");
	tzset();
}


int
main()
{
	TestAmount();
	TestAmountInput();
	TestJson();
	TestTalerUri();
	TestCodec();
	TestClient();
	TestModels();
	TestPaymentOffer();
	TestTemplateOffer();
	TestBankWithdrawal();
	TestBankAccounts();
	TestBankAccountRequests();
	TestPayto();
	TestSpending();
	TestBankTransfer();
	TestIdentityCheck();
	TestMarkdown();
	TestWalletFiles();
	TestNotifications();
	TestHistoryCsv();

	printf("%d checks, %d failures\n", static_cast<int>(sChecks),
		static_cast<int>(sFailures));
	return sFailures == 0 ? 0 : 1;
}

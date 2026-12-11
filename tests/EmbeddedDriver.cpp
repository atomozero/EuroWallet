/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


// Runs the built-in wallet-core through WalletClient and EmbeddedTransport,
// as SkeiWallet does, for demo_test.py. Reads one request per line,
// "operation<TAB>arguments as JSON", and prints each answer on a line of
// its own starting with "@@ " (wallet-core writes its log to stdout too).
// Two requests answer with what the user interface would show, parsed by
// WalletModels: "transactions" and "balances". "preparePay" goes through
// WalletClient::PreparePayForUri(), and "payOffer" answers with what the
// payment dialog shows (ParsePaymentOffer). "templateOffer",
// "prepareTemplatePay", "prepareWithdrawExchange", "bankWithdrawal",
// "depositAccounts", "rememberAccount", "forgetAccount", "maxDeposit",
// "maxSend" and "checkSend" go through WalletClient and WalletModels as the
// app does. "spending" answers with the statistics of the whole history
// (Spending.h), as the Statistics window computes them. "notifications"
// answers with how many notifications of each type came since it was last
// asked, and the transactions that finished meanwhile
// (ParseFinishedTransaction), as SkeiWallet would announce them.
// "confirmChoice" pays one choice of an order (contract v1) as the payment
// dialog does, with the total the user saw.
//
// Needs libtalerwalletcore (quickjs-tart, AGPL-3.0-or-later), which is not
// part of this repository: "make demotest QTART=<quickjs-tart tree>".


#include <pthread.h>
#include <stdio.h>
#include <time.h>

#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "EmbeddedTransport.h"
#include "Notifications.h"
#include "Spending.h"
#include "WalletClient.h"
#include "WalletModels.h"


// The driver waits for each answer before it sends the next request.


// notifications arrive on the wallet-core thread
static pthread_mutex_t sNotificationLock = PTHREAD_MUTEX_INITIALIZER;
static std::map<std::string, int> sNotificationCounts;
static std::vector<FinishedTransaction> sFinished;


static void
RecordNotification(const JsonValue& payload)
{
	pthread_mutex_lock(&sNotificationLock);
	sNotificationCounts[payload.Get("type").AsString()]++;
	FinishedTransaction finished;
	if (ParseFinishedTransaction(payload, finished))
		sFinished.push_back(finished);
	pthread_mutex_unlock(&sNotificationLock);
}


static JsonValue
TakeNotifications()
{
	JsonValue answer = JsonValue::MakeObject();
	JsonValue counts = JsonValue::MakeObject();
	JsonValue finished = JsonValue::MakeArray();
	pthread_mutex_lock(&sNotificationLock);
	for (std::map<std::string, int>::const_iterator iterator
			= sNotificationCounts.begin();
			iterator != sNotificationCounts.end(); iterator++) {
		counts.Set(iterator->first, JsonValue::MakeNumber((int64)iterator->second));
	}
	for (size_t i = 0; i < sFinished.size(); i++) {
		JsonValue row = JsonValue::MakeObject();
		row.Set("transactionId", JsonValue::MakeString(sFinished[i].transactionId));
		row.Set("type", JsonValue::MakeString(sFinished[i].type));
		row.Set("state", JsonValue::MakeString(sFinished[i].state));
		finished.Append(row);
	}
	sNotificationCounts.clear();
	sFinished.clear();
	pthread_mutex_unlock(&sNotificationLock);
	answer.Set("counts", counts);
	answer.Set("finished", finished);
	return answer;
}
class Waiter {
public:
								Waiter();
								~Waiter();

			WalletClient::ResultHandler Handler();
			WalletResult		Wait();

private:
			pthread_mutex_t		fLock;
			pthread_cond_t		fCondition;
			bool				fDone;
			WalletResult		fResult;
};


Waiter::Waiter()
	:
	fDone(false)
{
	pthread_mutex_init(&fLock, NULL);
	pthread_cond_init(&fCondition, NULL);
}


Waiter::~Waiter()
{
	pthread_cond_destroy(&fCondition);
	pthread_mutex_destroy(&fLock);
}


WalletClient::ResultHandler
Waiter::Handler()
{
	pthread_mutex_lock(&fLock);
	fDone = false;
	pthread_mutex_unlock(&fLock);

	return [this](const WalletResult& result) {
		pthread_mutex_lock(&fLock);
		fResult = result;
		fDone = true;
		pthread_cond_signal(&fCondition);
		pthread_mutex_unlock(&fLock);
	};
}


WalletResult
Waiter::Wait()
{
	pthread_mutex_lock(&fLock);
	while (!fDone)
		pthread_cond_wait(&fCondition, &fLock);
	WalletResult result = fResult;
	pthread_mutex_unlock(&fLock);
	return result;
}


static JsonValue
String(const std::string& value)
{
	return JsonValue::MakeString(value);
}


static void
PrintAnswer(bool ok, const JsonValue& value)
{
	JsonValue answer = JsonValue::MakeObject();
	answer.Set("ok", JsonValue::MakeBool(ok));
	answer.Set(ok ? "result" : "error", value);
	printf("@@ %s\n", answer.Serialize().c_str());
	fflush(stdout);
}


static JsonValue
TransactionsAsShown(const JsonValue& result)
{
	JsonValue list = JsonValue::MakeArray();
	std::vector<TransactionSummary> transactions;
	if (!ParseTransactions(result, transactions))
		return list;

	for (size_t i = 0; i < transactions.size(); i++) {
		const TransactionSummary& transaction = transactions[i];
		JsonValue row = JsonValue::MakeObject();
		row.Set("id", String(transaction.transactionId));
		row.Set("type", String(transaction.type));
		row.Set("major", String(transaction.stateMajor));
		row.Set("minor", String(transaction.stateMinor));
		row.Set("amountRaw", String(transaction.amountRaw.ToString()));
		row.Set("amountEffective",
			String(transaction.amountEffective.ToString()));
		row.Set("summary", String(transaction.summary));
		row.Set("talerUri", String(transaction.talerUri));
		row.Set("transferPayto", String(transaction.transfer.payto));
		row.Set("transferSubject", String(transaction.transfer.subject));
		row.Set("transferAmount", String(transaction.transfer.amount));
		row.Set("kycUrl", String(transaction.kycUrl));
		row.Set("kycPayto", String(transaction.kycTransfer.payto));
		list.Append(row);
	}
	return list;
}


static JsonValue
BalancesAsShown(const JsonValue& result)
{
	JsonValue list = JsonValue::MakeArray();
	std::vector<Balance> balances;
	if (!ParseBalances(result, balances))
		return list;

	for (size_t i = 0; i < balances.size(); i++) {
		const Balance& balance = balances[i];
		JsonValue row = JsonValue::MakeObject();
		row.Set("available", String(balance.available.ToString()));
		row.Set("incoming", String(balance.pendingIncoming.ToString()));
		row.Set("outgoing", String(balance.pendingOutgoing.ToString()));
		JsonValue flags = JsonValue::MakeArray();
		for (size_t j = 0; j < balance.flags.size(); j++)
			flags.Append(String(balance.flags[j]));
		row.Set("flags", flags);
		list.Append(row);
	}
	return list;
}


static JsonValue
PaymentOfferAsShown(const JsonValue& transaction, const JsonValue& choices)
{
	JsonValue row = JsonValue::MakeObject();
	PaymentOffer offer;
	if (!ParsePaymentOffer(transaction, "", choices, offer))
		return row;
	row.Set("transactionId", String(offer.transactionId));
	row.Set("major", String(offer.stateMajor));
	row.Set("merchant", String(offer.merchant));
	row.Set("summary", String(offer.summary));
	row.Set("status", String(offer.status));
	row.Set("price", String(offer.price));
	row.Set("total", String(offer.total));
	row.Set("choices", JsonValue::MakeNumber((int64)offer.choiceCount));
	JsonValue list = JsonValue::MakeArray();
	for (size_t i = 0; i < offer.choices.size(); i++) {
		const PaymentChoice& choice = offer.choices[i];
		JsonValue entry = JsonValue::MakeObject();
		entry.Set("index", JsonValue::MakeNumber((int64)choice.index));
		entry.Set("description", String(choice.description));
		entry.Set("price", String(choice.price));
		entry.Set("total", String(choice.total));
		entry.Set("payable", JsonValue::MakeBool(choice.Payable()));
		list.Append(entry);
	}
	row.Set("choiceList", list);
	row.Set("defaultChoice", JsonValue::MakeNumber((int64)offer.defaultChoice));
	return row;
}


static JsonValue
TemplateOfferAsShown(const JsonValue& result)
{
	JsonValue row = JsonValue::MakeObject();
	TemplateOffer offer;
	if (!ParseTemplateOffer(result, offer))
		return row;
	row.Set("supported", JsonValue::MakeBool(offer.supported));
	row.Set("merchant", String(offer.merchant));
	row.Set("amount", String(offer.amount));
	row.Set("summary", String(offer.summary));
	row.Set("askAmount", JsonValue::MakeBool(offer.askAmount));
	row.Set("askSummary", JsonValue::MakeBool(offer.askSummary));
	row.Set("currency", String(offer.currency));
	row.Set("defaultAmount", String(offer.defaultAmount));
	row.Set("defaultSummary", String(offer.defaultSummary));
	return row;
}


static JsonValue
BankWithdrawalAsShown(const JsonValue& result)
{
	JsonValue row = JsonValue::MakeObject();
	BankWithdrawal withdrawal;
	if (!ParseBankWithdrawal(result, withdrawal))
		return row;
	row.Set("transactionId", String(withdrawal.transactionId));
	row.Set("status", String(withdrawal.status));
	row.Set("exchange", String(withdrawal.exchange));
	row.Set("amount", String(withdrawal.amount));
	row.Set("askAmount", JsonValue::MakeBool(withdrawal.askAmount));
	row.Set("currency", String(withdrawal.currency));
	row.Set("minAmount", String(withdrawal.minAmount));
	row.Set("maxAmount", String(withdrawal.maxAmount));
	row.Set("wireFee", String(withdrawal.wireFee));
	return row;
}


int
main(int argc, char** argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: %s <wallet database>\n", argv[0]);
		return 1;
	}

	WalletClient client;
	client.SetNotificationHandler(RecordNotification);
	Waiter waiter;
	std::string error;
	if (!client.Connect(new EmbeddedTransport(argv[1]), error)) {
		fprintf(stderr, "cannot start wallet-core: %s\n", error.c_str());
		return 1;
	}

	// the transport has sent "init" with the database already
	client.InitWallet(false, waiter.Handler());
	WalletResult result = waiter.Wait();
	PrintAnswer(result.ok, result.ok ? result.result : result.error);

	std::string line;
	while (std::getline(std::cin, line)) {
		size_t tab = line.find('\t');
		std::string operation = line.substr(0, tab);
		JsonValue arguments = JsonValue::MakeObject();
		if (tab != std::string::npos)
			JsonValue::Parse(line.substr(tab + 1), arguments);

		if (operation == "notifications") {
			PrintAnswer(true, TakeNotifications());
		} else if (operation == "transactions") {
			client.GetTransactions(-100, waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok
				? TransactionsAsShown(result.result) : result.error);
		} else if (operation == "balances") {
			client.GetBalances(waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok
				? BalancesAsShown(result.result) : result.error);
		} else if (operation == "preparePay") {
			// as SkeiWallet asks, with the fallback for wallet-core 1.2.x
			client.PreparePayForUri(arguments.Get("talerPayUri").AsString(),
				waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		} else if (operation == "templateOffer") {
			client.CheckPayForTemplate(
				arguments.Get("talerPayTemplateUri").AsString(),
				waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok
				? TemplateOfferAsShown(result.result) : result.error);
		} else if (operation == "bankWithdrawal") {
			client.PrepareBankIntegratedWithdrawal(
				arguments.Get("talerWithdrawUri").AsString(),
				waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok
				? BankWithdrawalAsShown(result.result) : result.error);
		} else if (operation == "depositAccounts") {
			// the accounts the transfer window offers
			client.ListBankAccounts(waiter.Handler());
			result = waiter.Wait();
			if (!result.ok) {
				PrintAnswer(false, result.error);
				continue;
			}
			std::vector<std::string> hosts;
			const JsonValue& list = arguments.Get("bankHosts");
			for (size_t i = 0; i < list.Size(); i++)
				hosts.push_back(list.At(i).AsString());
			std::vector<BankAccount> all;
			ParseBankAccounts(result.result, all);
			std::vector<BankAccount> usable = DepositAccounts(all,
				arguments.Get("currency").AsString(), hosts);
			JsonValue rows = JsonValue::MakeArray();
			for (size_t i = 0; i < usable.size(); i++) {
				JsonValue row = JsonValue::MakeObject();
				row.Set("id", String(usable[i].id));
				row.Set("paytoUri", String(usable[i].paytoUri));
				row.Set("label", String(usable[i].label));
				row.Set("holder", String(usable[i].holder));
				rows.Append(row);
			}
			PrintAnswer(true, rows);
		} else if (operation == "rememberAccount") {
			client.AddBankAccount(arguments.Get("paytoUri").AsString(),
				arguments.Get("label").AsString(),
				arguments.Get("currency").AsString(),
				arguments.Get("replaceId").AsString(), waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		} else if (operation == "forgetAccount") {
			client.ForgetBankAccount(arguments.Get("id").AsString(),
				waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		} else if (operation == "maxDeposit") {
			client.GetMaxDepositAmount(arguments.Get("currency").AsString(),
				arguments.Get("paytoUri").AsString(), waiter.Handler());
			result = waiter.Wait();
			JsonValue row = JsonValue::MakeObject();
			if (result.ok)
				row.Set("amount", String(MaxDepositAmount(result.result)));
			PrintAnswer(result.ok, result.ok ? row : result.error);
		} else if (operation == "maxSend") {
			client.GetMaxPeerPushDebitAmount(
				arguments.Get("currency").AsString(), waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		} else if (operation == "spending") {
			client.GetAllTransactions(waiter.Handler());
			result = waiter.Wait();
			std::vector<TransactionSummary> transactions;
			SpendingReport report;
			std::string currency = arguments.Get("currency").AsString();
			bool ok = result.ok
				&& ParseTransactions(result.result, transactions);
			if (ok) {
				int64 now = time(NULL);
				int64 first = FirstSpendingTime(transactions, currency);
				if (first == 0)
					first = now;
				ok = BuildSpendingReport(transactions, currency,
					SpendingIntervalStart(first, kSpendingYear),
					NextSpendingInterval(SpendingIntervalStart(now,
						kSpendingYear), kSpendingYear),
					kSpendingYear, 5, report);
			}
			JsonValue row = JsonValue::MakeObject();
			if (ok) {
				row.Set("in", String(report.in.ToString()));
				row.Set("out", String(report.out.ToString()));
				row.Set("fees", String(report.fees.ToString()));
				row.Set("count", JsonValue::MakeNumber(
					static_cast<int64>(report.count)));
				int64 refreshes = 0;
				for (size_t i = 0; i < transactions.size(); i++) {
					if (transactions[i].type == "refresh")
						refreshes++;
				}
				row.Set("refreshes", JsonValue::MakeNumber(refreshes));
				JsonValue categories = JsonValue::MakeArray();
				for (size_t i = 0; i < report.categories.size(); i++) {
					JsonValue category = JsonValue::MakeObject();
					category.Set("kind", JsonValue::MakeNumber(
						static_cast<int64>(report.categories[i].kind)));
					category.Set("name", String(report.categories[i].name));
					category.Set("amount", String(
						report.categories[i].amount.ToString()));
					categories.Append(category);
				}
				row.Set("categories", categories);
			}
			PrintAnswer(ok, ok ? row : result.error);
		} else if (operation == "checkSend") {
			client.CheckPeerPushDebit(arguments.Get("amount").AsString(),
				waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		} else if (operation == "prepareTemplatePay") {
			client.PreparePayForTemplate(
				arguments.Get("talerPayTemplateUri").AsString(),
				arguments.Get("amount").AsString(),
				arguments.Get("summary").AsString(), waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		} else if (operation == "prepareWithdrawExchange") {
			client.PrepareWithdrawExchange(
				arguments.Get("talerUri").AsString(), waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		} else if (operation == "confirmChoice") {
			// as the payment dialog confirms a choice
			client.ConfirmPayChoice(arguments.Get("transactionId").AsString(),
				(int32)arguments.Get("choiceIndex").AsInt(),
				arguments.Get("expectedTotal").AsString(), waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		} else if (operation == "payOffer") {
			std::string id = arguments.Get("transactionId").AsString();
			client.GetTransactionById(id, waiter.Handler());
			result = waiter.Wait();
			if (!result.ok) {
				PrintAnswer(false, result.error);
				continue;
			}
			JsonValue transaction = result.result;
			JsonValue choices;
			if (transaction.Get("txState").Get("major").AsString()
					== "dialog") {
				client.GetChoicesForPayment(id, waiter.Handler());
				result = waiter.Wait();
				if (result.ok)
					choices = result.result;
			}
			PrintAnswer(true, PaymentOfferAsShown(transaction, choices));
		} else {
			client.Request(operation, arguments, waiter.Handler());
			result = waiter.Wait();
			PrintAnswer(result.ok, result.ok ? result.result : result.error);
		}
	}

	client.Shutdown(waiter.Handler());
	waiter.Wait();
	client.Disconnect();
	return 0;
}

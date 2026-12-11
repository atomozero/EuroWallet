/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


// Integration test of SocketTransport + WalletClient against a server that
// speaks the wallet-core socket framing: tests/fake_wallet_server.py, or a
// real "taler-wallet-cli advanced serve --no-init".
//
// Usage: SocketTest <socket path>


#include <pthread.h>
#include <stdio.h>
#include <time.h>

#include <string>
#include <vector>

#include "SocketTransport.h"
#include "WalletClient.h"
#include "WalletModels.h"


struct Waiter {
								Waiter()
									:
									done(false)
								{
									pthread_mutex_init(&lock, NULL);
									pthread_cond_init(&condition, NULL);
								}

			void				Signal(const WalletResult& newResult)
								{
									pthread_mutex_lock(&lock);
									result = newResult;
									done = true;
									pthread_cond_broadcast(&condition);
									pthread_mutex_unlock(&lock);
								}

			bool				Wait(time_t seconds)
								{
									timespec deadline;
									clock_gettime(CLOCK_REALTIME, &deadline);
									deadline.tv_sec += seconds;
									pthread_mutex_lock(&lock);
									while (!done) {
										if (pthread_cond_timedwait(&condition,
												&lock, &deadline) != 0) {
											break;
										}
									}
									bool finished = done;
									done = false;
									pthread_mutex_unlock(&lock);
									return finished;
								}

			pthread_mutex_t		lock;
			pthread_cond_t		condition;
			bool				done;
			WalletResult		result;
};


static bool
Call(const char* label, Waiter& waiter, bool expectOk)
{
	if (!waiter.Wait(30)) {
		printf("FAIL %s: no answer within 30 s\n", label);
		return false;
	}
	if (waiter.result.ok != expectOk) {
		printf("FAIL %s: ok=%d code=%lld hint=%s\n", label, waiter.result.ok,
			static_cast<long long>(waiter.result.errorCode),
			waiter.result.errorHint.c_str());
		return false;
	}
	printf("ok   %s\n", label);
	return true;
}


// For operations whose outcome depends on the wallet's state (an exchange,
// money): any answer but "unknown operation" proves wallet-core has them.
static bool
CallKnown(const char* label, Waiter& waiter)
{
	if (!waiter.Wait(30)) {
		printf("FAIL %s: no answer within 30 s\n", label);
		return false;
	}
	if (!waiter.result.ok
		&& waiter.result.errorCode == kOperationUnknownErrorCode) {
		printf("FAIL %s: operation unknown to wallet-core\n", label);
		return false;
	}
	if (waiter.result.ok)
		printf("ok   %s\n", label);
	else {
		printf("ok   %s fails here: error %lld: %s\n", label,
			static_cast<long long>(waiter.result.errorCode),
			waiter.result.errorHint.c_str());
	}
	return true;
}


int
main(int argc, char** argv)
{
	if (argc != 2) {
		fprintf(stderr, "usage: %s <socket path>\n", argv[0]);
		return 2;
	}

	WalletClient client;
	int32 notifications = 0;
	client.SetNotificationHandler([&](const JsonValue&) { notifications++; });

	std::string error;
	if (!client.Connect(new SocketTransport(argv[1]), error)) {
		printf("FAIL connect: %s\n", error.c_str());
		return 1;
	}

	Waiter waiter;
	WalletClient::ResultHandler signal
		= [&](const WalletResult& result) { waiter.Signal(result); };
	bool success = true;

	// sent before the server hello: must be queued and flushed afterwards
	client.InitWallet(false, signal);
	success &= Call("initWallet", waiter, true);

	client.GetBalances(signal);
	success &= Call("getBalances", waiter, true);
	std::vector<Balance> balances;
	success &= ParseBalances(waiter.result.result, balances);
	for (size_t i = 0; i < balances.size(); i++) {
		printf("     balance %s %s\n", balances[i].currency.c_str(),
			balances[i].available.FormatNumber(2, ',').c_str());
	}

	client.GetTransactions(-20, signal);
	success &= Call("getTransactionsV2", waiter, true);
	std::vector<TransactionSummary> transactions;
	success &= ParseTransactions(waiter.result.result, transactions);
	printf("     %zu transactions\n", transactions.size());

	// Older wallet-cores fail at once because the order does not exist;
	// newer ones return a transaction and claim the order in the
	// background. Either is fine, "unknown operation" is not.
	client.PreparePayForUri("taler://pay/invalid.example/nothing/", signal);
	if (!waiter.Wait(30)) {
		printf("FAIL preparePayForUri: no answer\n");
		success = false;
	} else if (waiter.result.ok) {
		std::string transactionId
			= waiter.result.result.Get("transactionId").AsString();
		printf("ok   preparePayForUri on a bogus URI: transaction %s\n",
			transactionId.c_str());
		// these wallet-cores tell the total only through the choices
		client.GetChoicesForPayment(transactionId, signal);
		success &= CallKnown("getChoicesForPayment", waiter);
	} else if (waiter.result.errorCode == kOperationUnknownErrorCode) {
		printf("FAIL preparePayForUri: operation unknown to wallet-core\n");
		success = false;
	} else {
		printf("ok   preparePayForUri on a bogus URI fails: error %lld: %s\n",
			static_cast<long long>(waiter.result.errorCode),
			waiter.result.errorHint.c_str());
	}

	// asking for money, and paying what someone asked for
	client.CheckPeerPullCredit("KUDOS:1", "global", "", signal);
	success &= CallKnown("checkPeerPullCredit", waiter);
	client.PreparePeerPullDebit(
		"taler://pay-pull/invalid.example/NOTHING", signal);
	success &= CallKnown("preparePeerPullDebit", waiter);

	client.StartRefundQuery("txn:payment:NOTHING", signal);
	success &= CallKnown("startRefundQuery", waiter);
	client.ListExchanges(signal);
	success &= Call("listExchanges", waiter, true);
	client.GetWithdrawalDetailsForAmount("https://exchange.invalid/",
		"KUDOS:1", signal);
	success &= CallKnown("getWithdrawalDetailsForAmount", waiter);

	// remembered bank accounts and the most that can go
	client.ListBankAccounts(signal);
	success &= Call("listBankAccounts", waiter, true);
	client.GetMaxDepositAmount("KUDOS", "", signal);
	success &= CallKnown("getMaxDepositAmount", waiter);
	client.GetMaxPeerPushDebitAmount("KUDOS", signal);
	success &= CallKnown("getMaxPeerPushDebitAmount", waiter);

	client.Disconnect();
	printf("%d notifications\n", static_cast<int>(notifications));
	printf(success ? "PASS\n" : "FAILED\n");
	return success ? 0 : 1;
}

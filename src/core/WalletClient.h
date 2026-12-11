/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WALLET_CLIENT_H
#define WALLET_CLIENT_H


#include <pthread.h>

#include <functional>
#include <map>
#include <string>

#include "CoreDefs.h"
#include "JsonValue.h"
#include "WalletTransport.h"


// Envelopes of the GNU Taler wallet-core API (docs.taler.net):
//	request:		{"id", "operation", "args"}
//	response:		{"type": "response", "id", "operation", "result"}
//	error:			{"type": "error", "id", "operation", "error"}
//	notification:	{"type": "notification", "payload"}
struct WalletResult {
								WalletResult();

			bool				ok;
			std::string			operation;
			JsonValue			result;
				// valid when ok
			JsonValue			error;
				// TalerErrorDetail when !ok
			int64				errorCode;
				// error.code, or kTransportErrorCode
			std::string			errorHint;
};


// Error code used when the request never reached wallet-core or the
// transport went away before the answer.
static const int64 kTransportErrorCode = -1;

// TalerErrorCode WALLET_CORE_API_OPERATION_UNKNOWN: the running wallet-core
// is older than the operation (e.g. preparePayForUriV2 on 1.2.x).
static const int64 kOperationUnknownErrorCode = 7007;

// TalerErrorCode WALLET_EXCHANGE_ENTRY_USED: coins or transactions still
// depend on the exchange the wallet was asked to forget.
static const int64 kExchangeInUseErrorCode = 7033;


// Threading: every handler runs on the transport thread. The user
// interface must forward the results to its own looper.
class WalletClient : public TransportSink {
public:
	typedef std::function<void(const WalletResult&)> ResultHandler;
	typedef std::function<void(const JsonValue&)> NotificationHandler;
	typedef std::function<void(const std::string&)> ClosedHandler;

								WalletClient();
	virtual						~WalletClient();

			// Set the handlers before Connect().
			void				SetNotificationHandler(NotificationHandler handler);
			void				SetClosedHandler(ClosedHandler handler);

			// Takes ownership of the transport, also on failure.
			bool				Connect(WalletTransport* transport,
									std::string& _error);
			// Pending requests fail with kTransportErrorCode. Must not be
			// called from inside a handler.
			void				Disconnect();

			// Returns the request id, or an empty string if the request
			// could not be sent (the handler has then already been called).
			std::string			Request(const std::string& operation,
									const JsonValue& arguments,
									ResultHandler handler);

			// Typed helpers. Operation names follow the current wallet-core
			// reference; deprecated variants are avoided on purpose.

			// Must be the first request. allowHttp only for local tests.
			// For an external wallet-core (taler-wallet-cli advanced serve):
			// the CLI already owns its database.
			void				InitWallet(bool allowHttp, ResultHandler handler);
			// For the embedded wallet-core: the "init" operation creates the
			// wallet host. Without a database path the wallet would live in
			// memory only and lose its coins on exit.
			void				InitEmbeddedWallet(const std::string& databasePath,
									bool allowHttp, ResultHandler handler);
			void				Shutdown(ResultHandler handler);
			void				GetVersion(ResultHandler handler);
			void				GetBalances(ResultHandler handler);
			// limit < 0 means newest first.
			void				GetTransactions(int32 limit, ResultHandler handler);
			void				GetTransactionById(const std::string& transactionId,
									ResultHandler handler);
			void				DeleteTransaction(const std::string& transactionId,
									ResultHandler handler);
			void				AbortTransaction(const std::string& transactionId,
									ResultHandler handler);

			void				ListExchanges(ResultHandler handler);
			void				AddExchange(const std::string& uri,
									ResultHandler handler);
			// An exchange by its https URL, as the user types it
			void				AddExchangeUrl(
									const std::string& exchangeBaseUrl,
									ResultHandler handler);
			// Fails with kExchangeInUseErrorCode while coins or
			// transactions depend on the exchange, unless purge is set:
			// then they are deleted too.
			void				DeleteExchange(
									const std::string& exchangeBaseUrl,
									bool purge, ResultHandler handler);
			// Backup: wallet-core writes a copy of its database to
			// <directory>/<stem>.sqlite3 -> {path}; importing a backup
			// replaces the wallet's contents with it.
			void				ExportDbToFile(const std::string& directory,
									const std::string& stem,
									ResultHandler handler);
			void				ImportDbFromFile(const std::string& path,
									ResultHandler handler);
			void				GetExchangeTos(const std::string& exchangeBaseUrl,
									const std::string& language,
									ResultHandler handler);
			void				SetExchangeTosAccepted(
									const std::string& exchangeBaseUrl,
									ResultHandler handler);

			// Payment: PreparePayForUri() -> {transactionId}, then
			// GetTransactionById() until the order is claimed ("dialog"),
			// GetChoicesForPayment() for the status and the total unless
			// the prepare result had them (wallet-core 1.2.x), then
			// ConfirmPay(). ParsePaymentOffer() combines the results.
			void				PreparePayForUri(const std::string& talerPayUri,
									ResultHandler handler);
			void				GetChoicesForPayment(
									const std::string& transactionId,
									ResultHandler handler);

			// Payment from a template (taler://pay-template):
			// CheckPayForTemplate() tells what the user must fill in
			// (ParseTemplateOffer()), PreparePayForTemplate() has the
			// merchant create the order -> {transactionId}, then as above.
			// Each prepare creates a new order: never repeat it on its own.
			void				CheckPayForTemplate(
									const std::string& talerPayTemplateUri,
									ResultHandler handler);
			void				PreparePayForTemplate(
									const std::string& talerPayTemplateUri,
									const std::string& amount,
									const std::string& summary,
									ResultHandler handler);
									// amount, summary: empty to leave out
			// An order with choices (contract v1): pays the one chosen, and
			// only if the total is still what the user saw.
			void				ConfirmPayChoice(const std::string& transactionId,
									int32 choiceIndex,
									const std::string& expectedTotal,
									ResultHandler handler);
			void				ConfirmPay(const std::string& transactionId,
									ResultHandler handler);

			// taler://withdraw-exchange: adds the exchange if needed ->
			// {exchangeBaseUrl, amount?}; the withdrawal itself goes on as
			// a manual one.
			void				PrepareWithdrawExchange(
									const std::string& talerUri,
									ResultHandler handler);

			// Bank withdrawal: prepare -> {transactionId, info}, then
			// confirm with the chosen exchange (and amount if editable).
			void				PrepareBankIntegratedWithdrawal(
									const std::string& talerWithdrawUri,
									ResultHandler handler);
			void				ConfirmWithdrawal(const std::string& transactionId,
									const std::string& exchangeBaseUrl,
									const std::string& amount,
									ResultHandler handler);

			// Withdrawal by a bank transfer the user makes: the fees for an
			// amount, then the withdrawal itself, which waits for the
			// transfer (see BankTransfer).
			void				GetWithdrawalDetailsForAmount(
									const std::string& exchangeBaseUrl,
									const std::string& amount,
									ResultHandler handler);
			void				AcceptManualWithdrawal(
									const std::string& exchangeBaseUrl,
									const std::string& amount,
									ResultHandler handler);

			// Sending money to someone: check -> {type: "ok", amountEffective,
			// maxExpirationDate, ...} or {type: "insufficient-balance"},
			// then initiate -> {transactionId}; the taler://pay-push link
			// for the recipient appears later as the transaction's talerUri.
			void				CheckPeerPushDebit(const std::string& amount,
									ResultHandler handler);
			// expiration: seconds since the epoch; unclaimed money comes
			// back to the wallet after it
			void				InitiatePeerPushDebit(const std::string& amount,
									const std::string& summary, int64 expiration,
									ResultHandler handler);
			void				PreparePeerPushCredit(const std::string& talerUri,
									ResultHandler handler);
			void				ConfirmPeerPushCredit(
									const std::string& transactionId,
									ResultHandler handler);

			// Asking someone for money: check -> {amountRaw, amountEffective,
			// exchangeBaseUrl}, then initiate with that exchange ->
			// {transactionId}; the taler://pay-pull link for the payer
			// appears later as the transaction's talerUri. The scope is the
			// balance's ("exchange" and its URL, or "global"): which
			// exchange may receive the money.
			void				CheckPeerPullCredit(const std::string& amount,
									const std::string& scopeType,
									const std::string& scopeUrl,
									ResultHandler handler);
			void				InitiatePeerPullCredit(const std::string& amount,
									const std::string& summary, int64 expiration,
									const std::string& exchangeBaseUrl,
									ResultHandler handler);
			// Paying what someone asked for: prepare -> {contractTerms,
			// amountRaw, amountEffective, transactionId, exchangeBaseUrl}
			void				PreparePeerPullDebit(const std::string& talerUri,
									ResultHandler handler);
			void				ConfirmPeerPullDebit(
									const std::string& transactionId,
									ResultHandler handler);

			// Transfer to a bank account: which account types the exchanges
			// can pay to -> {wireTypeDetails: [{paymentTargetType,
			// talerBankHostnames}]}, then check (fees) and create.
			void				GetDepositWireTypes(const std::string& currency,
									ResultHandler handler);
			void				CheckDeposit(const std::string& paytoUri,
									const std::string& amount,
									ResultHandler handler);
			void				CreateDepositGroup(const std::string& paytoUri,
									const std::string& amount,
									ResultHandler handler);
			// The most that can be transferred, fees included; paytoUri
			// may be empty, but then the wire fee is not reflected.
			void				GetMaxDepositAmount(const std::string& currency,
									const std::string& paytoUri,
									ResultHandler handler);
			// The most that can be sent with a link -> {rawAmount,
			// effectiveAmount}.
			void				GetMaxPeerPushDebitAmount(
									const std::string& currency,
									ResultHandler handler);

			// Bank accounts the wallet remembers: wallet-core adds those
			// the user withdrew from itself -> {accounts: [{bankAccountId,
			// paytoUri, label, currencies}]}. Adding an account with the
			// same payto URI updates it; replaceId replaces another one.
			void				ListBankAccounts(ResultHandler handler);
			// The whole history. Refreshes are left out unless asked for:
			// what they cost counts in the statistics and the export.
			void				GetAllTransactions(ResultHandler handler,
									bool includeRefreshes = true);
			void				AddBankAccount(const std::string& paytoUri,
									const std::string& label,
									const std::string& currency,
									const std::string& replaceId,
									ResultHandler handler);
			void				ForgetBankAccount(const std::string& id,
									ResultHandler handler);

			// Asks the merchant of a payment whether it granted a refund;
			// one shows up as a refund transaction.
			void				StartRefundQuery(
									const std::string& transactionId,
									ResultHandler handler);
			void				StartRefundQueryForUri(
									const std::string& talerRefundUri,
									ResultHandler handler);

	// TransportSink
	virtual	void				TransportMessage(const std::string& json);
	virtual	void				TransportClosed(const std::string& reason);

private:
			void				_FailAllPending(const std::string& reason);
			// Sends operation; if wallet-core does not know it, retries
			// once with fallbackOperation and the same arguments.
			void				_RequestWithFallback(const std::string& operation,
									const std::string& fallbackOperation,
									const JsonValue& arguments,
									ResultHandler handler);

private:
			typedef std::map<std::string, ResultHandler> HandlerMap;

			WalletTransport*	fTransport;
			NotificationHandler	fNotificationHandler;
			ClosedHandler		fClosedHandler;

			pthread_mutex_t		fLock;
			HandlerMap			fPending;
			uint64				fNextRequestId;
};


#endif	// WALLET_CLIENT_H

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "App.h"

#include <stdlib.h>
#include <string.h>

#include <AboutWindow.h>
#include <Alert.h>
#include <AutoLocker.h>
#include <Catalog.h>
#include <Clipboard.h>
#include <FilePanel.h>
#include <FindDirectory.h>
#include <Invoker.h>
#include <LocaleRoster.h>
#include <MessageRunner.h>
#include <Path.h>

#include <time.h>

#include "Amount.h"
#include "BankAccountsWindow.h"
#include "BankTransferWindow.h"
#include "ConfirmWindow.h"
#include "ConnectionView.h"
#include "DetailsView.h"
#ifdef EW_WITH_EMBEDDED
#include "EmbeddedTransport.h"
#endif
#include "Formatting.h"
#include "JsonValue.h"
#include "MainWindow.h"
#include "DepositWindow.h"
#include "ExchangesWindow.h"
#include "OpenUriWindow.h"
#include "PayTemplateWindow.h"
#include "Payto.h"
#include "SendWindow.h"
#include "ShareLinkWindow.h"
#include "SpendingWindow.h"
#include "ResultForwarder.h"
#include "SocketTransport.h"
#include "TalerUri.h"
#include "TosWindow.h"
#include "WalletMessages.h"
#include "WalletModels.h"
#include "WithdrawAmountWindow.h"
#include "WithdrawWindow.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "App"


static const int32 kTransactionListLimit = -100;
	// negative: the newest transactions first
static const bigtime_t kRefreshDelay = 300000;
	// coalesces bursts of wallet-core notifications
static const int32 kDeleteButton = 1;
	// the delete alert is built as (Cancel, Delete)
static const bigtime_t kPayDetailsRetryDelay = 1000000;
static const int32 kPayDetailsMaxAttempts = 120;
	// newer wallet-cores answer preparePayForUriV2 before they have the
	// order; under slow (emulated) crypto that can take a minute
static const bigtime_t kSendLinkRetryDelay = 1000000;
static const char* const kBackupExtension = ".sqlite3";
	// what exportDbToFile writes and importDbFromFile reads
static const int32 kSendLinkMaxAttempts = 180;
	// the exchange creates the purse; slow under emulation
static const int64 kSecondsPerDay = 24 * 60 * 60;
static const bigtime_t kConnectRetryDelay = 1000000;
static const bigtime_t kReconnectDelay = 3000000;
static const int32 kMaxConnectAttempts = 180;
	// the service needs a while to start, a long one on slow machines
static const int32 kMaxServiceStarts = 3;
	// per Reconnect click, so that a crashing service is not restarted
	// forever


// Fees as the difference of two amounts, or an empty string if there are
// none or they cannot be computed (missing amount, different currencies).
static BString
FeesBetween(const std::string& larger, const std::string& smaller)
{
	Amount first;
	Amount second;
	Amount fees;
	if (!Amount::Parse(larger, first) || !Amount::Parse(smaller, second)
		|| !Amount::Subtract(first, second, fees) || fees.IsZero()) {
		return BString();
	}
	return FormatAmount(fees);
}


App::App()
	:
	BApplication(kAppSignature),
	fWindow(NULL),
	fSocketChosen(false),
	fEmbedded(false),
	fReady(false),
	fInitPending(false),
	fRefreshScheduled(false),
	fBackUpPanel(NULL),
	fRestorePanel(NULL),
	fServiceStarts(0),
	fConnectAttempts(0),
	fRetryScheduled(false)
{
	// Same variable as taler-wallet-cli --wallet-connection.
	const char* socketPath = getenv("TALER_WALLET_CONNECTION");
	fSocketChosen = socketPath != NULL && socketPath[0] != '\0';
	if (fSocketChosen)
		fSocketPath = socketPath;
	else
		fSocketPath = SocketTransport::DefaultSocketPath().c_str();

	// The database taler-wallet-cli uses by default, so that the built-in
	// wallet-core and the wallet service keep the same coins.
	const char* databasePath = getenv("TALER_WALLET_DB");
	if (databasePath != NULL && databasePath[0] != '\0')
		fDatabasePath = databasePath;
	else {
		BPath home;
		if (find_directory(B_USER_DIRECTORY, &home) == B_OK)
			home.Append(".talerwalletdb.sqlite3");
		fDatabasePath = home.Path();
	}
}


App::~App()
{
	fClient.Disconnect();
	delete fBackUpPanel;
	delete fRestorePanel;
}


void
App::ReadyToRun()
{
	fWindow = new MainWindow();
	fWindow->Show();

	BMessenger self(this);
	fClient.SetNotificationHandler(ForwardNotifications(self));
	fClient.SetClosedHandler(ForwardClosed(self));
	_Connect(true);
}


void
App::ArgvReceived(int32 argc, char** argv)
{
	// Launched (or re-invoked, B_SINGLE_LAUNCH) with taler:// URIs. Index 0
	// is normally the program path; the URI check skips it.
	for (int32 i = 0; i < argc; i++) {
		BString uri(argv[i]);
		if (ParseTalerUri(uri.String()).action == TALER_URI_INVALID)
			continue;
		if (fReady)
			_OpenUri(uri);
		else
			fPendingUris.Add(uri);
	}
}


bool
App::QuitRequested()
{
	fClient.Disconnect();
	return BApplication::QuitRequested();
}


void
App::AboutRequested()
{
	BAboutWindow* about = new BAboutWindow(B_TRANSLATE_SYSTEM_NAME("SkeiWallet"),
		kAppSignature);
	about->AddDescription(B_TRANSLATE("A wallet for GNU Taler, the payment "
		"system that keeps buyers private and makes sellers accountable.\n\n"
		"SkeiWallet is the user interface: the coins are kept and signed by "
		"the GNU Taler wallet service running on this computer.\n\n"
		"SkeiWallet is not the digital euro and is not affiliated with the "
		"European Central Bank."));
	about->AddCopyright(2026, "Andrea Bernardi");
	about->AddText(B_TRANSLATE("Distributed under the terms of the MIT "
		"License."));
	about->Show();
}


void
App::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgWalletResult:
			_HandleResult(message);
			break;

		case kMsgWalletNotification:
			_ScheduleRefresh();
			break;

		case kMsgWalletClosed:
			// try again on our own: the service may just have restarted
			fReady = false;
			fInitPending = false;
			fConnectAttempts = 0;
			_SetStatus("");
			_SetConnection(kConnecting,
				B_TRANSLATE("Connection lost, reconnecting…"),
				B_TRANSLATE("Reconnecting to the wallet service…"),
				B_TRANSLATE("The connection to the wallet service was lost."));
			_ScheduleConnectRetry(kReconnectDelay);
			break;

		case kMsgRefresh:
			fRefreshScheduled = false;
			// wallet-core may notify before it answers initWallet: only
			// connect when no attempt is under way
			if (fReady)
				_Refresh();
			else if (!fRetryScheduled && !fInitPending)
				_Connect(true);
			break;

		case kMsgReconnect:
			if (!fReady)
				_Connect(true);
			break;

		case kMsgConnectRetry:
			fRetryScheduled = false;
			if (!fReady)
				_Connect(false);
			break;

		case kMsgShowOpenUriWindow:
			(new OpenUriWindow(BMessenger(this)))->Show();
			break;

		case kMsgPasteUri:
			_PasteUri();
			break;

		case kMsgShowSendWindow:
			_ShowSendWindow();
			break;

		case kMsgSendMoney:
		{
			_SetStatus(B_TRANSLATE("Calculating the fees…"));
			BMessage context(*message);
			fClient.CheckPeerPushDebit(message->GetString("amount", ""),
				_Reply(kRequestCheckSend, &context));
			break;
		}

		case kMsgConfirmSend:
			_SetStatus(B_TRANSLATE("Preparing the link…"));
			fClient.InitiatePeerPushDebit(message->GetString("amount", ""),
				message->GetString("summary", ""),
				message->GetInt64("expiration", 0),
				_Reply(kRequestInitiateSend, message));
			break;

		case kMsgReloadSendLink:
			fClient.GetTransactionById(message->GetString("transactionId", ""),
				_Reply(kRequestSendLink, message));
			break;

		case kMsgShowRequestWindow:
			_ShowRequestWindow();
			break;

		case kMsgRequestMoney:
		{
			_SetStatus(B_TRANSLATE("Calculating the fees…"));
			BMessage context(*message);
			fClient.CheckPeerPullCredit(message->GetString("amount", ""),
				message->GetString("scopeType", ""),
				message->GetString("scopeUrl", ""),
				_Reply(kRequestCheckRequest, &context));
			break;
		}

		case kMsgConfirmRequest:
			_SetStatus(B_TRANSLATE("Preparing the link…"));
			fClient.InitiatePeerPullCredit(message->GetString("amount", ""),
				message->GetString("summary", ""),
				message->GetInt64("expiration", 0),
				message->GetString("exchange", ""),
				_Reply(kRequestInitiateRequest, message));
			break;

		case kMsgConfirmPeerPullDebit:
			_SetStatus(B_TRANSLATE("Paying…"));
			fClient.ConfirmPeerPullDebit(message->GetString("transactionId", ""),
				_Reply(kRequestConfirmPullDebit));
			break;

		case kMsgShowDepositWindow:
			_ShowDepositWindow();
			break;

		case kMsgDepositMoney:
		{
			_SetStatus(B_TRANSLATE("Calculating the fees…"));
			BMessage context(*message);
			fClient.CheckDeposit(message->GetString("payto", ""),
				message->GetString("amount", ""),
				_Reply(kRequestCheckDeposit, &context));
			break;
		}

		case kMsgConfirmDeposit:
			_SetStatus(B_TRANSLATE("Starting the transfer…"));
			fClient.CreateDepositGroup(message->GetString("payto", ""),
				message->GetString("amount", ""),
				_Reply(kRequestCreateDeposit, message));
			break;

		case kMsgAskMaxAmount:
			if (strcmp(message->GetString("kind", ""), "deposit") == 0) {
				fClient.GetMaxDepositAmount(
					message->GetString("currency", ""),
					message->GetString("payto", ""),
					_Reply(kRequestMaxAmount, message));
			} else {
				fClient.GetMaxPeerPushDebitAmount(
					message->GetString("currency", ""),
					_Reply(kRequestMaxAmount, message));
			}
			break;

		case kMsgShowBankAccountsWindow:
			_ShowBankAccountsWindow();
			break;

		case kMsgShowSpendingWindow:
			_ShowSpendingWindow();
			break;

		case kMsgForgetBankAccount:
			fClient.ForgetBankAccount(message->GetString("id", ""),
				_Reply(kRequestForgetBankAccount));
			break;

		case kMsgFlowCancelled:
			_SetStatus("");
			break;

		case kMsgShowWithdrawWindow:
			if (fReady) {
				fClient.ListExchanges(_Reply(kRequestWithdrawExchanges));
			}
			break;

		case kMsgWithdrawManually:
		{
			// first the exchange's terms of service, as for a withdrawal
			// started at the bank
			BMessage context;
			context.AddBool("manual", true);
			context.AddString("exchange", message->GetString("exchange", ""));
			context.AddString("amount", message->GetString("amount", ""));
			_SetStatus(B_TRANSLATE("Asking the exchange…"));
			fClient.GetExchangeTos(message->GetString("exchange", ""),
				_PreferredLanguage().String(),
				_Reply(kRequestWithdrawalTos, &context));
			break;
		}

		case kMsgConfirmManualWithdrawal:
			_SetStatus(B_TRANSLATE("Starting the withdrawal…"));
			fClient.AcceptManualWithdrawal(
				message->GetString("exchange", ""),
				message->GetString("amount", ""),
				_Reply(kRequestAcceptManual));
			break;

		case kMsgShowExchangesWindow:
			_ShowExchangesWindow();
			break;

		case kMsgAddExchange:
			_SetStatus(B_TRANSLATE("Contacting the exchange…"));
			fClient.AddExchangeUrl(message->GetString("exchange", ""),
				_Reply(kRequestAddExchangeUrl));
			break;

		case kMsgShowExchangeTos:
		{
			BMessage context;
			context.AddString("exchange", message->GetString("exchange", ""));
			fClient.GetExchangeTos(message->GetString("exchange", ""),
				_PreferredLanguage().String(),
				_Reply(kRequestExchangeTos, &context));
			break;
		}

		case kMsgAcceptExchangeTos:
			fClient.SetExchangeTosAccepted(message->GetString("exchange", ""),
				_Reply(kRequestAcceptExchangeTos));
			break;

		case kMsgRemoveExchange:
		{
			BMessage context;
			context.AddString("exchange", message->GetString("exchange", ""));
			context.AddBool("purge", message->GetBool("purge", false));
			fClient.DeleteExchange(message->GetString("exchange", ""),
				message->GetBool("purge", false),
				_Reply(kRequestDeleteExchange, &context));
			break;
		}

		case kMsgCheckRefund:
			_SetStatus(B_TRANSLATE("Asking the merchant about refunds…"));
			fClient.StartRefundQuery(message->GetString("transactionId", ""),
				_Reply(kRequestCheckRefund));
			break;

		case kMsgBackUpWallet:
			_ShowBackUpPanel();
			break;

		case kMsgBackUpPathChosen:
		{
			entry_ref directoryRef;
			BString name;
			if (message->FindRef("directory", &directoryRef) != B_OK
				|| message->FindString("name", &name) != B_OK) {
				break;
			}
			BPath directory(&directoryRef);
			// wallet-core adds the extension itself
			if (name.EndsWith(kBackupExtension))
				name.Truncate(name.Length() - strlen(kBackupExtension));
			_SetStatus(B_TRANSLATE("Saving the backup…"));
			fClient.ExportDbToFile(directory.Path(), name.String(),
				_Reply(kRequestExportDb));
			break;
		}

		case kMsgRestoreWallet:
			_ShowRestorePanel();
			break;

		case kMsgRestorePathChosen:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) == B_OK)
				_AskRestore(BPath(&ref).Path());
			break;
		}

		case kMsgRestoreConfirmed:
			if (message->GetInt32("which", 0) != 1)
				break;
			_SetStatus(B_TRANSLATE("Restoring the wallet…"));
			fClient.ImportDbFromFile(message->GetString("path", ""),
				_Reply(kRequestImportDb));
			break;

		case kMsgPurgeConfirmed:
			if (message->GetInt32("which", 0) == 1) {
				BMessage remove(kMsgRemoveExchange);
				remove.AddString("exchange", message->GetString("exchange", ""));
				remove.AddBool("purge", true);
				PostMessage(&remove);
			}
			break;

		case kMsgOpenUri:
			_OpenUri(message->GetString("uri", ""));
			break;

		case kMsgPayTemplate:
			// the merchant creates a new order each time: ask only once
			_SetStatus(B_TRANSLATE("Loading the order…"));
			fClient.PreparePayForTemplate(message->GetString("uri", ""),
				message->GetString("amount", ""),
				message->GetString("summary", ""),
				_Reply(kRequestPreparePay));
			break;

		case kMsgConfirmPay:
			_SetStatus(B_TRANSLATE("Paying…"));
			fClient.ConfirmPay(message->GetString("transactionId", ""),
				_Reply(kRequestConfirmPay));
			break;

		case kMsgAcceptTos:
		{
			// the message carries the pending withdrawal as context
			BMessage context(*message);
			fClient.SetExchangeTosAccepted(message->GetString("exchange", ""),
				_Reply(kRequestAcceptTos, &context));
			break;
		}

		case kMsgWithdrawalAmount:
			_SetStatus(B_TRANSLATE("Asking the exchange…"));
			_CheckWithdrawalTos(*message);
			break;

		case kMsgConfirmWithdrawal:
			_SetStatus(B_TRANSLATE("Starting the withdrawal…"));
			fClient.ConfirmWithdrawal(message->GetString("transactionId", ""),
				message->GetString("exchange", ""),
				message->GetString("amount", ""),
				_Reply(kRequestConfirmWithdrawal));
			break;

		case kMsgConfirmPeerPushCredit:
			_SetStatus(B_TRANSLATE("Accepting the money…"));
			fClient.ConfirmPeerPushCredit(message->GetString("transactionId", ""),
				_Reply(kRequestConfirmPushCredit));
			break;

		case kMsgCancelTransaction:
			_CancelTransaction(message->GetString("transactionId", ""));
			break;

		case kMsgAbortTransaction:
			_SetStatus(B_TRANSLATE("Cancelling the transaction…"));
			fClient.AbortTransaction(message->GetString("transactionId", ""),
				_Reply(kRequestCancel));
			break;

		case kMsgDeleteTransaction:
			_AskDeleteTransaction(message->GetString("transactionId", ""));
			break;

		case kMsgReloadPayDetails:
		{
			BMessage context(*message);
			fClient.GetTransactionById(message->GetString("transactionId", ""),
				_Reply(kRequestPayDetails, &context));
			break;
		}

		case kMsgDeleteConfirmed:
			if (message->GetInt32("which", 0) != kDeleteButton)
				break;
			fClient.DeleteTransaction(message->GetString("transactionId", ""),
				_Reply(kRequestDelete));
			break;

		default:
			BApplication::MessageReceived(message);
			break;
	}
}


// #pragma mark - connection


void
App::_Connect(bool userRequest)
{
	if (userRequest) {
		fServiceStarts = 0;
		fConnectAttempts = 0;
	}
	if (fConnectAttempts == 0) {
		_SetConnection(kConnecting,
			B_TRANSLATE("Connecting to the wallet service…"));
	}

	std::string error;
	if (fClient.Connect(new SocketTransport(fSocketPath.String()), error)) {
		fEmbedded = false;
		fInitPending = true;
		fClient.InitWallet(false, _Reply(kRequestInit));
		return;
	}

#ifdef EW_WITH_EMBEDDED
	// No wallet service answers: run wallet-core inside SkeiWallet. A
	// service that is still starting would use the same database, so it
	// is waited for instead.
	if (!fSocketChosen && !fService.IsRunning()) {
		if (fClient.Connect(new EmbeddedTransport(fDatabasePath.String()),
				error)) {
			fEmbedded = true;
			fInitPending = true;
			fClient.InitWallet(false, _Reply(kRequestInit));
			return;
		}
		_SetConnection(kDisconnected,
			B_TRANSLATE("The built-in wallet could not start"),
			B_TRANSLATE("The built-in wallet could not start"),
			B_TRANSLATE("Click Reconnect to try again."), error.c_str());
		return;
	}
#endif

	// Nothing answers: start the service, unless it is already starting.
	if (!fService.IsRunning()) {
		if (!fService.Find()) {
			_SetConnection(kDisconnected,
				B_TRANSLATE("The wallet service is not installed"),
				B_TRANSLATE("The wallet service is not installed"),
				B_TRANSLATE("SkeiWallet keeps no money itself: the coins are "
					"held by the GNU Taler wallet service, taler-wallet-cli."),
				B_TRANSLATE("Install taler-wallet-cli and Node.js (see the "
					"README), then click Reconnect."));
			return;
		}
		if (fServiceStarts >= kMaxServiceStarts
			|| fService.Start(fSocketPath.String()) != B_OK) {
			BString hint(B_TRANSLATE("Details are in the log file %path%."));
			hint.ReplaceFirst("%path%", fService.LogPath());
			_SetConnection(kDisconnected,
				B_TRANSLATE("The wallet service could not start"),
				B_TRANSLATE("The wallet service could not start"),
				B_TRANSLATE("Click Reconnect to try again."), hint.String());
			return;
		}
		fServiceStarts++;
		fConnectAttempts = 0;
	}

	if (fConnectAttempts >= kMaxConnectAttempts) {
		BString hint(B_TRANSLATE("Details are in the log file %path%."));
		hint.ReplaceFirst("%path%", fService.LogPath());
		_SetConnection(kDisconnected,
			B_TRANSLATE("The wallet service does not answer"),
			B_TRANSLATE("The wallet service does not answer"),
			B_TRANSLATE("It was started but did not become ready. Click "
				"Reconnect to try again."), hint.String());
		return;
	}

	if (fConnectAttempts == 0) {
		_SetConnection(kConnecting,
			B_TRANSLATE("Starting the wallet service…"),
			B_TRANSLATE("Starting the wallet service…"),
			B_TRANSLATE("The GNU Taler wallet service keeps your coins; "
				"SkeiWallet starts it for you."),
			B_TRANSLATE("On a slow computer this can take a minute."));
	}
	fConnectAttempts++;
	_ScheduleConnectRetry(kConnectRetryDelay);
}


void
App::_ScheduleConnectRetry(bigtime_t delay)
{
	if (fRetryScheduled)
		return;
	fRetryScheduled = true;
	BMessage retry(kMsgConnectRetry);
	BMessageRunner::StartSending(BMessenger(this), &retry, delay, 1);
}


void
App::_HandleInit(const JsonValue& result)
{
	fReady = true;
	fInitPending = false;
	fConnectAttempts = 0;
	BString text(fEmbedded
		? B_TRANSLATE("Built-in wallet ready (version %version%)")
		: B_TRANSLATE("Connected to the wallet service (version %version%)"));
	text.ReplaceFirst("%version%",
		result.Get("versionInfo").Get("implementationSemver").AsString().c_str());
	_SetConnection(kConnected, text.String());

	_Refresh();

	for (int32 i = 0; i < fPendingUris.CountStrings(); i++)
		_OpenUri(fPendingUris.StringAt(i));
	fPendingUris.MakeEmpty();
}


void
App::_Refresh()
{
	fClient.GetBalances(_Reply(kRequestBalances));
	fClient.GetTransactions(kTransactionListLimit, _Reply(kRequestTransactions));
	_RefreshExchanges();
	_RefreshSpending();
}


void
App::_RefreshExchanges()
{
	if (fReady && fExchangesWindow.IsValid())
		fClient.ListExchanges(_Reply(kRequestExchanges));
}


void
App::_ScheduleRefresh()
{
	if (fRefreshScheduled)
		return;
	fRefreshScheduled = true;
	BMessage refresh(kMsgRefresh);
	BMessageRunner::StartSending(BMessenger(this), &refresh, kRefreshDelay, 1);
}


// #pragma mark - links


void
App::_PasteUri()
{
	BString text;
	{
		AutoLocker<BClipboard> locker(be_clipboard);
		if (!locker.IsLocked())
			return;
		BMessage* clip = be_clipboard->Data();
		const char* data = NULL;
		ssize_t size = 0;
		if (clip != NULL && clip->FindData("text/plain", B_MIME_TYPE,
				reinterpret_cast<const void**>(&data), &size) == B_OK) {
			text.SetTo(data, size);
		}
	}
	text.Trim();
	_OpenUri(text);
}


void
App::_OpenUri(const BString& text)
{
	TalerUri uri = ParseTalerUri(text.String());
	if (uri.action == TALER_URI_INVALID) {
		_ShowInfo(B_TRANSLATE("Not a Taler link"),
			B_TRANSLATE("The text is not a Taler link. Taler links start "
				"with \"taler://\"."));
		return;
	}
	if (!fReady) {
		fPendingUris.Add(text);
		_SetStatus(B_TRANSLATE("The link will be opened once the wallet "
			"service is connected."));
		return;
	}

	const std::string& normalized = uri.normalized;
	switch (uri.action) {
		case TALER_URI_PAY:
			_SetStatus(B_TRANSLATE("Loading the order…"));
			fClient.PreparePayForUri(normalized, _Reply(kRequestPreparePay));
			break;
		case TALER_URI_PAY_TEMPLATE:
		{
			_SetStatus(B_TRANSLATE("Loading the order…"));
			BMessage context;
			context.AddString("uri", normalized.c_str());
			fClient.CheckPayForTemplate(normalized,
				_Reply(kRequestCheckTemplate, &context));
			break;
		}
		case TALER_URI_WITHDRAW_EXCHANGE:
			_SetStatus(B_TRANSLATE("Asking the exchange…"));
			fClient.PrepareWithdrawExchange(normalized,
				_Reply(kRequestWithdrawExchange));
			break;
		case TALER_URI_WITHDRAW:
			_SetStatus(B_TRANSLATE("Contacting the bank…"));
			fClient.PrepareBankIntegratedWithdrawal(normalized,
				_Reply(kRequestPrepareWithdrawal));
			break;
		case TALER_URI_PAY_PUSH:
			_SetStatus(B_TRANSLATE("Checking the transfer…"));
			fClient.PreparePeerPushCredit(normalized,
				_Reply(kRequestPreparePushCredit));
			break;
		case TALER_URI_PAY_PULL:
			_SetStatus(B_TRANSLATE("Loading the payment request…"));
			fClient.PreparePeerPullDebit(normalized,
				_Reply(kRequestPreparePullDebit));
			break;
		case TALER_URI_REFUND:
			_SetStatus(B_TRANSLATE("Requesting the refund…"));
			fClient.StartRefundQueryForUri(normalized, _Reply(kRequestRefund));
			break;
		case TALER_URI_ADD_EXCHANGE:
			fClient.AddExchange(normalized, _Reply(kRequestAddExchange));
			break;
		default:
			_ShowInfo(B_TRANSLATE("Not supported yet"),
				B_TRANSLATE("This kind of Taler link is not supported by this "
					"version of SkeiWallet."));
			break;
	}
}


// #pragma mark - results


WalletClient::ResultHandler
App::_Reply(int32 request, const BMessage* context)
{
	BMessage message(kMsgWalletResult);
	if (context != NULL)
		message = *context;
	message.what = kMsgWalletResult;

	// A context is often the result message of the previous step: drop its
	// result fields, or GetBool("ok") and friends would read the old ones.
	static const char* kResultFields[] = {
		"request", "ok", "result", "code", "hint", "which",
		"sourceDatabaseRetained"
	};
	for (size_t i = 0; i < sizeof(kResultFields) / sizeof(kResultFields[0]); i++)
		message.RemoveName(kResultFields[i]);

	message.AddInt32("request", request);
	return ForwardResult(BMessenger(this), message);
}


void
App::_HandleResult(BMessage* message)
{
	int32 request = message->GetInt32("request", 0);

	if (!message->GetBool("ok", false)) {
		_SetStatus("");
		switch (request) {
			case kRequestInit:
				fReady = false;
				fInitPending = false;
				if (message->GetInt64("code", 0) == kTransportErrorCode) {
					// dropped while starting up: the closed handler
					// already schedules a new attempt
					break;
				}
				_SetConnection(kDisconnected,
					B_TRANSLATE("The wallet service could not start"),
					B_TRANSLATE("The wallet service could not start"),
					ErrorExplanation(message->GetInt64("code", 0)).String(),
					message->GetString("hint", ""));
				break;
			case kRequestBalances:
			case kRequestTransactions:
				// they repeat often: the status bar is enough
				_SetStatus(B_TRANSLATE("The wallet could not be updated."));
				break;
			case kRequestCancelLookup:
			case kRequestCancel:
				// the transaction stays listed, the user can retry from
				// its details
				_Refresh();
				break;
			case kRequestPayChoices:
				// without the choices neither the total nor the balance
				// check is known: do not offer to pay
				_ShowError(B_TRANSLATE("Payment"), message);
				_CancelTransaction(message->GetString("transactionId", ""));
				break;
			case kRequestPreparePay:
			case kRequestPayDetails:
			case kRequestCheckTemplate:
				_ShowError(B_TRANSLATE("Payment"), message);
				break;
			case kRequestConfirmPay:
				_ShowError(B_TRANSLATE("Payment"), message);
				_Refresh();
				break;
			case kRequestPrepareWithdrawal:
			case kRequestWithdrawalTos:
			case kRequestAcceptTos:
			case kRequestConfirmWithdrawal:
			case kRequestWithdrawExchanges:
			case kRequestWithdrawExchange:
			case kRequestManualDetails:
			case kRequestBankTransfer:
				_ShowError(B_TRANSLATE("Withdrawal"), message);
				break;
			case kRequestAcceptManual:
				_ShowError(B_TRANSLATE("Withdrawal"), message);
				_Refresh();
				break;
			case kRequestSendLink:
				if (message->GetBool("asking", false)) {
					_ShowError(B_TRANSLATE("Request money"), message);
					_Refresh();
					break;
				}
				// fall through
			case kRequestCheckSend:
			case kRequestInitiateSend:
				_ShowError(B_TRANSLATE("Send money"), message);
				_Refresh();
				break;
			case kRequestCheckRequest:
			case kRequestInitiateRequest:
				_ShowError(B_TRANSLATE("Request money"), message);
				_Refresh();
				break;
			case kRequestPreparePullDebit:
			case kRequestConfirmPullDebit:
				_ShowError(B_TRANSLATE("Payment request"), message);
				_Refresh();
				break;
			case kRequestDeleteExchange:
				if (message->GetInt64("code", 0) == kExchangeInUseErrorCode
					&& !message->GetBool("purge", false)) {
					_AskPurgeExchange(message->GetString("exchange", ""));
					break;
				}
				// fall through
			case kRequestAddExchangeUrl:
			case kRequestExchangeTos:
			case kRequestAcceptExchangeTos:
				_ShowError(B_TRANSLATE("Exchanges"), message);
				_RefreshExchanges();
				break;
			case kRequestCheckRefund:
				_ShowError(B_TRANSLATE("Refund"), message);
				break;
			case kRequestExchanges:
				// refreshed after every change: an alert each time would
				// never end; the window keeps the list it has
				break;
			case kRequestExportDb:
				_ShowError(B_TRANSLATE("Back up the wallet"), message);
				break;
			case kRequestImportDb:
				_ShowError(B_TRANSLATE("Restore the wallet"), message,
					message->GetBool("sourceDatabaseRetained", false)
						? B_TRANSLATE("The wallet service could not restore "
							"the backup. This wallet was not changed.")
						: B_TRANSLATE("The wallet service could not restore "
							"the backup. The balance and the history show "
							"what this wallet holds now."));
				_Refresh();
				break;
			case kRequestWireTypes:
			case kRequestCheckDeposit:
			case kRequestCreateDeposit:
				_ShowError(B_TRANSLATE("Transfer to a bank account"),
					message);
				_Refresh();
				break;
			case kRequestDepositAccounts:
				// the accounts are a convenience: without them the user
				// types the account
				_SetStatus("");
				_ShowDepositWindow(message, JsonValue());
				break;
			case kRequestMaxAmount:
			{
				BMessage answer(kMsgMaxAmount);
				answer.AddString("error", B_TRANSLATE("The wallet service "
					"could not calculate the amount."));
				_AnswerWindow(message, answer);
				break;
			}
			case kRequestAddBankAccount:
				// the transfer itself has started
				_SetStatus(B_TRANSLATE("Transfer started, but the account "
					"could not be remembered."));
				break;
			case kRequestBankAccounts:
			case kRequestForgetBankAccount:
				_ShowError(B_TRANSLATE("Bank accounts"), message);
				break;
			case kRequestSpending:
			{
				// it repeats with every refresh: the window says it
				BMessage update(kMsgSpendingUpdated);
				update.AddBool("error", true);
				fSpendingWindow.SendMessage(&update);
				break;
			}
			default:
				_ShowError(B_TRANSLATE("SkeiWallet"), message);
				break;
		}
		return;
	}

	JsonValue result;
	JsonValue::Parse(message->GetString("result", "{}"), result);

	switch (request) {
		case kRequestInit:
			_HandleInit(result);
			break;

		case kRequestBalances:
		case kRequestTransactions:
		{
			if (request == kRequestBalances)
				ParseBalances(result, fBalances);
			BMessage update(request == kRequestBalances
				? kMsgBalancesUpdated : kMsgTransactionsUpdated);
			update.AddString("result", message->GetString("result", "{}"));
			fWindow->PostMessage(&update);
			break;
		}

		case kRequestPreparePay:
		{
			// the details come from the transaction; the prepare status
			// tells whether the balance suffices
			BMessage context;
			context.AddString("transactionId",
				result.Get("transactionId").AsString().c_str());
			context.AddString("status", result.Get("status").AsString().c_str());
			context.AddInt32("attempt", 0);
			fClient.GetTransactionById(result.Get("transactionId").AsString(),
				_Reply(kRequestPayDetails, &context));
			break;
		}
		case kRequestPayDetails:
		{
			// still claiming the order from the merchant: ask again shortly
			const JsonValue& state = result.Get("txState");
			int32 attempt = message->GetInt32("attempt", 0);
			if (state.Get("major").AsString() == "pending"
				&& attempt < kPayDetailsMaxAttempts) {
				BMessage reload(kMsgReloadPayDetails);
				reload.AddString("transactionId",
					message->GetString("transactionId", ""));
				reload.AddString("status", message->GetString("status", ""));
				reload.AddInt32("attempt", attempt + 1);
				BMessageRunner::StartSending(BMessenger(this), &reload,
					kPayDetailsRetryDelay, 1);
				break;
			}
			// wallet-core after 1.2.x tells the status and the total only
			// through the choices
			if (state.Get("major").AsString() == "dialog"
				&& message->GetString("status", "")[0] == '\0') {
				BMessage context;
				context.AddString("transactionId",
					message->GetString("transactionId", ""));
				context.AddString("transaction", result.Serialize().c_str());
				fClient.GetChoicesForPayment(
					result.Get("transactionId").AsString(),
					_Reply(kRequestPayChoices, &context));
				break;
			}
			_SetStatus("");
			_HandlePayDetails(message, result, JsonValue());
			break;
		}
		case kRequestPayChoices:
		{
			JsonValue transaction;
			JsonValue::Parse(message->GetString("transaction", ""),
				transaction);
			_SetStatus("");
			_HandlePayDetails(message, transaction, result);
			break;
		}
		case kRequestConfirmPay:
			if (result.Get("type").AsString() == "done")
				_SetStatus(B_TRANSLATE("Payment completed."));
			else
				_SetStatus(B_TRANSLATE("The payment is being processed."));
			_Refresh();
			break;

		case kRequestPrepareWithdrawal:
			_SetStatus("");
			_HandlePrepareWithdrawal(result);
			break;

		case kRequestCheckSend:
			_SetStatus("");
			_HandleCheckSend(message, result);
			break;
		case kRequestCheckRequest:
			_SetStatus("");
			_HandleCheckRequest(message, result);
			break;
		case kRequestInitiateSend:
		case kRequestInitiateRequest:
		{
			// the link exists once the exchange has the money: wait for it
			BMessage reload(*message);
			reload.what = kMsgReloadSendLink;
			reload.RemoveName("request");
			reload.RemoveName("ok");
			reload.RemoveName("result");
			reload.AddString("transactionId",
				result.Get("transactionId").AsString().c_str());
			reload.AddInt32("attempt", 0);
			reload.AddBool("asking", request == kRequestInitiateRequest);
			fClient.GetTransactionById(result.Get("transactionId").AsString(),
				_Reply(kRequestSendLink, &reload));
			_Refresh();
			break;
		}
		case kRequestSendLink:
			_HandleSendLink(message, result);
			break;

		case kRequestWireTypes:
			_SetStatus("");
			_HandleWireTypes(message, result);
			break;
		case kRequestCheckDeposit:
			_SetStatus("");
			_HandleCheckDeposit(message, result);
			break;
		case kRequestCreateDeposit:
			_SetStatus(B_TRANSLATE("Transfer started."));
			_Refresh();
			if (message->GetBool("remember", false)) {
				fClient.AddBankAccount(message->GetString("payto", ""),
					message->GetString("holder", ""),
					message->GetString("currency", ""),
					message->GetString("replaceId", ""),
					_Reply(kRequestAddBankAccount));
			}
			break;
		case kRequestDepositAccounts:
			_SetStatus("");
			_ShowDepositWindow(message, result);
			break;
		case kRequestMaxAmount:
		{
			std::string amount
				= strcmp(message->GetString("kind", ""), "deposit") == 0
					? MaxDepositAmount(result)
					: result.Get("rawAmount").AsString();
			BMessage answer(kMsgMaxAmount);
			answer.AddString("amount", amount.c_str());
			_AnswerWindow(message, answer);
			break;
		}
		case kRequestAddBankAccount:
			_RefreshBankAccounts();
			break;
		case kRequestBankAccounts:
		{
			if (!fBankAccountsWindow.IsValid())
				break;
			BMessage update(kMsgBankAccountsUpdated);
			update.AddString("result", message->GetString("result", "{}"));
			fBankAccountsWindow.SendMessage(&update);
			break;
		}
		case kRequestForgetBankAccount:
			_RefreshBankAccounts();
			break;
		case kRequestSpending:
		{
			if (!fSpendingWindow.IsValid())
				break;
			// refreshes are frequent: redraw only what changed
			BString result(message->GetString("result", "{}"));
			for (size_t i = 0; i < fBalances.size(); i++)
				result << "\n" << fBalances[i].currency.c_str();
			if (result == fSpendingResult)
				break;
			fSpendingResult = result;
			BMessage update(kMsgSpendingUpdated);
			update.AddString("result", message->GetString("result", "{}"));
			for (size_t i = 0; i < fBalances.size(); i++)
				update.AddString("currency", fBalances[i].currency.c_str());
			fSpendingWindow.SendMessage(&update);
			break;
		}
		case kRequestWithdrawalTos:
			_HandleWithdrawalTos(message, result);
			break;
		case kRequestAcceptTos:
			if (message->GetBool("manual", false))
				_CheckManualWithdrawal(message);
			else
				_AskConfirmWithdrawal(message);
			break;
		case kRequestWithdrawExchanges:
			_SetStatus("");
			_HandleWithdrawExchanges(message, result);
			break;
		case kRequestCheckTemplate:
			_SetStatus("");
			_HandleCheckTemplate(message, result);
			break;
		case kRequestWithdrawExchange:
		{
			// wallet-core added the exchange if it was new: offer a
			// withdrawal by bank transfer from it
			BMessage context;
			context.AddString("exchange",
				result.Get("exchangeBaseUrl").AsString().c_str());
			context.AddString("amount",
				result.Get("amount").AsString().c_str());
			fClient.ListExchanges(_Reply(kRequestWithdrawExchanges,
				&context));
			break;
		}
		case kRequestManualDetails:
			_SetStatus("");
			_AskConfirmManualWithdrawal(message, result);
			break;
		case kRequestAcceptManual:
			_SetStatus(B_TRANSLATE("Withdrawal started."));
			_Refresh();
			// the transaction has the details of the transfer to make
			fClient.GetTransactionById(
				result.Get("transactionId").AsString(),
				_Reply(kRequestBankTransfer));
			break;
		case kRequestBankTransfer:
		{
			TransactionSummary transaction;
			if (ParseTransaction(result, transaction)
				&& !transaction.transfer.payto.empty()) {
				(new BankTransferWindow(transaction))->Show();
			}
			break;
		}
		case kRequestConfirmWithdrawal:
			// what is left to do (confirming at the bank) is shown in the
			// transaction's status
			_SetStatus(B_TRANSLATE("Withdrawal started."));
			_Refresh();
			break;

		case kRequestPreparePushCredit:
			_SetStatus("");
			_HandlePreparePushCredit(result);
			break;
		case kRequestConfirmPushCredit:
			_SetStatus(B_TRANSLATE("The money is being received."));
			_Refresh();
			break;

		case kRequestPreparePullDebit:
			_SetStatus("");
			_HandlePreparePullDebit(result);
			break;
		case kRequestConfirmPullDebit:
			_SetStatus(B_TRANSLATE("Payment sent."));
			_Refresh();
			break;

		case kRequestRefund:
			_SetStatus(B_TRANSLATE("Refund requested."));
			_Refresh();
			break;
		case kRequestAddExchange:
			_SetStatus(B_TRANSLATE("Exchange added."));
			_RefreshExchanges();
			break;

		case kRequestExportDb:
		{
			_SetStatus("");
			BString text(B_TRANSLATE("The backup was saved as %path%.\n\n"
				"It contains the coins of this wallet: whoever has the file "
				"can spend them, so keep it in a safe place. Money spent "
				"after the backup cannot be spent again by restoring it."));
			text.ReplaceFirst("%path%",
				result.Get("path").AsString().c_str());
			_ShowInfo(B_TRANSLATE("Back up the wallet"), text.String());
			break;
		}
		case kRequestCheckRefund:
			// a refund, if any, arrives as a transaction of its own
			_SetStatus(B_TRANSLATE("The merchant was asked about refunds."));
			_Refresh();
			break;
		case kRequestImportDb:
			_SetStatus(B_TRANSLATE("Wallet restored."));
			_Refresh();
			break;

		case kRequestExchanges:
		{
			if (!fExchangesWindow.IsValid())
				break;
			BMessage update(kMsgExchangesUpdated);
			update.AddString("result", message->GetString("result", "{}"));
			fExchangesWindow.SendMessage(&update);
			break;
		}
		case kRequestAddExchangeUrl:
			_SetStatus(B_TRANSLATE("Exchange added."));
			_RefreshExchanges();
			break;
		case kRequestExchangeTos:
			_HandleExchangeTos(message, result);
			break;
		case kRequestAcceptExchangeTos:
			_RefreshExchanges();
			break;
		case kRequestDeleteExchange:
			_SetStatus(B_TRANSLATE("Exchange removed."));
			_RefreshExchanges();
			_Refresh();
			break;

		case kRequestCancelLookup:
			_HandleCancelLookup(result);
			break;
		case kRequestCancel:
			_SetStatus(B_TRANSLATE("Transaction cancelled."));
			_Refresh();
			break;
		case kRequestDelete:
			_SetStatus(B_TRANSLATE("Transaction deleted."));
			_Refresh();
			break;
	}
}


// #pragma mark - payment


void
App::_HandlePayDetails(const BMessage* message, const JsonValue& transaction,
	const JsonValue& choices)
{
	PaymentOffer offer;
	ParsePaymentOffer(transaction, message->GetString("status", ""), choices,
		offer);
	BString transactionId(offer.transactionId.c_str());
	BString status(offer.status.c_str());

	if (status == "already-confirmed" || offer.stateMajor == "done") {
		_ShowInfo(B_TRANSLATE("Payment"),
			B_TRANSLATE("This order has already been paid with this wallet."));
		return;
	}
	if (offer.stateMajor != "dialog") {
		// failed, expired or aborted while fetching the order
		_ShowInfo(B_TRANSLATE("Payment"),
			B_TRANSLATE("The order could not be loaded from the merchant. "
				"Check the payment link, or ask the merchant for a new one."));
		return;
	}
	if (offer.choiceCount > 1) {
		// orders that let the buyer choose (contract v1): never pay a
		// choice the user did not see
		_ShowInfo(B_TRANSLATE("Not supported yet"),
			B_TRANSLATE("This kind of Taler link is not supported by this "
				"version of SkeiWallet."));
		_CancelTransaction(transactionId.String());
		return;
	}

	BString merchant(offer.merchant.c_str());
	if (merchant.IsEmpty())
		merchant = B_TRANSLATE("The merchant");
	BString summary(offer.summary.c_str());
	std::string price = offer.price;
	std::string total = offer.total;

	if (status == "insufficient-balance") {
		BString text(B_TRANSLATE("%merchant% asks for %amount%, which is more "
			"than this wallet can pay at the moment.\n\nWithdraw more money "
			"from your bank, then open the payment link again."));
		text.ReplaceFirst("%merchant%", merchant);
		text.ReplaceFirst("%amount%", FormatAmountString(price));
		_ShowInfo(B_TRANSLATE("Payment"), text.String());
		_CancelTransaction(transactionId.String());
		return;
	}
	if (total.empty()) {
		// never ask the user to pay an amount wallet-core did not confirm
		_ShowInfo(B_TRANSLATE("Payment"),
			B_TRANSLATE("The order could not be loaded from the merchant. "
				"Check the payment link, or ask the merchant for a new one."));
		_CancelTransaction(transactionId.String());
		return;
	}

	BString intro(B_TRANSLATE("%merchant% asks you to pay for this order. "
		"Please check the details before you confirm."));
	intro.ReplaceFirst("%merchant%", merchant);

	BMessage confirm(kMsgConfirmPay);
	confirm.AddString("transactionId", transactionId);
	BMessage cancel(kMsgCancelTransaction);
	cancel.AddString("transactionId", transactionId);

	ConfirmWindow* window = new ConfirmWindow(B_TRANSLATE("Payment"),
		B_TRANSLATE("Confirm payment"), intro.String(), BMessenger(this),
		confirm, cancel);
	DetailsView* details = window->Details();
	details->AddRow(B_TRANSLATE("Merchant:"), merchant.String());
	if (!summary.IsEmpty())
		details->AddRow(B_TRANSLATE("Order:"), summary.String());
	details->AddSeparator();
	details->AddRow(B_TRANSLATE("Price:"), FormatAmountString(price).String());
	BString fees = FeesBetween(total, price);
	if (!fees.IsEmpty())
		details->AddRow(B_TRANSLATE("Fees:"), fees.String());
	details->AddTotalRow(B_TRANSLATE("Total:"),
		FormatAmountString(total).String());

	BString button(B_TRANSLATE("Pay %amount%"));
	button.ReplaceFirst("%amount%", FormatAmountString(total));
	window->SetConfirmLabel(button.String());
	window->SetNote(B_TRANSLATE("The money is paid from the coins in this "
		"wallet. The merchant does not learn who you are."));
	window->Go();
}


// #pragma mark - withdrawal


void
App::_HandlePrepareWithdrawal(const JsonValue& result)
{
	BankWithdrawal withdrawal;
	if (!ParseBankWithdrawal(result, withdrawal)) {
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("The details of this withdrawal could not be "
				"loaded."));
		return;
	}
	if (withdrawal.status == "confirmed" || withdrawal.status == "aborted") {
		_ShowInfo(B_TRANSLATE("Withdrawal"), withdrawal.status == "confirmed"
			? B_TRANSLATE("This withdrawal has already been confirmed.")
			: B_TRANSLATE("The bank has cancelled this withdrawal."));
		return;
	}

	const char* transactionId = withdrawal.transactionId.c_str();
	if (withdrawal.exchange.empty()) {
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("The bank did not name an exchange for this "
				"withdrawal, so it cannot be completed."));
		_CancelTransaction(transactionId);
		return;
	}
	if (withdrawal.askAmount) {
		_SetStatus("");
		(new WithdrawAmountWindow(BMessenger(this), withdrawal))->Show();
		return;
	}
	if (withdrawal.amount.empty()) {
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("Choose the amount on your bank's website first, then "
				"open the link again."));
		_CancelTransaction(transactionId);
		return;
	}

	BMessage context;
	context.AddString("transactionId", transactionId);
	context.AddString("exchange", withdrawal.exchange.c_str());
	context.AddString("amount", withdrawal.amount.c_str());
	context.AddString("wireFee", withdrawal.wireFee.c_str());
	_CheckWithdrawalTos(context);
}


void
App::_CheckWithdrawalTos(const BMessage& context)
{
	fClient.GetExchangeTos(context.GetString("exchange", ""),
		_PreferredLanguage().String(),
		_Reply(kRequestWithdrawalTos, &context));
}


void
App::_HandleWithdrawalTos(BMessage* message, const JsonValue& result)
{
	bool manual = message->GetBool("manual", false);
	std::string tosStatus = result.Get("tosStatus").AsString();
	if (tosStatus == "accepted" || tosStatus == "missing-tos") {
		if (manual)
			_CheckManualWithdrawal(message);
		else
			_AskConfirmWithdrawal(message);
		return;
	}

	_SetStatus("");
	BMessage accept(*message);
	accept.what = kMsgAcceptTos;
	// a withdrawal started at the bank exists already and is cancelled;
	// a manual one does not exist yet
	BMessage decline(manual ? kMsgFlowCancelled : kMsgCancelTransaction);
	if (!manual) {
		decline.AddString("transactionId",
			message->GetString("transactionId", ""));
	}
	BString intro(B_TRANSLATE("This is the first time you use the exchange "
		"%exchange%. Please read and accept its terms of service to continue "
		"the withdrawal."));
	intro.ReplaceFirst("%exchange%",
		HostOf(message->GetString("exchange", "")));
	TosWindow* window = new TosWindow(intro.String(),
		result.Get("content").AsString().c_str(),
		B_TRANSLATE("Accept and continue"), B_TRANSLATE("Decline"),
		BMessenger(this), accept, decline);
	window->Show();
}


void
App::_AskConfirmWithdrawal(const BMessage* context)
{
	_SetStatus("");
	std::string amount = context->GetString("amount", "");
	BString exchange = HostOf(context->GetString("exchange", ""));

	BMessage confirm(*context);
	confirm.what = kMsgConfirmWithdrawal;
	confirm.RemoveName("which");
	BMessage cancel(kMsgCancelTransaction);
	cancel.AddString("transactionId", context->GetString("transactionId", ""));

	ConfirmWindow* window = new ConfirmWindow(B_TRANSLATE("Withdrawal"),
		B_TRANSLATE("Withdraw from your bank"),
		B_TRANSLATE("Your bank will transfer this amount to the exchange, "
			"which then issues the corresponding coins to this wallet."),
		BMessenger(this), confirm, cancel);
	DetailsView* details = window->Details();
	details->AddRow(B_TRANSLATE("Exchange:"), exchange.String());
	details->AddSeparator();
	BString wireFee(context->GetString("wireFee", ""));
	Amount fee;
	if (Amount::Parse(wireFee.String(), fee) && !fee.IsZero()) {
		details->AddRow(B_TRANSLATE("Bank transfer fee:"),
			FormatAmount(fee).String());
	}
	details->AddTotalRow(B_TRANSLATE("Amount:"),
		FormatAmountString(amount).String());

	BString button(B_TRANSLATE("Withdraw %amount%"));
	button.ReplaceFirst("%amount%", FormatAmountString(amount));
	window->SetConfirmLabel(button.String());
	window->SetNote(B_TRANSLATE("The exchange may keep a small fee: the "
		"amount credited is shown in the transaction once it is complete."));
	window->Go();
}


void
App::_HandleWithdrawExchanges(const BMessage* message, const JsonValue& result)
{
	// from a taler://withdraw-exchange link: the exchange to withdraw from
	std::string linked = message->GetString("exchange", "");

	std::vector<ExchangeSummary> exchanges;
	ParseExchanges(result, exchanges);
	// an exchange that was never reached has no currency yet
	std::vector<ExchangeSummary> usable;
	for (size_t i = 0; i < exchanges.size(); i++) {
		if (!exchanges[i].currency.empty())
			usable.push_back(exchanges[i]);
	}
	bool linkedUsable = false;
	for (size_t i = 0; i < usable.size(); i++) {
		if (usable[i].baseUrl == linked)
			linkedUsable = true;
	}
	if (!linked.empty() && !linkedUsable) {
		// never offer another exchange than the link's
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("The exchange named in this link could not be "
				"reached. Try again later, or ask for a new link."));
		return;
	}
	if (usable.empty()) {
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("To withdraw by bank transfer, first add an exchange "
				"in Wallet ▸ Exchanges."));
		return;
	}
	(new WithdrawWindow(BMessenger(this), usable, linked,
		message->GetString("amount", "")))->Show();
}


void
App::_HandleCheckTemplate(const BMessage* message, const JsonValue& result)
{
	TemplateOffer offer;
	if (!ParseTemplateOffer(result, offer) || !offer.supported
		|| (offer.askAmount && offer.currency.empty())) {
		// carts, paywalls and choices: refused before any order exists
		_ShowInfo(B_TRANSLATE("Not supported yet"),
			B_TRANSLATE("This kind of Taler link is not supported by this "
				"version of SkeiWallet."));
		return;
	}

	const char* uri = message->GetString("uri", "");
	if (!offer.askAmount && !offer.askSummary) {
		// nothing to fill in: the order dialog shows everything
		BMessage pay(kMsgPayTemplate);
		pay.AddString("uri", uri);
		pay.AddString("amount", "");
		pay.AddString("summary", "");
		PostMessage(&pay);
		return;
	}
	(new PayTemplateWindow(BMessenger(this), uri, offer))->Show();
}


void
App::_CheckManualWithdrawal(const BMessage* context)
{
	BMessage request;
	request.AddBool("manual", true);
	request.AddString("exchange", context->GetString("exchange", ""));
	request.AddString("amount", context->GetString("amount", ""));
	_SetStatus(B_TRANSLATE("Asking the exchange…"));
	fClient.GetWithdrawalDetailsForAmount(context->GetString("exchange", ""),
		context->GetString("amount", ""),
		_Reply(kRequestManualDetails, &request));
}


void
App::_AskConfirmManualWithdrawal(const BMessage* context,
	const JsonValue& result)
{
	std::string exchange = context->GetString("exchange", "");
	std::string raw = result.Get("amountRaw").AsString();
	std::string effective = result.Get("amountEffective").AsString();
	if (raw.empty())
		raw = context->GetString("amount", "");
	if (effective.empty())
		effective = raw;

	BMessage confirm(kMsgConfirmManualWithdrawal);
	confirm.AddString("exchange", exchange.c_str());
	confirm.AddString("amount", raw.c_str());
	BMessage cancel(kMsgFlowCancelled);

	ConfirmWindow* window = new ConfirmWindow(
		B_TRANSLATE("Withdraw by bank transfer"),
		B_TRANSLATE("Confirm the withdrawal"),
		B_TRANSLATE("Next you transfer the amount from your bank account to "
			"the exchange, which then issues the coins to this wallet."),
		BMessenger(this), confirm, cancel);
	DetailsView* details = window->Details();
	details->AddRow(B_TRANSLATE("Exchange:"), HostOf(exchange).String());
	details->AddSeparator();
	details->AddRow(B_TRANSLATE("You transfer:"),
		FormatAmountString(raw).String());
	BString fees = FeesBetween(raw, effective);
	if (!fees.IsEmpty())
		details->AddRow(B_TRANSLATE("Fees:"), fees.String());
	details->AddTotalRow(B_TRANSLATE("You receive:"),
		FormatAmountString(effective).String());

	BString button(B_TRANSLATE("Withdraw %amount%"));
	button.ReplaceFirst("%amount%", FormatAmountString(raw));
	window->SetConfirmLabel(button.String());
	window->SetNote(result.Get("kycRequired").AsBool(false)
		? B_TRANSLATE("The exchange will ask you to verify your identity "
			"before it issues the coins.")
		: B_TRANSLATE("Next you get the details for the bank transfer."));
	window->Go();
}


// #pragma mark - money received


void
App::_HandlePreparePushCredit(const JsonValue& result)
{
	std::string raw = result.Get("amountRaw").AsString();
	std::string effective = result.Get("amountEffective").AsString();
	if (effective.empty())
		effective = raw;
	BString summary(result.Get("contractTerms").Get("summary")
		.AsString().c_str());
	BString transactionId(result.Get("transactionId").AsString().c_str());

	BMessage confirm(kMsgConfirmPeerPushCredit);
	confirm.AddString("transactionId", transactionId);
	BMessage cancel(kMsgCancelTransaction);
	cancel.AddString("transactionId", transactionId);

	ConfirmWindow* window = new ConfirmWindow(B_TRANSLATE("Money received"),
		B_TRANSLATE("Accept money"),
		B_TRANSLATE("Someone sent you money. It is added to this wallet "
			"once you accept it."),
		BMessenger(this), confirm, cancel);
	DetailsView* details = window->Details();
	if (!summary.IsEmpty())
		details->AddRow(B_TRANSLATE("Purpose:"), summary.String());
	details->AddRow(B_TRANSLATE("Exchange:"),
		HostOf(result.Get("exchangeBaseUrl").AsString()).String());
	details->AddSeparator();
	details->AddRow(B_TRANSLATE("Amount sent:"),
		FormatAmountString(raw).String());
	BString fees = FeesBetween(raw, effective);
	if (!fees.IsEmpty())
		details->AddRow(B_TRANSLATE("Fees:"), fees.String());
	details->AddTotalRow(B_TRANSLATE("You receive:"),
		FormatAmountString(effective).String());

	BString button(B_TRANSLATE("Accept %amount%"));
	button.ReplaceFirst("%amount%", FormatAmountString(effective));
	window->SetConfirmLabel(button.String());
	window->Go();
}


// #pragma mark - cancelling


void
App::_CancelTransaction(const char* transactionId)
{
	if (transactionId[0] == '\0')
		return;
	BMessage context;
	context.AddString("transactionId", transactionId);
	fClient.GetTransactionById(transactionId,
		_Reply(kRequestCancelLookup, &context));
}


void
App::_HandleCancelLookup(const JsonValue& transaction)
{
	TransactionSummary summary;
	if (!ParseTransaction(transaction, summary))
		return;

	// A declined offer would otherwise stay in the history as "awaiting
	// your confirmation" forever.
	if (summary.HasAction("abort"))
		fClient.AbortTransaction(summary.transactionId, _Reply(kRequestCancel));
	else if (summary.HasAction("delete"))
		fClient.DeleteTransaction(summary.transactionId, _Reply(kRequestCancel));
}


void
App::_AskDeleteTransaction(const char* transactionId)
{
	BAlert* alert = new BAlert(B_TRANSLATE("Delete transaction"),
		B_TRANSLATE("Delete this transaction from the history?\n\n"
			"This only removes the record from this wallet; it does not "
			"change your balance. It cannot be undone."),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Delete"), NULL, B_WIDTH_AS_USUAL,
		B_WARNING_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	BMessage* reply = new BMessage(kMsgDeleteConfirmed);
	reply->AddString("transactionId", transactionId);
	alert->Go(new BInvoker(reply, this));
}


// #pragma mark - feedback


void
App::_SetStatus(const char* text)
{
	if (fWindow == NULL)
		return;
	BMessage message(kMsgSetStatus);
	message.AddString("text", text);
	fWindow->PostMessage(&message);
}


void
App::_SetConnection(int32 state, const char* text, const char* noticeTitle,
	const char* noticeText, const char* noticeHint)
{
	if (fWindow == NULL)
		return;
	BMessage message(kMsgSetConnection);
	message.AddInt32("state", state);
	message.AddString("text", text);
	if (noticeTitle != NULL)
		message.AddString("noticeTitle", noticeTitle);
	if (noticeText != NULL)
		message.AddString("noticeText", noticeText);
	if (noticeHint != NULL)
		message.AddString("noticeHint", noticeHint);
	fWindow->PostMessage(&message);
}


void
App::_ShowError(const char* title, const BMessage* result,
	const char* explanation)
{
	int64 code = result->GetInt64("code", 0);
	BString text = explanation != NULL
		? BString(explanation) : ErrorExplanation(code);

	// the technical part, for support requests
	BString hint(result->GetString("hint", ""));
	if (!hint.IsEmpty() || (code != 0 && code != kTransportErrorCode)) {
		text << "\n\n" << B_TRANSLATE("Details:") << " " << hint;
		if (code != 0 && code != kTransportErrorCode)
			text << " (" << code << ")";
	}

	BAlert* alert = new BAlert(title, text.String(), B_TRANSLATE("OK"), NULL,
		NULL, B_WIDTH_AS_USUAL, B_STOP_ALERT);
	alert->Go(NULL);
}


void
App::_ShowInfo(const char* title, const char* text)
{
	BAlert* alert = new BAlert(title, text, B_TRANSLATE("OK"), NULL, NULL,
		B_WIDTH_AS_USUAL, B_INFO_ALERT);
	alert->Go(NULL);
}


// #pragma mark -


int
main()
{
	App app;
	app.Run();
	return 0;
}


// #pragma mark - sending money


bool
App::_FundedBalances(std::vector<Balance>& _balances)
{
	_balances.clear();
	if (!fReady) {
		_ShowInfo(B_TRANSLATE("SkeiWallet"),
			B_TRANSLATE("SkeiWallet is not connected to the wallet service. "
				"Wait until it is connected, then try again."));
		return false;
	}
	for (size_t i = 0; i < fBalances.size(); i++) {
		if (!fBalances[i].available.IsZero())
			_balances.push_back(fBalances[i]);
	}
	if (_balances.empty()) {
		_ShowInfo(B_TRANSLATE("SkeiWallet"),
			B_TRANSLATE("There is no money in this wallet yet. Withdraw some "
				"from your bank first."));
		return false;
	}
	return true;
}


void
App::_ShowSendWindow()
{
	std::vector<Balance> balances;
	if (_FundedBalances(balances))
		(new SendWindow(BMessenger(this), balances))->Show();
}


void
App::_HandleCheckSend(const BMessage* context, const JsonValue& result)
{
	BString amount(context->GetString("amount", ""));
	if (result.Get("type").AsString() == "insufficient-balance") {
		BString text(B_TRANSLATE("Sending %amount% needs more money than "
			"this wallet can spend at the moment, fees included."));
		text.ReplaceFirst("%amount%", FormatAmountString(amount.String()));
		_ShowInfo(B_TRANSLATE("Send money"), text.String());
		return;
	}

	std::string raw = result.Get("amountRaw").AsString();
	std::string effective = result.Get("amountEffective").AsString();
	if (raw.empty())
		raw = amount.String();
	if (effective.empty())
		effective = raw;

	// the user's choice, within what the exchange allows
	int64 expiration = static_cast<int64>(time(NULL))
		+ context->GetInt32("days", 3) * kSecondsPerDay;
	int64 maxExpiration = result.Get("maxExpirationDate").Get("t_s").AsInt(0);
	if (maxExpiration > 0 && expiration > maxExpiration)
		expiration = maxExpiration;

	BMessage confirm(kMsgConfirmSend);
	confirm.AddString("amount", raw.c_str());
	confirm.AddString("summary", context->GetString("summary", ""));
	confirm.AddInt64("expiration", expiration);
	BMessage cancel(kMsgFlowCancelled);

	ConfirmWindow* window = new ConfirmWindow(B_TRANSLATE("Send money"),
		B_TRANSLATE("Confirm sending"),
		B_TRANSLATE("The money leaves this wallet now and waits at the "
			"exchange until the recipient accepts it."),
		BMessenger(this), confirm, cancel);
	DetailsView* details = window->Details();
	details->AddRow(B_TRANSLATE("Purpose:"), context->GetString("summary", ""));
	details->AddRow(B_TRANSLATE("Returns if not accepted by:"),
		FormatDateTime(static_cast<time_t>(expiration)).String());
	BString exchange = HostOf(result.Get("exchangeBaseUrl").AsString());
	if (!exchange.IsEmpty())
		details->AddRow(B_TRANSLATE("Exchange:"), exchange.String());
	details->AddSeparator();
	details->AddRow(B_TRANSLATE("Recipient gets:"),
		FormatAmountString(raw).String());
	BString fees = FeesBetween(effective, raw);
	if (!fees.IsEmpty())
		details->AddRow(B_TRANSLATE("Fees:"), fees.String());
	details->AddTotalRow(B_TRANSLATE("Total:"),
		FormatAmountString(effective).String());

	BString button(B_TRANSLATE("Send %amount%"));
	button.ReplaceFirst("%amount%", FormatAmountString(raw));
	window->SetConfirmLabel(button.String());
	window->SetNote(B_TRANSLATE("Next you get a link to pass on to the "
		"recipient."));
	window->Go();
}


void
App::_HandleSendLink(const BMessage* message, const JsonValue& transaction)
{
	TransactionSummary summary;
	ParseTransaction(transaction, summary);

	int32 attempt = message->GetInt32("attempt", 0);
	if (summary.talerUri.empty() && summary.stateMajor == "pending"
		&& attempt < kSendLinkMaxAttempts) {
		BMessage reload(*message);
		reload.what = kMsgReloadSendLink;
		reload.RemoveName("request");
		reload.RemoveName("ok");
		reload.RemoveName("result");
		reload.ReplaceInt32("attempt", attempt + 1);
		BMessageRunner::StartSending(BMessenger(this), &reload,
			kSendLinkRetryDelay, 1);
		return;
	}

	_SetStatus("");
	bool asking = message->GetBool("asking", false);
	if (summary.talerUri.empty()) {
		if (asking) {
			_ShowInfo(B_TRANSLATE("Request money"),
				B_TRANSLATE("The exchange did not prepare the link. The "
					"transaction's status in the history tells what "
					"happened."));
		} else {
			_ShowInfo(B_TRANSLATE("Send money"),
				B_TRANSLATE("The exchange did not prepare the link. The "
					"transaction's status in the history tells what happened; "
					"if it failed, the money comes back to this wallet."));
		}
		_Refresh();
		return;
	}

	time_t expiration = static_cast<time_t>(summary.expiration > 0
		? summary.expiration : message->GetInt64("expiration", 0));
	(new ShareLinkWindow(asking ? kShareRequest : kShareSentMoney,
		FormatAmount(summary.amountRaw).String(),
		summary.description.c_str(), summary.talerUri.c_str(),
		expiration))->Show();
	_Refresh();
}


// #pragma mark - asking for money


void
App::_ShowRequestWindow()
{
	if (!fReady) {
		_ShowInfo(B_TRANSLATE("SkeiWallet"),
			B_TRANSLATE("SkeiWallet is not connected to the wallet service. "
				"Wait until it is connected, then try again."));
		return;
	}
	// any currency the wallet has an exchange for, funded or not
	if (fBalances.empty()) {
		_ShowInfo(B_TRANSLATE("Request money"),
			B_TRANSLATE("This wallet does not know an exchange yet. Withdraw "
				"some money from your bank first: the exchange that issues it "
				"is then used for requests too."));
		return;
	}
	(new SendWindow(BMessenger(this), fBalances, kRequestMoneyMode))->Show();
}


void
App::_HandleCheckRequest(const BMessage* context, const JsonValue& result)
{
	std::string raw = result.Get("amountRaw").AsString();
	std::string effective = result.Get("amountEffective").AsString();
	if (raw.empty())
		raw = context->GetString("amount", "");
	if (effective.empty())
		effective = raw;

	int64 expiration = static_cast<int64>(time(NULL))
		+ context->GetInt32("days", 3) * kSecondsPerDay;

	BMessage confirm(kMsgConfirmRequest);
	confirm.AddString("amount", raw.c_str());
	confirm.AddString("exchange",
		result.Get("exchangeBaseUrl").AsString().c_str());
	confirm.AddString("summary", context->GetString("summary", ""));
	confirm.AddInt64("expiration", expiration);
	BMessage cancel(kMsgFlowCancelled);

	ConfirmWindow* window = new ConfirmWindow(B_TRANSLATE("Request money"),
		B_TRANSLATE("Confirm the request"),
		B_TRANSLATE("The exchange keeps the request open until it is paid or "
			"it expires."),
		BMessenger(this), confirm, cancel);
	DetailsView* details = window->Details();
	details->AddRow(B_TRANSLATE("Purpose:"), context->GetString("summary", ""));
	details->AddRow(B_TRANSLATE("Can be paid until:"),
		FormatDateTime(static_cast<time_t>(expiration)).String());
	BString exchange = HostOf(result.Get("exchangeBaseUrl").AsString());
	if (!exchange.IsEmpty())
		details->AddRow(B_TRANSLATE("Exchange:"), exchange.String());
	details->AddSeparator();
	details->AddRow(B_TRANSLATE("The payer pays:"),
		FormatAmountString(raw).String());
	BString fees = FeesBetween(raw, effective);
	if (!fees.IsEmpty())
		details->AddRow(B_TRANSLATE("Fees:"), fees.String());
	details->AddTotalRow(B_TRANSLATE("You receive:"),
		FormatAmountString(effective).String());

	BString button(B_TRANSLATE("Request %amount%"));
	button.ReplaceFirst("%amount%", FormatAmountString(raw));
	window->SetConfirmLabel(button.String());
	window->SetNote(B_TRANSLATE("Next you get a link to pass on to the "
		"payer."));
	window->Go();
}


void
App::_HandlePreparePullDebit(const JsonValue& result)
{
	std::string raw = result.Get("amountRaw").AsString();
	std::string effective = result.Get("amountEffective").AsString();
	if (raw.empty())
		raw = result.Get("amount").AsString();
	if (effective.empty())
		effective = raw;
	const JsonValue& terms = result.Get("contractTerms");
	BString summary(terms.Get("summary").AsString().c_str());
	BString transactionId(result.Get("transactionId").AsString().c_str());
	int64 expiration = terms.Get("purse_expiration").Get("t_s").AsInt(0);

	BMessage confirm(kMsgConfirmPeerPullDebit);
	confirm.AddString("transactionId", transactionId);
	BMessage cancel(kMsgCancelTransaction);
	cancel.AddString("transactionId", transactionId);

	ConfirmWindow* window = new ConfirmWindow(B_TRANSLATE("Payment request"),
		B_TRANSLATE("Pay a request"),
		B_TRANSLATE("Someone asks you for money. It is paid from this wallet "
			"once you confirm."),
		BMessenger(this), confirm, cancel);
	DetailsView* details = window->Details();
	if (!summary.IsEmpty())
		details->AddRow(B_TRANSLATE("Purpose:"), summary.String());
	if (expiration > 0) {
		details->AddRow(B_TRANSLATE("Can be paid until:"),
			FormatDateTime(static_cast<time_t>(expiration)).String());
	}
	details->AddRow(B_TRANSLATE("Exchange:"),
		HostOf(result.Get("exchangeBaseUrl").AsString()).String());
	details->AddSeparator();
	details->AddRow(B_TRANSLATE("Requested:"),
		FormatAmountString(raw).String());
	BString fees = FeesBetween(effective, raw);
	if (!fees.IsEmpty())
		details->AddRow(B_TRANSLATE("Fees:"), fees.String());
	details->AddTotalRow(B_TRANSLATE("Total:"),
		FormatAmountString(effective).String());

	BString button(B_TRANSLATE("Pay %amount%"));
	button.ReplaceFirst("%amount%", FormatAmountString(effective));
	window->SetConfirmLabel(button.String());
	window->Go();
}


// #pragma mark - exchanges


void
App::_ShowExchangesWindow()
{
	if (fExchangesWindow.IsValid()) {
		BMessage activate(B_SET_PROPERTY);
		activate.AddSpecifier("Active");
		activate.AddBool("data", true);
		fExchangesWindow.SendMessage(&activate);
		return;
	}
	ExchangesWindow* window = new ExchangesWindow(BMessenger(this));
	fExchangesWindow = BMessenger(window);
	window->Show();
	_RefreshExchanges();
}


void
App::_HandleExchangeTos(const BMessage* context, const JsonValue& result)
{
	BString exchange(context->GetString("exchange", ""));
	std::string status = result.Get("tosStatus").AsString();
	std::string content = result.Get("content").AsString();
	if (status == "missing-tos" || content.empty()) {
		BString text(B_TRANSLATE("The exchange %exchange% has no terms of "
			"service."));
		text.ReplaceFirst("%exchange%", HostOf(exchange.String()));
		_ShowInfo(B_TRANSLATE("Terms of service"), text.String());
		return;
	}

	bool accepted = status == "accepted";
	BString intro(accepted
		? B_TRANSLATE("You have accepted these terms of service of the "
			"exchange %exchange%.")
		: B_TRANSLATE("You have not accepted the terms of service of the "
			"exchange %exchange% yet. It is needed before withdrawing "
			"money from it."));
	intro.ReplaceFirst("%exchange%", HostOf(exchange.String()));

	BMessage accept(kMsgAcceptExchangeTos);
	accept.AddString("exchange", exchange);
	BMessage close(kMsgFlowCancelled);
	(new TosWindow(intro.String(), content.c_str(),
		accepted ? NULL : B_TRANSLATE("Accept"), NULL, BMessenger(this),
		accept, close))->Show();
}


void
App::_AskPurgeExchange(const char* exchange)
{
	// the money that would be lost, if it is known
	BString amount;
	for (size_t i = 0; i < fBalances.size(); i++) {
		if (fBalances[i].scopeUrl == exchange
			&& !fBalances[i].available.IsZero()) {
			amount = FormatAmount(fBalances[i].available);
		}
	}

	BString text;
	if (!amount.IsEmpty()) {
		text = B_TRANSLATE("This wallet still holds %amount% issued by "
			"%exchange%.\n\nRemoving the exchange deletes these coins and "
			"its transactions from this wallet: the money is lost. Transfer "
			"it to a bank account first if you want to keep it.");
		text.ReplaceFirst("%amount%", amount);
	} else {
		text = B_TRANSLATE("Coins or transactions of this wallet still "
			"depend on %exchange%.\n\nRemoving the exchange deletes them "
			"from this wallet: any money they hold is lost.");
	}
	text.ReplaceFirst("%exchange%", HostOf(exchange));

	BAlert* alert = new BAlert(B_TRANSLATE("Remove exchange"), text.String(),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Remove and delete"), NULL,
		B_WIDTH_AS_USUAL, B_STOP_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	// Enter must not destroy money
	alert->SetDefaultButton(alert->ButtonAt(0));
	BMessage* reply = new BMessage(kMsgPurgeConfirmed);
	reply->AddString("exchange", exchange);
	alert->Go(new BInvoker(reply, this));
}


BString
App::_PreferredLanguage() const
{
	BString languageCode;
	BMessage languages;
	if (BLocaleRoster::Default()->GetPreferredLanguages(&languages) == B_OK)
		languageCode = languages.GetString("language", "");
	languageCode.Truncate(2);
	return languageCode;
}


// #pragma mark - backup


void
App::_ShowBackUpPanel()
{
	if (!fReady) {
		_ShowInfo(B_TRANSLATE("SkeiWallet"),
			B_TRANSLATE("SkeiWallet is not connected to the wallet service. "
				"Wait until it is connected, then try again."));
		return;
	}
	if (fBackUpPanel == NULL) {
		BMessenger target(this);
		BMessage message(kMsgBackUpPathChosen);
		fBackUpPanel = new BFilePanel(B_SAVE_PANEL, &target, NULL, 0, false,
			&message);
		fBackUpPanel->Window()->SetTitle(B_TRANSLATE("Back up the wallet"));
	}

	char date[16];
	time_t now = time(NULL);
	struct tm local;
	strftime(date, sizeof(date), "%Y-%m-%d", localtime_r(&now, &local));
	BString name;
	name << "SkeiWallet-" << date << kBackupExtension;
	fBackUpPanel->SetSaveText(name.String());
	fBackUpPanel->Show();
}


void
App::_ShowRestorePanel()
{
	if (!fReady) {
		_ShowInfo(B_TRANSLATE("SkeiWallet"),
			B_TRANSLATE("SkeiWallet is not connected to the wallet service. "
				"Wait until it is connected, then try again."));
		return;
	}
	if (fRestorePanel == NULL) {
		BMessenger target(this);
		BMessage message(kMsgRestorePathChosen);
		fRestorePanel = new BFilePanel(B_OPEN_PANEL, &target, NULL,
			B_FILE_NODE, false, &message);
		fRestorePanel->Window()->SetTitle(
			B_TRANSLATE("Restore the wallet"));
	}
	fRestorePanel->Show();
}


void
App::_AskRestore(const char* path)
{
	BString text(B_TRANSLATE("Restore the wallet from %file%?\n\n"
		"The coins and the history in this wallet are replaced by those in "
		"the backup. Money received since the backup was made is lost, "
		"unless it is also in the backup."));
	text.ReplaceFirst("%file%", BPath(path).Leaf());
	BAlert* alert = new BAlert(B_TRANSLATE("Restore the wallet"),
		text.String(), B_TRANSLATE("Cancel"), B_TRANSLATE("Restore"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	alert->SetDefaultButton(alert->ButtonAt(0));
	BMessage* reply = new BMessage(kMsgRestoreConfirmed);
	reply->AddString("path", path);
	alert->Go(new BInvoker(reply, this));
}


// #pragma mark - transfer to a bank account


void
App::_ShowDepositWindow()
{
	std::vector<Balance> balances;
	if (!_FundedBalances(balances))
		return;

	// the exchanges of this currency say which accounts they can pay to
	BMessage context;
	context.AddString("currency", balances[0].currency.c_str());
	_SetStatus(B_TRANSLATE("Asking the exchange…"));
	fClient.GetDepositWireTypes(balances[0].currency,
		_Reply(kRequestWireTypes, &context));
}


void
App::_HandleWireTypes(const BMessage* context, const JsonValue& result)
{
	std::string currency = context->GetString("currency", "");
	const Balance* balance = NULL;
	for (size_t i = 0; i < fBalances.size(); i++) {
		if (fBalances[i].currency == currency
			&& !fBalances[i].available.IsZero()) {
			balance = &fBalances[i];
			break;
		}
	}
	if (balance == NULL)
		return;

	bool iban = false;
	std::vector<std::string> bankHosts;
	const JsonValue& details = result.Get("wireTypeDetails");
	for (size_t i = 0; i < details.Size(); i++) {
		const JsonValue& type = details.At(i);
		std::string target = type.Get("paymentTargetType").AsString();
		if (target == "iban")
			iban = true;
		else if (target == "x-taler-bank") {
			const JsonValue& hosts = type.Get("talerBankHostnames");
			for (size_t j = 0; j < hosts.Size(); j++)
				bankHosts.push_back(hosts.At(j).AsString());
		}
	}

	if (iban)
		bankHosts.clear();
	else if (bankHosts.empty()) {
		_ShowInfo(B_TRANSLATE("Transfer to a bank account"),
			B_TRANSLATE("The exchange of this money cannot transfer it to a "
				"bank account."));
		return;
	}

	// then the accounts the wallet remembers
	BMessage next;
	next.AddString("currency", currency.c_str());
	for (size_t i = 0; i < bankHosts.size(); i++)
		next.AddString("bankHost", bankHosts[i].c_str());
	fClient.ListBankAccounts(_Reply(kRequestDepositAccounts, &next));
}


void
App::_ShowDepositWindow(const BMessage* context, const JsonValue& result)
{
	std::string currency = context->GetString("currency", "");
	const Balance* balance = NULL;
	for (size_t i = 0; i < fBalances.size(); i++) {
		if (fBalances[i].currency == currency
			&& !fBalances[i].available.IsZero()) {
			balance = &fBalances[i];
			break;
		}
	}
	if (balance == NULL)
		return;

	std::vector<std::string> bankHosts;
	const char* host;
	for (int32 i = 0; context->FindString("bankHost", i, &host) == B_OK; i++)
		bankHosts.push_back(host);

	std::vector<BankAccount> accounts;
	ParseBankAccounts(result, accounts);
	(new DepositWindow(BMessenger(this), *balance, bankHosts,
		DepositAccounts(accounts, currency, bankHosts)))->Show();
}


// #pragma mark - bank accounts


// to the window that asked, in "window": it may have closed meanwhile
void
App::_AnswerWindow(const BMessage* context, BMessage& answer)
{
	BMessenger window;
	if (context->FindMessenger("window", &window) == B_OK)
		window.SendMessage(&answer);
}


void
App::_ShowBankAccountsWindow()
{
	if (fBankAccountsWindow.IsValid()) {
		BMessage activate(B_SET_PROPERTY);
		activate.AddSpecifier("Active");
		activate.AddBool("data", true);
		fBankAccountsWindow.SendMessage(&activate);
		return;
	}
	BankAccountsWindow* window = new BankAccountsWindow(BMessenger(this));
	fBankAccountsWindow = BMessenger(window);
	window->Show();
	_RefreshBankAccounts();
}


void
App::_RefreshBankAccounts()
{
	if (fReady && fBankAccountsWindow.IsValid())
		fClient.ListBankAccounts(_Reply(kRequestBankAccounts));
}


void
App::_ShowSpendingWindow()
{
	if (fSpendingWindow.IsValid()) {
		BMessage activate(B_SET_PROPERTY);
		activate.AddSpecifier("Active");
		activate.AddBool("data", true);
		fSpendingWindow.SendMessage(&activate);
		return;
	}
	fSpendingResult = "";
	SpendingWindow* window = new SpendingWindow();
	fSpendingWindow = BMessenger(window);
	window->Show();
	_RefreshSpending();
}


void
App::_RefreshSpending()
{
	if (fReady && fSpendingWindow.IsValid())
		fClient.GetAllTransactions(_Reply(kRequestSpending));
}


void
App::_HandleCheckDeposit(const BMessage* context, const JsonValue& result)
{
	std::string amount = context->GetString("amount", "");
	std::string total = result.Get("totalDepositCost").AsString();
	std::string received = result.Get("effectiveDepositAmount").AsString();
	if (total.empty())
		total = amount;
	std::string payto = context->GetString("payto", "");

	BMessage confirm(*context);
	confirm.what = kMsgConfirmDeposit;
	confirm.RemoveName("request");
	confirm.RemoveName("ok");
	confirm.RemoveName("result");
	BMessage cancel(kMsgFlowCancelled);

	ConfirmWindow* window = new ConfirmWindow(
		B_TRANSLATE("Transfer to a bank account"),
		B_TRANSLATE("Confirm the transfer"),
		B_TRANSLATE("Please check the account carefully: a transfer cannot "
			"be called back once the exchange has made it."),
		BMessenger(this), confirm, cancel);
	DetailsView* details = window->Details();
	details->AddRow(B_TRANSLATE("Account holder:"),
		context->GetString("holder", ""));
	details->AddRow(B_TRANSLATE("To account:"),
		PaytoDisplayName(payto).c_str());
	details->AddSeparator();
	details->AddRow(B_TRANSLATE("Amount:"),
		FormatAmountString(amount).String());
	if (!received.empty() && received != amount) {
		details->AddRow(B_TRANSLATE("The account receives:"),
			FormatAmountString(received).String());
	}
	BString fees = FeesBetween(total, received.empty() ? amount : received);
	if (!fees.IsEmpty())
		details->AddRow(B_TRANSLATE("Fees:"), fees.String());
	details->AddTotalRow(B_TRANSLATE("Total:"),
		FormatAmountString(total).String());

	BString button(B_TRANSLATE("Transfer %amount%"));
	button.ReplaceFirst("%amount%", FormatAmountString(amount));
	window->SetConfirmLabel(button.String());
	window->SetNote(B_TRANSLATE("The exchange makes the bank transfer; it "
		"can take a few days to reach the account."));
	window->Go();
}

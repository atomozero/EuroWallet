/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "App.h"

#include <stdlib.h>

#include <AboutWindow.h>
#include <Alert.h>
#include <AutoLocker.h>
#include <Catalog.h>
#include <Clipboard.h>
#include <Invoker.h>
#include <LocaleRoster.h>
#include <MessageRunner.h>

#include "Amount.h"
#include "ConfirmWindow.h"
#include "ConnectionView.h"
#include "DetailsView.h"
#include "Formatting.h"
#include "JsonValue.h"
#include "MainWindow.h"
#include "OpenUriWindow.h"
#include "ResultForwarder.h"
#include "SocketTransport.h"
#include "TalerUri.h"
#include "TosWindow.h"
#include "WalletMessages.h"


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
static const bigtime_t kConnectRetryDelay = 1000000;
static const bigtime_t kReconnectDelay = 3000000;
static const int32 kMaxConnectAttempts = 180;
	// the service needs a while to start, a long one on slow machines
static const int32 kMaxServiceStarts = 3;
	// per Reconnect click, so that a crashing service is not restarted
	// forever
	// newer wallet-cores answer preparePayForUriV2 before they have the
	// order; under slow (emulated) crypto that can take a minute


// Fees as the difference of two amounts, or an empty string if they cannot
// be computed (missing amount, different currencies).
static BString
FeesBetween(const std::string& larger, const std::string& smaller)
{
	Amount first;
	Amount second;
	Amount fees;
	if (!Amount::Parse(larger, first) || !Amount::Parse(smaller, second)
		|| !Amount::Subtract(first, second, fees)) {
		return BString();
	}
	return FormatAmount(fees);
}


App::App()
	:
	BApplication(kAppSignature),
	fWindow(NULL),
	fReady(false),
	fRefreshScheduled(false),
	fServiceStarts(0),
	fConnectAttempts(0),
	fRetryScheduled(false)
{
	// Same variable as taler-wallet-cli --wallet-connection.
	const char* socketPath = getenv("TALER_WALLET_CONNECTION");
	if (socketPath != NULL && socketPath[0] != '\0')
		fSocketPath = socketPath;
	else
		fSocketPath = SocketTransport::DefaultSocketPath().c_str();
}


App::~App()
{
	fClient.Disconnect();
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
	BAboutWindow* about = new BAboutWindow(B_TRANSLATE_SYSTEM_NAME("EuroWallet"),
		kAppSignature);
	about->AddDescription(B_TRANSLATE("A wallet for GNU Taler, the payment "
		"system that keeps buyers private and makes sellers accountable.\n\n"
		"EuroWallet is the user interface: the coins are kept and signed by "
		"the GNU Taler wallet service running on this computer.\n\n"
		"EuroWallet is not the digital euro and is not affiliated with the "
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
			if (fReady)
				_Refresh();
			else if (!fRetryScheduled)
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

		case kMsgOpenUri:
			_OpenUri(message->GetString("uri", ""));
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
		fClient.InitWallet(false, _Reply(kRequestInit));
		return;
	}

	// Nothing answers: start the service, unless it is already starting.
	if (!fService.IsRunning()) {
		if (!fService.Find()) {
			_SetConnection(kDisconnected,
				B_TRANSLATE("The wallet service is not installed"),
				B_TRANSLATE("The wallet service is not installed"),
				B_TRANSLATE("EuroWallet keeps no money itself: the coins are "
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
				"EuroWallet starts it for you."),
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
	fConnectAttempts = 0;
	BString text(B_TRANSLATE("Connected to the wallet service (version %version%)"));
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
					"version of EuroWallet."));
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
		"request", "ok", "result", "code", "hint", "which"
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
			case kRequestPreparePay:
			case kRequestPayDetails:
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
				_ShowError(B_TRANSLATE("Withdrawal"), message);
				break;
			default:
				_ShowError(B_TRANSLATE("EuroWallet"), message);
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
			_SetStatus("");
			_HandlePayDetails(message, result);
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
		case kRequestWithdrawalTos:
			_HandleWithdrawalTos(message, result);
			break;
		case kRequestAcceptTos:
			_AskConfirmWithdrawal(message);
			break;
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

		case kRequestRefund:
			_SetStatus(B_TRANSLATE("Refund requested."));
			_Refresh();
			break;
		case kRequestAddExchange:
			_SetStatus(B_TRANSLATE("Exchange added."));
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
App::_HandlePayDetails(const BMessage* message, const JsonValue& transaction)
{
	BString transactionId(transaction.Get("transactionId").AsString().c_str());
	BString status(message->GetString("status", ""));
	const JsonValue& state = transaction.Get("txState");

	std::string major = state.Get("major").AsString();
	if (status == "already-confirmed" || major == "done") {
		_ShowInfo(B_TRANSLATE("Payment"),
			B_TRANSLATE("This order has already been paid with this wallet."));
		return;
	}
	if (major != "dialog") {
		// failed, expired or aborted while fetching the order
		_ShowInfo(B_TRANSLATE("Payment"),
			B_TRANSLATE("The order could not be loaded from the merchant. "
				"Check the payment link, or ask the merchant for a new one."));
		return;
	}

	const JsonValue& info = transaction.Get("info");
	BString merchant(info.Get("merchant").Get("name").AsString().c_str());
	if (merchant.IsEmpty())
		merchant = B_TRANSLATE("The merchant");
	BString summary(info.Get("summary").AsString().c_str());
	std::string price = transaction.Get("amountRaw").AsString();
	std::string total = transaction.Get("amountEffective").AsString();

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
	const JsonValue& info = result.Get("info");
	std::string status = info.Get("status").AsString();
	if (status == "confirmed" || status == "aborted") {
		_ShowInfo(B_TRANSLATE("Withdrawal"), status == "confirmed"
			? B_TRANSLATE("This withdrawal has already been confirmed.")
			: B_TRANSLATE("The bank has cancelled this withdrawal."));
		return;
	}

	std::string transactionId = result.Get("transactionId").AsString();
	std::string exchange = info.Get("defaultExchangeBaseUrl").AsString();
	if (exchange.empty()) {
		exchange = info.Get("possibleExchanges").At(0).Get("exchangeBaseUrl")
			.AsString();
	}
	std::string amount = info.Get("amount").AsString();

	if (exchange.empty()) {
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("The bank did not name an exchange for this "
				"withdrawal, so it cannot be completed."));
		_CancelTransaction(transactionId.c_str());
		return;
	}
	if (amount.empty()) {
		// TODO: ask for the amount when the bank leaves it editable
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("Choose the amount on your bank's website first, then "
				"open the link again."));
		_CancelTransaction(transactionId.c_str());
		return;
	}

	BMessage context;
	context.AddString("transactionId", transactionId.c_str());
	context.AddString("exchange", exchange.c_str());
	context.AddString("amount", amount.c_str());
	context.AddString("wireFee", info.Get("wireFee").AsString().c_str());

	BString languageCode;
	BMessage languages;
	if (BLocaleRoster::Default()->GetPreferredLanguages(&languages) == B_OK)
		languageCode = languages.GetString("language", "");
	languageCode.Truncate(2);
	fClient.GetExchangeTos(exchange, languageCode.String(),
		_Reply(kRequestWithdrawalTos, &context));
}


void
App::_HandleWithdrawalTos(BMessage* message, const JsonValue& result)
{
	std::string tosStatus = result.Get("tosStatus").AsString();
	if (tosStatus == "accepted" || tosStatus == "missing-tos") {
		_AskConfirmWithdrawal(message);
		return;
	}

	BMessage accept(*message);
	accept.what = kMsgAcceptTos;
	BMessage decline(kMsgCancelTransaction);
	decline.AddString("transactionId", message->GetString("transactionId", ""));
	TosWindow* window = new TosWindow(
		HostOf(message->GetString("exchange", "")).String(),
		result.Get("content").AsString().c_str(), BMessenger(this), accept,
		decline);
	window->Show();
}


void
App::_AskConfirmWithdrawal(const BMessage* context)
{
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
App::_ShowError(const char* title, const BMessage* result)
{
	int64 code = result->GetInt64("code", 0);
	BString text = ErrorExplanation(code);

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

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
#include "JsonValue.h"
#include "MainWindow.h"
#include "OpenUriWindow.h"
#include "ResultForwarder.h"
#include "SocketTransport.h"
#include "TalerUri.h"
#include "TosWindow.h"
#include "TransactionItem.h"
#include "WalletMessages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "App"


static const int32 kTransactionListLimit = -100;
	// negative: the newest transactions first
static const bigtime_t kRefreshDelay = 300000;
	// coalesces bursts of wallet-core notifications
static const int32 kConfirmButton = 1;
	// alerts are built as (Cancel, Confirm)


static BString
FormatAmountField(const JsonValue& value)
{
	Amount amount;
	if (!Amount::Parse(value.AsString(), amount))
		return BString(value.AsString().c_str());
	return TransactionItem::FormatAmount(amount);
}


App::App()
	:
	BApplication(kAppSignature),
	fWindow(NULL),
	fReady(false),
	fRefreshScheduled(false)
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
	_Connect();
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
	about->AddDescription(B_TRANSLATE("A native GNU Taler wallet for Haiku and "
		"RenkuOS. It talks to the GNU Taler wallet-core, which does all the "
		"cryptography and keeps the coins.\n\n"
		"This is not the digital euro: the ECB has not published an interface "
		"for third-party wallets yet."));
	about->AddCopyright(2026, "Andrea Bernardi");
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
		{
			fReady = false;
			BString status(B_TRANSLATE("Disconnected from wallet-core: "
				"%reason%. Use Wallet ▸ Refresh to reconnect."));
			status.ReplaceFirst("%reason%", message->GetString("reason", ""));
			_SetStatus(status.String());
			break;
		}

		case kMsgRefresh:
			fRefreshScheduled = false;
			if (fReady)
				_Refresh();
			else
				_Connect();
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
			if (message->GetInt32("which", 0) != kConfirmButton)
				break;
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
			if (message->GetInt32("which", 0) != kConfirmButton)
				break;
			_SetStatus(B_TRANSLATE("Starting the withdrawal…"));
			fClient.ConfirmWithdrawal(message->GetString("transactionId", ""),
				message->GetString("exchange", ""),
				message->GetString("amount", ""),
				_Reply(kRequestConfirmWithdrawal));
			break;

		case kMsgConfirmPeerPushCredit:
			if (message->GetInt32("which", 0) != kConfirmButton)
				break;
			fClient.ConfirmPeerPushCredit(message->GetString("transactionId", ""),
				_Reply(kRequestConfirmPushCredit));
			break;

		default:
			BApplication::MessageReceived(message);
			break;
	}
}


// #pragma mark - connection


void
App::_Connect()
{
	BString status(B_TRANSLATE("Connecting to wallet-core at %path%…"));
	status.ReplaceFirst("%path%", fSocketPath);
	_SetStatus(status.String());

	std::string error;
	if (!fClient.Connect(new SocketTransport(fSocketPath.String()), error)) {
		BString failure(B_TRANSLATE("Cannot reach wallet-core (%error%). "
			"Start it with: taler-wallet-cli advanced serve --no-init"));
		failure.ReplaceFirst("%error%", error.c_str());
		_SetStatus(failure.String());
		return;
	}

	fClient.InitWallet(false, _Reply(kRequestInit));
}


void
App::_HandleInit(const JsonValue& result)
{
	fReady = true;
	BString status(B_TRANSLATE("Connected to wallet-core %version%"));
	status.ReplaceFirst("%version%",
		result.Get("versionInfo").Get("implementationSemver").AsString().c_str());
	_SetStatus(status.String());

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


// #pragma mark - URIs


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
	_OpenUri(text);
}


void
App::_OpenUri(const BString& text)
{
	TalerUri uri = ParseTalerUri(text.String());
	if (uri.action == TALER_URI_INVALID) {
		_ShowInfo(B_TRANSLATE("Not a Taler link"),
			B_TRANSLATE("The text is not a taler:// URI."));
		return;
	}
	if (!fReady) {
		fPendingUris.Add(text);
		_SetStatus(B_TRANSLATE("The link will be opened once wallet-core is "
			"connected."));
		return;
	}

	const std::string& normalized = uri.normalized;
	switch (uri.action) {
		case TALER_URI_PAY:
			_SetStatus(B_TRANSLATE("Loading the offer…"));
			fClient.PreparePayForUri(normalized, _Reply(kRequestPreparePay));
			break;
		case TALER_URI_WITHDRAW:
			_SetStatus(B_TRANSLATE("Contacting the bank…"));
			fClient.PrepareBankIntegratedWithdrawal(normalized,
				_Reply(kRequestPrepareWithdrawal));
			break;
		case TALER_URI_PAY_PUSH:
			fClient.PreparePeerPushCredit(normalized,
				_Reply(kRequestPreparePushCredit));
			break;
		case TALER_URI_REFUND:
			fClient.StartRefundQueryForUri(normalized, _Reply(kRequestRefund));
			break;
		case TALER_URI_ADD_EXCHANGE:
			fClient.AddExchange(normalized, _Reply(kRequestAddExchange));
			break;
		default:
		{
			BString info(B_TRANSLATE("Links of type \"%type%\" are not "
				"supported yet."));
			info.ReplaceFirst("%type%", uri.actionName.c_str());
			_ShowInfo(B_TRANSLATE("Not supported yet"), info.String());
			break;
		}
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
		switch (request) {
			case kRequestInit:
				_ShowError(B_TRANSLATE("wallet-core could not start"), message);
				break;
			case kRequestBalances:
			case kRequestTransactions:
				// shown in the status line only: they repeat often
			{
				BString status(B_TRANSLATE("Refresh failed: %hint%"));
				status.ReplaceFirst("%hint%", message->GetString("hint", ""));
				_SetStatus(status.String());
				break;
			}
			default:
				_ShowError(B_TRANSLATE("The operation failed"), message);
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
			fClient.GetTransactionById(result.Get("transactionId").AsString(),
				_Reply(kRequestPayDetails));
			break;
		case kRequestPayDetails:
			_SetStatus("");
			_HandlePayDetails(result);
			break;
		case kRequestConfirmPay:
			if (result.Get("type").AsString() == "done")
				_SetStatus(B_TRANSLATE("Payment completed."));
			else
				_SetStatus(B_TRANSLATE("Payment is being processed…"));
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
			_SetStatus(B_TRANSLATE("Withdrawal started: confirm the transfer "
				"in your bank's page if asked."));
			_Refresh();
			break;

		case kRequestPreparePushCredit:
			_HandlePreparePushCredit(result);
			break;
		case kRequestConfirmPushCredit:
			_SetStatus(B_TRANSLATE("Receiving the money…"));
			_Refresh();
			break;

		case kRequestRefund:
			_SetStatus(B_TRANSLATE("Refund requested."));
			_Refresh();
			break;
		case kRequestAddExchange:
			_SetStatus(B_TRANSLATE("Exchange added."));
			break;
	}
}


void
App::_HandlePayDetails(const JsonValue& transaction)
{
	std::string transactionId = transaction.Get("transactionId").AsString();
	const JsonValue& state = transaction.Get("txState");
	if (state.Get("major").AsString() == "done") {
		_ShowInfo(B_TRANSLATE("Already paid"),
			B_TRANSLATE("This order has already been paid with this wallet."));
		return;
	}

	const JsonValue& info = transaction.Get("info");
	std::string merchant = info.Get("merchant").Get("name").AsString();
	if (merchant.empty())
		merchant = transaction.Get("contractTerms").Get("merchant").Get("name")
			.AsString();
	std::string summary = info.Get("summary").AsString();

	BString text(B_TRANSLATE("%merchant% asks you to pay %amount% for:\n\n"
		"%summary%\n\nAmount charged to the wallet, fees included: %effective%"));
	text.ReplaceFirst("%merchant%", merchant.empty()
		? B_TRANSLATE("The merchant") : merchant.c_str());
	text.ReplaceFirst("%amount%", FormatAmountField(transaction.Get("amountRaw")));
	text.ReplaceFirst("%summary%", summary.c_str());
	text.ReplaceFirst("%effective%",
		FormatAmountField(transaction.Get("amountEffective")));

	BAlert* alert = new BAlert(B_TRANSLATE("Payment"), text.String(),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Pay"), NULL, B_WIDTH_AS_USUAL,
		B_INFO_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	BMessage* reply = new BMessage(kMsgConfirmPay);
	reply->AddString("transactionId", transactionId.c_str());
	alert->Go(new BInvoker(reply, this));
}


void
App::_HandlePrepareWithdrawal(const JsonValue& result)
{
	const JsonValue& info = result.Get("info");
	std::string status = info.Get("status").AsString();
	if (status == "confirmed" || status == "aborted") {
		_ShowInfo(B_TRANSLATE("Withdrawal"), status == "confirmed"
			? B_TRANSLATE("This withdrawal has already been confirmed.")
			: B_TRANSLATE("The bank has aborted this withdrawal."));
		return;
	}

	std::string exchange = info.Get("defaultExchangeBaseUrl").AsString();
	if (exchange.empty()) {
		exchange = info.Get("possibleExchanges").At(0).Get("exchangeBaseUrl")
			.AsString();
	}
	std::string amount = info.Get("amount").AsString();

	if (exchange.empty()) {
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("The bank did not suggest any exchange."));
		return;
	}
	if (amount.empty()) {
		// TODO: ask for the amount when the bank leaves it editable
		_ShowInfo(B_TRANSLATE("Withdrawal"),
			B_TRANSLATE("Choose the amount in your bank's page first, then "
				"open the link again."));
		return;
	}

	BMessage context;
	context.AddString("transactionId", result.Get("transactionId").AsString().c_str());
	context.AddString("exchange", exchange.c_str());
	context.AddString("amount", amount.c_str());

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
	TosWindow* window = new TosWindow(message->GetString("exchange", ""),
		result.Get("content").AsString().c_str(), BMessenger(this), accept);
	window->Show();
}


void
App::_AskConfirmWithdrawal(const BMessage* context)
{
	Amount amount;
	BString amountText(context->GetString("amount", ""));
	if (Amount::Parse(amountText.String(), amount))
		amountText = TransactionItem::FormatAmount(amount);

	BString text(B_TRANSLATE("Withdraw %amount% from your bank account into "
		"this wallet?\n\nExchange: %exchange%"));
	text.ReplaceFirst("%amount%", amountText);
	text.ReplaceFirst("%exchange%", context->GetString("exchange", ""));

	BAlert* alert = new BAlert(B_TRANSLATE("Withdrawal"), text.String(),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Withdraw"), NULL, B_WIDTH_AS_USUAL,
		B_INFO_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	BMessage* reply = new BMessage(*context);
	reply->what = kMsgConfirmWithdrawal;
	reply->RemoveName("which");
	alert->Go(new BInvoker(reply, this));
}


void
App::_HandlePreparePushCredit(const JsonValue& result)
{
	JsonValue amount = result.Get("amountEffective");
	if (amount.IsNull())
		amount = result.Get("amountRaw");
	std::string summary = result.Get("contractTerms").Get("summary").AsString();

	BString text(B_TRANSLATE("Someone sent you %amount%.\n\n%summary%\n\n"
		"Accept the money?"));
	text.ReplaceFirst("%amount%", FormatAmountField(amount));
	text.ReplaceFirst("%summary%", summary.c_str());

	BAlert* alert = new BAlert(B_TRANSLATE("Money received"), text.String(),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Accept"), NULL, B_WIDTH_AS_USUAL,
		B_INFO_ALERT);
	alert->SetShortcut(0, B_ESCAPE);
	BMessage* reply = new BMessage(kMsgConfirmPeerPushCredit);
	reply->AddString("transactionId",
		result.Get("transactionId").AsString().c_str());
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
App::_ShowError(const char* title, const BMessage* result)
{
	BString text(result->GetString("hint", ""));
	if (text.IsEmpty())
		text = B_TRANSLATE("Unknown error.");
	int64 code = result->GetInt64("code", 0);
	if (code != kTransportErrorCode && code != 0)
		text << "\n\n" << B_TRANSLATE("Taler error code:") << " " << code;

	BAlert* alert = new BAlert(title, text.String(), B_TRANSLATE("OK"), NULL,
		NULL, B_WIDTH_AS_USUAL, B_STOP_ALERT);
	alert->Go(NULL);
	_SetStatus("");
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

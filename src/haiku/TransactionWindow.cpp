/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "TransactionWindow.h"

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <SpaceLayoutItem.h>
#include <StringView.h>

#include "BankTransferWindow.h"
#include "DetailsView.h"
#include "Formatting.h"
#include "Payto.h"
#include "ShareLinkWindow.h"
#include "TextClipboard.h"
#include "WalletMessages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TransactionWindow"


static const uint32 kMsgCopyId = 'cpid';
static const uint32 kMsgShowLink = 'shln';
static const uint32 kMsgShowTransfer = 'shtr';
static const uint32 kMsgCheckRefundClicked = 'ckrc';
static const uint32 kMsgAbortClicked = 'abcl';
static const uint32 kMsgDeleteClicked = 'dlcl';
static const float kAmountFontScale = 1.6f;


TransactionWindow::TransactionWindow(const TransactionSummary& transaction,
	const BMessenger& target)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Transaction details"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTransaction(transaction),
	fTarget(target)
{
	BStringView* typeView = new BStringView("type",
		TransactionTypeLabel(transaction.type).String());
	typeView->SetFont(be_bold_font);

	BStringView* amountView = new BStringView("amount",
		FormatSignedAmount(transaction.amountEffective,
			transaction.incoming).String());
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kAmountFontScale);
	amountView->SetFont(&font);

	DetailsView* details = new DetailsView("details");
	details->AddRow(B_TRANSLATE("Status:"),
		TransactionStateLabel(transaction).String());
	if (transaction.timestamp > 0) {
		details->AddRow(B_TRANSLATE("Date:"),
			FormatDateTime(static_cast<time_t>(transaction.timestamp)).String());
	}
	if (!transaction.merchant.empty())
		details->AddRow(B_TRANSLATE("Merchant:"), transaction.merchant.c_str());
	if (!transaction.description.empty()) {
		details->AddRow(B_TRANSLATE("Description:"),
			transaction.description.c_str());
	}
	if (!transaction.targetPayto.empty()) {
		details->AddRow(B_TRANSLATE("To account:"),
			PaytoDisplayName(transaction.targetPayto).c_str());
	}
	if (!transaction.exchangeBaseUrl.empty()) {
		details->AddRow(B_TRANSLATE("Exchange:"),
			HostOf(transaction.exchangeBaseUrl).String());
	}
	// money sent or asked for that is still waiting: the link can still be
	// passed on
	bool sending = transaction.type == "peer-push-debit";
	bool asking = transaction.type == "peer-pull-credit";
	bool linkPending = (sending || asking) && !transaction.talerUri.empty()
		&& transaction.stateMajor == "pending";
	if (linkPending && transaction.expiration > 0) {
		details->AddRow(asking ? B_TRANSLATE("Can be paid until:")
				: B_TRANSLATE("Returns if not accepted by:"),
			FormatDateTime(static_cast<time_t>(transaction.expiration))
				.String());
	}

	// raw: what the merchant receives or the bank sent; effective: what
	// actually leaves or enters the wallet
	details->AddSeparator();
	Amount fees;
	bool haveFees = transaction.incoming
		? Amount::Subtract(transaction.amountRaw, transaction.amountEffective,
			fees)
		: Amount::Subtract(transaction.amountEffective, transaction.amountRaw,
			fees);
	details->AddRow(B_TRANSLATE("Amount:"),
		FormatAmount(transaction.amountRaw).String());
	if (haveFees && !fees.IsZero())
		details->AddRow(B_TRANSLATE("Fees:"), FormatAmount(fees).String());
	details->AddTotalRow(transaction.incoming
			? B_TRANSLATE("Received:") : B_TRANSLATE("Charged:"),
		FormatAmount(transaction.amountEffective).String());
	details->AddSeparator();
	details->AddRow(B_TRANSLATE("Transaction ID:"),
		transaction.transactionId.c_str());

	BBox* box = new BBox("box");
	box->AddChild(details);

	BButton* closeButton = new BButton("close", B_TRANSLATE("Close"),
		new BMessage(B_QUIT_REQUESTED));
	BButton* copyButton = new BButton("copy", B_TRANSLATE("Copy ID"),
		new BMessage(kMsgCopyId));

	BLayoutBuilder::Group<> builder(this, B_VERTICAL, B_USE_DEFAULT_SPACING);
	builder.SetInsets(B_USE_WINDOW_INSETS)
		.AddGroup(B_HORIZONTAL)
			.Add(typeView)
			.AddGlue()
			.Add(amountView)
		.End()
		.Add(box);

	BGroupLayout* buttons;
	builder.AddGroup(B_HORIZONTAL)
		.GetLayout(&buttons)
		.Add(copyButton)
	.End();
	if (linkPending) {
		buttons->AddView(new BButton("show link", B_TRANSLATE("Show link…"),
			new BMessage(kMsgShowLink)));
	}
	// a withdrawal waiting for the user's bank transfer
	if (!transaction.transfer.payto.empty()
		&& transaction.stateMajor == "pending") {
		buttons->AddView(new BButton("show transfer",
			B_TRANSLATE("Bank transfer details…"),
			new BMessage(kMsgShowTransfer)));
	}
	// merchants can refund a completed payment later
	if (transaction.type == "payment" && transaction.stateMajor == "done") {
		buttons->AddView(new BButton("check refund",
			B_TRANSLATE("Check for a refund"),
			new BMessage(kMsgCheckRefundClicked)));
	}
	buttons->AddItem(BSpaceLayoutItem::CreateGlue());

	// "abort" stops a transaction that is still running, such as a
	// payment awaiting confirmation; "delete" only removes history.
	if (transaction.HasAction("abort")) {
		buttons->AddView(new BButton("abort", B_TRANSLATE("Cancel transaction"),
			new BMessage(kMsgAbortClicked)));
	} else if (transaction.HasAction("delete")) {
		buttons->AddView(new BButton("delete", B_TRANSLATE("Delete…"),
			new BMessage(kMsgDeleteClicked)));
	}
	buttons->AddView(closeButton);

	SetDefaultButton(closeButton);
	ResizeToPreferred();
	CenterOnScreen();
}


void
TransactionWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgCopyId:
			CopyTextToClipboard(fTransaction.transactionId.c_str());
			break;
		case kMsgShowLink:
			(new ShareLinkWindow(fTransaction.type == "peer-pull-credit"
					? kShareRequest : kShareSentMoney,
				FormatAmount(fTransaction.amountRaw).String(),
				fTransaction.description.c_str(),
				fTransaction.talerUri.c_str(),
				static_cast<time_t>(fTransaction.expiration)))->Show();
			break;
		case kMsgShowTransfer:
			(new BankTransferWindow(fTransaction))->Show();
			break;
		case kMsgCheckRefundClicked:
			_SendAction(kMsgCheckRefund);
			break;
		case kMsgAbortClicked:
			_SendAction(kMsgAbortTransaction);
			break;
		case kMsgDeleteClicked:
			_SendAction(kMsgDeleteTransaction);
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
TransactionWindow::_SendAction(uint32 what)
{
	BMessage action(what);
	action.AddString("transactionId", fTransaction.transactionId.c_str());
	fTarget.SendMessage(&action);
	Quit();
}

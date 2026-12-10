/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "BankTransferWindow.h"

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <GridLayout.h>
#include <LayoutBuilder.h>
#include <StringView.h>

#include "Formatting.h"
#include "Payto.h"
#include "TextClipboard.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BankTransferWindow"


static const uint32 kMsgCopy = 'copy';
	// "text"
static const float kTextWidth = 38;
	// in ems
static const float kHeadingFontScale = 1.3f;


// The amount as typed in a bank's form: the number without the currency.
static BString
AmountForForm(const std::string& amount)
{
	BString text = FormatAmountString(amount);
	int32 space = text.FindLast(' ');
	if (space > 0)
		text.Truncate(space);
	return text;
}


BankTransferWindow::BankTransferWindow(const TransactionSummary& transaction,
	BankTransferKind kind)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Bank transfer"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE)
{
	bool proof = kind == kAccountProofTransfer;
	const BankTransfer& transfer = proof
		? transaction.kycTransfer : transaction.transfer;

	BStringView* heading = new BStringView("heading", proof
		? B_TRANSLATE("Prove that the bank account is yours")
		: B_TRANSLATE("Transfer the money to the exchange"));
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BView* intro = CreateWrappedText(proof
		? B_TRANSLATE("Make a small bank transfer with these details from the "
			"account below. Only a transfer from that account proves that it "
			"is yours; once the exchange receives it, the transaction goes "
			"on by itself.")
		: B_TRANSLATE("Make a bank transfer from your account with these "
			"details. The coins arrive in this wallet once the exchange has "
			"received the money, usually within one or two working days."),
		kTextWidth, false);

	BView* details = new BView("details", 0);
	BGridLayout* grid = new BGridLayout(B_USE_DEFAULT_SPACING,
		B_USE_SMALL_SPACING);
	details->SetLayout(grid);
	grid->SetInsets(B_USE_DEFAULT_SPACING);

	int32 row = 0;
	if (!transfer.debitPayto.empty()) {
		_AddRow(grid, row++, B_TRANSLATE("From account:"),
			PaytoDisplayName(transfer.debitPayto).c_str(),
			PaytoAccount(transfer.debitPayto).c_str(), true);
	}
	if (!transfer.receiverName.empty()) {
		_AddRow(grid, row++, B_TRANSLATE("Recipient:"),
			transfer.receiverName.c_str(), transfer.receiverName.c_str(),
			false);
	}
	_AddRow(grid, row++, B_TRANSLATE("Account:"),
		PaytoDisplayName(transfer.payto).c_str(),
		PaytoAccount(transfer.payto).c_str(), true);
	_AddRow(grid, row++, B_TRANSLATE("Amount:"),
		FormatAmountString(transfer.amount).String(),
		AmountForForm(transfer.amount).String(), false);
	_AddRow(grid, row++, B_TRANSLATE("Subject:"), transfer.subject.c_str(),
		transfer.subject.c_str(), true);

	BBox* box = new BBox("box");
	box->AddChild(details);

	BView* warning = CreateWrappedText(proof
		? B_TRANSLATE("Copy the subject exactly: it tells the exchange which "
			"account the proof is for.")
		: B_TRANSLATE("Copy the subject exactly: it tells the exchange that "
			"the money is for this wallet. A transfer without it is sent back "
			"to your account."), kTextWidth, false);
	BView* hint = CreateWrappedText(proof
		? B_TRANSLATE("Until the exchange receives it, these details are also "
			"in the transaction.")
		: B_TRANSLATE("Until the money arrives, these details are also in the "
			"transaction."), kTextWidth, true);

	BButton* closeButton = new BButton("close", B_TRANSLATE("Close"),
		new BMessage(B_QUIT_REQUESTED));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(heading)
		.Add(intro)
		.Add(box)
		.Add(warning)
		.Add(hint)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(closeButton)
		.End();

	SetDefaultButton(closeButton);
	ResizeToPreferred();
	CenterOnScreen();
}


void
BankTransferWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgCopy:
			CopyTextToClipboard(message->GetString("text", ""));
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
BankTransferWindow::_AddRow(BGridLayout* grid, int32 row, const char* label,
	const char* value, const char* copyText, bool fixedFont)
{
	BStringView* labelView = new BStringView("label", label);
	labelView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
	BStringView* valueView = new BStringView("value", value);
	if (fixedFont)
		valueView->SetFont(be_fixed_font);
	valueView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BMessage* copy = new BMessage(kMsgCopy);
	copy->AddString("text", copyText);
	BButton* copyButton = new BButton("copy", B_TRANSLATE("Copy"), copy);

	grid->AddView(labelView, 0, row);
	grid->AddView(valueView, 1, row);
	grid->AddView(copyButton, 2, row);
}

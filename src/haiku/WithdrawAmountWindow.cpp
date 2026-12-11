/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WithdrawAmountWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <GridView.h>
#include <LayoutBuilder.h>
#include <SpaceLayoutItem.h>
#include <StringView.h>
#include <TextControl.h>

#include "Amount.h"
#include "Formatting.h"
#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "WithdrawAmountWindow"


static const uint32 kMsgContinue = 'cont';
static const float kTextWidth = 34;
	// in ems
static const float kHeadingFontScale = 1.3f;


WithdrawAmountWindow::WithdrawAmountWindow(const BMessenger& target,
	const BankWithdrawal& withdrawal)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Withdrawal"), B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fWithdrawal(withdrawal),
	fAnswered(false)
{
	BStringView* heading = new BStringView("heading",
		B_TRANSLATE("Withdraw from your bank"));
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BView* intro = CreateWrappedText(B_TRANSLATE("Your bank lets you choose "
		"how much to withdraw into this wallet. Next you check the details "
		"and confirm the withdrawal."), kTextWidth, false);

	// a layout takes items only once it belongs to a view
	BGridView* gridView = new BGridView(B_USE_DEFAULT_SPACING,
		B_USE_SMALL_SPACING);
	BGridLayout* grid = gridView->GridLayout();
	int32 row = 0;
	grid->AddView(new BStringView("exchange label", B_TRANSLATE("Exchange:")),
		0, row);
	grid->AddView(new BStringView("exchange",
		HostOf(withdrawal.exchange.c_str())), 1, row);
	row++;

	fAmountControl = new BTextControl("amount", B_TRANSLATE("Amount:"),
		AmountInputText(withdrawal.amount).String(), NULL);
	fAmountControl->SetExplicitMinSize(BSize(
		be_plain_font->StringWidth("m") * 10, B_SIZE_UNSET));
	grid->AddItem(fAmountControl->CreateLabelLayoutItem(), 0, row);
	// nested in the grid, so that the text control keeps the grid's view
	// as its only parent; it takes items once it is in
	BGroupLayout* amountGroup = new BGroupLayout(B_HORIZONTAL,
		B_USE_SMALL_SPACING);
	grid->AddItem(amountGroup, 1, row);
	amountGroup->AddItem(fAmountControl->CreateTextViewLayoutItem());
	amountGroup->AddView(new BStringView("currency",
		withdrawal.currency.c_str()));
	amountGroup->AddItem(BSpaceLayoutItem::CreateGlue());
	row++;

	BString limits;
	if (!withdrawal.minAmount.empty() && !withdrawal.maxAmount.empty()) {
		limits = B_TRANSLATE("From %min% to %max%");
		limits.ReplaceFirst("%min%",
			FormatAmountString(withdrawal.minAmount));
		limits.ReplaceFirst("%max%",
			FormatAmountString(withdrawal.maxAmount));
	} else if (!withdrawal.maxAmount.empty()) {
		limits = B_TRANSLATE("At most %max%");
		limits.ReplaceFirst("%max%",
			FormatAmountString(withdrawal.maxAmount));
	} else if (!withdrawal.minAmount.empty()) {
		limits = B_TRANSLATE("At least %min%");
		limits.ReplaceFirst("%min%",
			FormatAmountString(withdrawal.minAmount));
	}
	if (!limits.IsEmpty())
		grid->AddView(new BStringView("limits", limits), 1, row);
	grid->SetColumnWeight(0, 0);
	grid->SetColumnWeight(1, 1);

	fErrorView = new BStringView("error", "");
	fErrorView->SetHighColor(tint_color(ui_color(B_FAILURE_COLOR),
		B_DARKEN_1_TINT));
	fErrorView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BButton* continueButton = new BButton("continue",
		B_TRANSLATE("Continue…"), new BMessage(kMsgContinue));
	BButton* cancelButton = new BButton("cancel", B_TRANSLATE("Cancel"),
		new BMessage(B_QUIT_REQUESTED));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(heading)
		.Add(intro)
		.Add(gridView)
		.Add(fErrorView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(continueButton)
		.End();

	SetDefaultButton(continueButton);
	fAmountControl->MakeFocus(true);
	ResizeToPreferred();
	CenterOnScreen();
}


void
WithdrawAmountWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgContinue:
		{
			Amount amount;
			if (!ParseAmountInput(fAmountControl->Text(),
					fWithdrawal.currency, amount)) {
				fErrorView->SetText(B_TRANSLATE("Enter the amount to "
					"withdraw, for example 20."));
				fAmountControl->MakeFocus(true);
				break;
			}
			Amount limit;
			if (Amount::Parse(fWithdrawal.minAmount, limit)
				&& limit.Currency() == amount.Currency()
				&& Amount::Compare(amount, limit) < 0) {
				BString error(B_TRANSLATE("Your bank asks for at least "
					"%min%."));
				error.ReplaceFirst("%min%", FormatAmount(limit));
				fErrorView->SetText(error);
				fAmountControl->MakeFocus(true);
				break;
			}
			if (Amount::Parse(fWithdrawal.maxAmount, limit)
				&& limit.Currency() == amount.Currency()
				&& Amount::Compare(amount, limit) > 0) {
				BString error(B_TRANSLATE("Your bank allows at most "
					"%max%."));
				error.ReplaceFirst("%max%", FormatAmount(limit));
				fErrorView->SetText(error);
				fAmountControl->MakeFocus(true);
				break;
			}

			BMessage chosen(kMsgWithdrawalAmount);
			chosen.AddString("transactionId",
				fWithdrawal.transactionId.c_str());
			chosen.AddString("exchange", fWithdrawal.exchange.c_str());
			chosen.AddString("amount", amount.ToString().c_str());
			chosen.AddString("wireFee", fWithdrawal.wireFee.c_str());
			fAnswered = true;
			fTarget.SendMessage(&chosen);
			Quit();
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


bool
WithdrawAmountWindow::QuitRequested()
{
	// Cancel button, Escape and the close box all end up here.
	if (!fAnswered) {
		fAnswered = true;
		BMessage cancel(kMsgCancelTransaction);
		cancel.AddString("transactionId", fWithdrawal.transactionId.c_str());
		fTarget.SendMessage(&cancel);
	}
	return true;
}

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "PayTemplateWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <GridView.h>
#include <LayoutBuilder.h>
#include <SpaceLayoutItem.h>
#include <StringView.h>
#include <TextControl.h>

#include "Formatting.h"
#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PayTemplateWindow"


static const uint32 kMsgContinue = 'cont';
static const float kTextWidth = 34;
	// in ems
static const float kHeadingFontScale = 1.3f;


PayTemplateWindow::PayTemplateWindow(const BMessenger& target,
	const char* uri, const TemplateOffer& offer)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Payment"), B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fUri(uri),
	fOffer(offer),
	fAmountControl(NULL),
	fSummaryControl(NULL)
{
	BString merchant(offer.merchant.c_str());
	if (merchant.IsEmpty())
		merchant = B_TRANSLATE("The merchant");

	BStringView* heading = new BStringView("heading", merchant);
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BString text(B_TRANSLATE("%merchant% asks you to fill in this order. "
		"Next you see the total, fees included, and confirm the payment."));
	text.ReplaceFirst("%merchant%", merchant);
	BView* intro = CreateWrappedText(text.String(), kTextWidth, false);

	// what the merchant fixed is shown, what it left open is asked; a
	// layout takes items only once it belongs to a view
	BGridView* gridView = new BGridView(B_USE_DEFAULT_SPACING,
		B_USE_SMALL_SPACING);
	BGridLayout* grid = gridView->GridLayout();
	int32 row = 0;
	if (offer.askSummary) {
		fSummaryControl = new BTextControl("summary", B_TRANSLATE("Order:"),
			offer.defaultSummary.c_str(), NULL);
		grid->AddItem(fSummaryControl->CreateLabelLayoutItem(), 0, row);
		grid->AddItem(fSummaryControl->CreateTextViewLayoutItem(), 1, row);
	} else {
		grid->AddView(new BStringView("order label", B_TRANSLATE("Order:")),
			0, row);
		grid->AddView(new BStringView("order", offer.summary.c_str()), 1, row);
	}
	row++;
	if (offer.askAmount) {
		fAmountControl = new BTextControl("amount", B_TRANSLATE("Amount:"),
			AmountInputText(offer.defaultAmount).String(), NULL);
		fAmountControl->SetExplicitMinSize(BSize(
			be_plain_font->StringWidth("m") * 10, B_SIZE_UNSET));
		grid->AddItem(fAmountControl->CreateLabelLayoutItem(), 0, row);
		// a layout nested in the grid, so that the text control keeps the
		// grid's view as its only parent; it takes items once it is in
		BGroupLayout* amountGroup = new BGroupLayout(B_HORIZONTAL,
			B_USE_SMALL_SPACING);
		grid->AddItem(amountGroup, 1, row);
		amountGroup->AddItem(fAmountControl->CreateTextViewLayoutItem());
		amountGroup->AddView(new BStringView("currency",
			offer.currency.c_str()));
		amountGroup->AddItem(BSpaceLayoutItem::CreateGlue());
	} else {
		grid->AddView(new BStringView("amount label", B_TRANSLATE("Amount:")),
			0, row);
		grid->AddView(new BStringView("amount",
			FormatAmountString(offer.amount)), 1, row);
	}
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
	if (fAmountControl != NULL)
		fAmountControl->MakeFocus(true);
	else if (fSummaryControl != NULL)
		fSummaryControl->MakeFocus(true);
	ResizeToPreferred();
	CenterOnScreen();
}


void
PayTemplateWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgContinue:
		{
			BMessage pay(kMsgPayTemplate);
			pay.AddString("uri", fUri);

			if (fAmountControl != NULL) {
				Amount amount;
				if (!ParseAmountInput(fAmountControl->Text(), fOffer.currency,
						amount)) {
					fErrorView->SetText(B_TRANSLATE("Enter the amount to pay, "
						"for example 5."));
					fAmountControl->MakeFocus(true);
					break;
				}
				pay.AddString("amount", amount.ToString().c_str());
			} else
				pay.AddString("amount", "");

			if (fSummaryControl != NULL) {
				BString summary(fSummaryControl->Text());
				summary.Trim();
				// the merchant refuses an order without one
				if (summary.IsEmpty()) {
					fErrorView->SetText(B_TRANSLATE("Enter what the payment "
						"is for."));
					fSummaryControl->MakeFocus(true);
					break;
				}
				pay.AddString("summary", summary);
			} else
				pay.AddString("summary", "");

			fTarget.SendMessage(&pay);
			Quit();
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}

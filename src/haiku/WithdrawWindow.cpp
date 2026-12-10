/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WithdrawWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <TextControl.h>

#include "Formatting.h"
#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "WithdrawWindow"


static const uint32 kMsgContinue = 'cont';
static const uint32 kMsgExchangeChanged = 'exch';
static const float kTextWidth = 34;
	// in ems
static const float kHeadingFontScale = 1.3f;


WithdrawWindow::WithdrawWindow(const BMessenger& target,
	const std::vector<ExchangeSummary>& exchanges, const std::string& exchange,
	const std::string& amount)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Withdraw by bank transfer"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fExchanges(exchanges)
{
	BStringView* heading = new BStringView("heading", Title());
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BView* intro = CreateWrappedText(B_TRANSLATE("You transfer money from "
		"your bank account to an exchange, which then issues the "
		"corresponding coins to this wallet. This works with any bank; if "
		"your bank offers GNU Taler, starting the withdrawal on its website "
		"is quicker."), kTextWidth, false);

	BPopUpMenu* exchangeMenu = new BPopUpMenu("exchange");
	for (size_t i = 0; i < fExchanges.size(); i++) {
		BString label(HostOf(fExchanges[i].baseUrl.c_str()));
		label << " (" << fExchanges[i].currency.c_str() << ")";
		exchangeMenu->AddItem(new BMenuItem(label,
			new BMessage(kMsgExchangeChanged)));
	}
	int32 selected = 0;
	for (size_t i = 0; i < fExchanges.size(); i++) {
		if (fExchanges[i].baseUrl == exchange)
			selected = static_cast<int32>(i);
	}
	if (exchangeMenu->CountItems() > 0)
		exchangeMenu->ItemAt(selected)->SetMarked(true);
	fExchangeField = new BMenuField("exchange", NULL, exchangeMenu);
	fExchangeField->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	BStringView* exchangeLabel = new BStringView("exchange label",
		B_TRANSLATE("Exchange:"));

	fAmountControl = new BTextControl("amount", B_TRANSLATE("Amount:"),
		AmountInputText(amount).String(), NULL);
	fAmountControl->SetExplicitMinSize(BSize(
		be_plain_font->StringWidth("m") * 10, B_SIZE_UNSET));
	fCurrencyView = new BStringView("currency", "");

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
		.AddGrid(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)
			.Add(exchangeLabel, 0, 0)
			.Add(fExchangeField, 1, 0)
			.Add(fAmountControl->CreateLabelLayoutItem(), 0, 1)
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING, 1, 1)
				.Add(fAmountControl->CreateTextViewLayoutItem())
				.Add(fCurrencyView)
				.AddGlue()
			.End()
			.SetColumnWeight(0, 0)
			.SetColumnWeight(1, 1)
		.End()
		.Add(fErrorView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(continueButton)
		.End();

	_UpdateCurrency();
	SetDefaultButton(continueButton);
	fAmountControl->MakeFocus(true);
	ResizeToPreferred();
	CenterOnScreen();
}


void
WithdrawWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgExchangeChanged:
			_UpdateCurrency();
			break;

		case kMsgContinue:
		{
			const ExchangeSummary* exchange = _SelectedExchange();
			if (exchange == NULL)
				break;

			Amount amount;
			if (!ParseAmountInput(fAmountControl->Text(), exchange->currency,
					amount) || amount.IsZero()) {
				fErrorView->SetText(B_TRANSLATE("Enter the amount to "
					"withdraw, for example 50."));
				fAmountControl->MakeFocus(true);
				break;
			}

			BMessage withdraw(kMsgWithdrawManually);
			withdraw.AddString("exchange", exchange->baseUrl.c_str());
			withdraw.AddString("amount", amount.ToString().c_str());
			fTarget.SendMessage(&withdraw);
			Quit();
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


const ExchangeSummary*
WithdrawWindow::_SelectedExchange() const
{
	BMenu* menu = fExchangeField->Menu();
	int32 index = menu->IndexOf(menu->FindMarked());
	if (index < 0 || index >= static_cast<int32>(fExchanges.size()))
		return NULL;
	return &fExchanges[index];
}


void
WithdrawWindow::_UpdateCurrency()
{
	const ExchangeSummary* exchange = _SelectedExchange();
	fCurrencyView->SetText(exchange != NULL ? exchange->currency.c_str() : "");
}

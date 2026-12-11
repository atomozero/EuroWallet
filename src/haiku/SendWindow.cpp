/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "SendWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringView.h>
#include <TextControl.h>

#include <algorithm>

#include "Formatting.h"
#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SendWindow"


static const uint32 kMsgContinue = 'cont';
static const uint32 kMsgCurrencyChanged = 'curc';
static const uint32 kMsgAll = 'all ';
static const float kTextWidth = 34;
	// in ems
static const float kHeadingFontScale = 1.3f;
static const int32 kDefaultValidityIndex = 1;


static void
SetSmallFont(BView* view)
{
	BFont font(be_plain_font);
	font.SetSize(font.Size() * 0.9f);
	view->SetFont(&font);
}


// Labels stay as wide as the longest one: otherwise they get the
// spare width.
static BLayoutItem*
LabelItem(BLayoutItem* item, float width)
{
	item->SetExplicitMaxSize(BSize(width, B_SIZE_UNSET));
	return item;
}


// Fields fill the column: otherwise the labels get the spare width.
static BLayoutItem*
Unlimited(BLayoutItem* item)
{
	item->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	return item;
}


SendWindow::SendWindow(const BMessenger& target,
	const std::vector<Balance>& balances, send_window_mode mode)
	:
	BWindow(BRect(0, 0, 100, 100), mode == kRequestMoneyMode
			? B_TRANSLATE("Request money") : B_TRANSLATE("Send money"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fMode(mode),
	fBalances(balances)
{
	BStringView* heading = new BStringView("heading", Title());
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BView* intro = CreateWrappedText(fMode == kRequestMoneyMode
		? B_TRANSLATE("SkeiWallet prepares a link that asks for the money. "
			"You pass it on to the payer, who pays it with a GNU Taler "
			"wallet. If nobody pays it in time, the request expires.")
		: B_TRANSLATE("SkeiWallet prepares a link for the money. You pass it "
			"on to the recipient, who accepts it with a GNU Taler wallet. If "
			"nobody accepts it in time, the money comes back to you."),
		kTextWidth, false);

	fAmountControl = new BTextControl("amount", B_TRANSLATE("Amount:"), "",
		NULL);
	fAmountControl->SetExplicitMinSize(BSize(
		be_plain_font->StringWidth("m") * 10, B_SIZE_UNSET));

	// with a single currency there is nothing to choose
	BView* currencyView;
	fCurrencyField = NULL;
	if (fBalances.size() == 1) {
		currencyView = new BStringView("currency",
			fBalances[0].currency.c_str());
	} else {
		BPopUpMenu* currencyMenu = new BPopUpMenu("currency");
		for (size_t i = 0; i < fBalances.size(); i++) {
			currencyMenu->AddItem(new BMenuItem(fBalances[i].currency.c_str(),
				new BMessage(kMsgCurrencyChanged)));
		}
		if (currencyMenu->CountItems() > 0)
			currencyMenu->ItemAt(0)->SetMarked(true);
		fCurrencyField = new BMenuField("currency", NULL, currencyMenu);
		currencyView = fCurrencyField;
	}

	// what can be sent, fees included; a request has no such limit
	fAllButton = new BButton("all", B_TRANSLATE("All"), new BMessage(kMsgAll));

	fAvailableView = new BStringView("available", "");
	fAvailableView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
	SetSmallFont(fAvailableView);
	// in a grid the narrowest maximum limits the whole column
	fAvailableView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fSummaryControl = new BTextControl("summary", B_TRANSLATE("Purpose:"), "",
		NULL);
	fSummaryControl->TextView()->SetMaxBytes(100);

	BPopUpMenu* validityMenu = new BPopUpMenu("validity");
	static const int32 kDays[] = { 1, 3, 7 };
	const char* labels[] = { B_TRANSLATE("1 day"), B_TRANSLATE("3 days"),
		B_TRANSLATE("1 week") };
	for (int32 i = 0; i < 3; i++) {
		BMessage* message = new BMessage('vald');
		message->AddInt32("days", kDays[i]);
		validityMenu->AddItem(new BMenuItem(labels[i], message));
	}
	validityMenu->ItemAt(kDefaultValidityIndex)->SetMarked(true);
	// a menu field's own label item takes its divider, not its text width
	fValidityField = new BMenuField("validity", NULL, validityMenu);
	fValidityField->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	BStringView* validityLabel = new BStringView("validity label",
		B_TRANSLATE("Valid for:"));

	fErrorView = new BStringView("error", "");
	fErrorView->SetHighColor(tint_color(ui_color(B_FAILURE_COLOR),
		B_DARKEN_1_TINT));
	fErrorView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BButton* continueButton = new BButton("continue",
		B_TRANSLATE("Continue…"), new BMessage(kMsgContinue));
	BButton* cancelButton = new BButton("cancel", B_TRANSLATE("Cancel"),
		new BMessage(B_QUIT_REQUESTED));

	float labelWidth = 0;
	const char* labelTexts[] = { fAmountControl->Label(),
		fSummaryControl->Label(), validityLabel->Text() };
	for (size_t i = 0; i < sizeof(labelTexts) / sizeof(labelTexts[0]); i++) {
		labelWidth = std::max(labelWidth,
			be_plain_font->StringWidth(labelTexts[i]));
	}
	labelWidth += be_plain_font->Size();

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(heading)
		.Add(intro)
		.AddGrid(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)
			.Add(LabelItem(fAmountControl->CreateLabelLayoutItem(),
				labelWidth), 0, 0)
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING, 1, 0)
				.Add(fAmountControl->CreateTextViewLayoutItem())
				.Add(currencyView)
				.Add(fAllButton)
				.AddGlue()
			.End()
			.Add(fAvailableView, 1, 1)
			.Add(LabelItem(fSummaryControl->CreateLabelLayoutItem(),
				labelWidth), 0, 2)
			.Add(Unlimited(fSummaryControl->CreateTextViewLayoutItem()), 1, 2)
			.Add(validityLabel, 0, 3)
			.Add(fValidityField, 1, 3)
			.SetColumnWeight(0, 0)
			.SetColumnWeight(1, 1)
		.End()
		.Add(fErrorView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(continueButton)
		.End();

	if (fMode == kRequestMoneyMode) {
		fAvailableView->Hide();
		fAllButton->Hide();
	}
	_UpdateAvailable();
	SetDefaultButton(continueButton);
	fAmountControl->MakeFocus(true);
	ResizeToPreferred();
	CenterOnScreen();
}


void
SendWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgCurrencyChanged:
			_UpdateAvailable();
			break;

		case kMsgAll:
		{
			const Balance* balance = _SelectedBalance();
			if (balance == NULL)
				break;
			_ShowError("");
			fAllButton->SetEnabled(false);
			BMessage ask(kMsgAskMaxAmount);
			ask.AddString("kind", "send");
			ask.AddString("currency", balance->currency.c_str());
			ask.AddMessenger("window", BMessenger(this));
			fTarget.SendMessage(&ask);
			break;
		}

		case kMsgMaxAmount:
		{
			fAllButton->SetEnabled(true);
			Amount amount;
			if (message->HasString("error")) {
				_ShowError(message->GetString("error", ""));
			} else if (!Amount::Parse(message->GetString("amount", ""), amount)
				|| amount.IsZero()) {
				_ShowError(B_TRANSLATE("No money can be sent right now."));
			} else {
				fAmountControl->SetText(
					AmountInputText(amount.ToString()).String());
				_ShowError("");
			}
			break;
		}

		case kMsgContinue:
		{
			const Balance* balance = _SelectedBalance();
			if (balance == NULL)
				break;

			Amount amount;
			if (!ParseAmountInput(fAmountControl->Text(), balance->currency,
					amount)) {
				BString error(fMode == kRequestMoneyMode
					? B_TRANSLATE("Enter the amount to ask for, for example "
						"%example%.")
					: B_TRANSLATE("Enter the amount to send, for example "
						"%example%."));
				error.ReplaceFirst("%example%", AmountInputExample());
				_ShowError(error.String());
				fAmountControl->MakeFocus(true);
				break;
			}
			if (fMode == kSendMoneyMode
				&& Amount::Compare(amount, balance->available) > 0) {
				_ShowError(B_TRANSLATE("The amount is more than the money "
					"available."));
				fAmountControl->MakeFocus(true);
				break;
			}
			BString summary(fSummaryControl->Text());
			summary.Trim();
			if (summary.IsEmpty()) {
				_ShowError(fMode == kRequestMoneyMode
					? B_TRANSLATE("Enter a purpose: the payer sees it before "
						"paying.")
					: B_TRANSLATE("Enter a purpose: the recipient sees it "
						"before accepting the money."));
				fSummaryControl->MakeFocus(true);
				break;
			}

			int32 days = 3;
			BMenuItem* item = fValidityField->Menu()->FindMarked();
			if (item != NULL && item->Message() != NULL)
				days = item->Message()->GetInt32("days", days);

			BMessage send(fMode == kRequestMoneyMode
				? kMsgRequestMoney : kMsgSendMoney);
			send.AddString("amount", amount.ToString().c_str());
			send.AddString("summary", summary);
			send.AddInt32("days", days);
			send.AddString("scopeType", balance->scopeType.c_str());
			send.AddString("scopeUrl", balance->scopeUrl.c_str());
			fTarget.SendMessage(&send);
			Quit();
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


const Balance*
SendWindow::_SelectedBalance() const
{
	if (fCurrencyField == NULL)
		return fBalances.empty() ? NULL : &fBalances[0];
	int32 index = fCurrencyField->Menu()->IndexOf(
		fCurrencyField->Menu()->FindMarked());
	if (index < 0 || index >= static_cast<int32>(fBalances.size()))
		return NULL;
	return &fBalances[index];
}


void
SendWindow::_UpdateAvailable()
{
	const Balance* balance = _SelectedBalance();
	if (balance == NULL)
		return;
	BString text(B_TRANSLATE("Available: %amount%"));
	text.ReplaceFirst("%amount%", FormatAmount(balance->available));
	fAvailableView->SetText(text);
}


void
SendWindow::_ShowError(const char* text)
{
	fErrorView->SetText(text);
}

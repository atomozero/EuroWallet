/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "DepositWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <SpaceLayoutItem.h>
#include <StringView.h>
#include <TextControl.h>

#include <algorithm>

#include "Formatting.h"
#include "Payto.h"
#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "DepositWindow"


static const uint32 kMsgContinue = 'cont';
static const float kTextWidth = 34;
	// in ems
static const float kHeadingFontScale = 1.3f;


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


DepositWindow::DepositWindow(const BMessenger& target, const Balance& balance,
	const std::vector<std::string>& bankHosts)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Transfer to a bank account"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fBalance(balance),
	fBankHosts(bankHosts),
	fBankField(NULL)
{
	BStringView* heading = new BStringView("heading",
		B_TRANSLATE("Transfer to a bank account"));
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BView* intro = CreateWrappedText(B_TRANSLATE("The exchange turns the "
		"coins back into money and transfers it to the bank account you "
		"enter here."), kTextWidth, false);

	fHolderControl = new BTextControl("holder",
		B_TRANSLATE("Account holder:"), "", NULL);
	fAccountControl = new BTextControl("account", fBankHosts.empty()
		? B_TRANSLATE("IBAN:") : B_TRANSLATE("Account:"), "", NULL);
	fAccountControl->SetExplicitMinSize(BSize(
		be_plain_font->StringWidth("m") * 22, B_SIZE_UNSET));

	fAmountControl = new BTextControl("amount", B_TRANSLATE("Amount:"), "",
		NULL);
	BStringView* currencyView = new BStringView("currency",
		fBalance.currency.c_str());
	BString availableText(B_TRANSLATE("Available: %amount%"));
	availableText.ReplaceFirst("%amount%", FormatAmount(fBalance.available));
	BStringView* availableView = new BStringView("available", availableText);
	availableView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
	BFont smallFont(be_plain_font);
	smallFont.SetSize(smallFont.Size() * 0.9f);
	availableView->SetFont(&smallFont);
	// in a grid the narrowest maximum limits the whole column
	availableView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fErrorView = new BStringView("error", "");
	fErrorView->SetHighColor(tint_color(ui_color(B_FAILURE_COLOR),
		B_DARKEN_1_TINT));
	fErrorView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	BButton* continueButton = new BButton("continue",
		B_TRANSLATE("Continue…"), new BMessage(kMsgContinue));
	BButton* cancelButton = new BButton("cancel", B_TRANSLATE("Cancel"),
		new BMessage(B_QUIT_REQUESTED));

	const char* labelTexts[] = { fHolderControl->Label(),
		fAccountControl->Label(), fAmountControl->Label(),
		B_TRANSLATE("Bank:") };
	float labelWidth = 0;
	for (size_t i = 0; i < sizeof(labelTexts) / sizeof(labelTexts[0]); i++) {
		labelWidth = std::max(labelWidth,
			be_plain_font->StringWidth(labelTexts[i]));
	}
	labelWidth += be_plain_font->Size();

	BGridLayout* grid;
	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(heading)
		.Add(intro)
		.AddGrid(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)
			.GetLayout(&grid)
		.End()
		.Add(fErrorView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(continueButton)
		.End();

	int32 row = 0;
	grid->AddItem(LabelItem(fHolderControl->CreateLabelLayoutItem(),
		labelWidth), 0, row);
	grid->AddItem(Unlimited(fHolderControl->CreateTextViewLayoutItem()), 1,
		row++);
	if (!fBankHosts.empty()) {
		// a demo or test bank, where accounts have names instead of IBANs;
		// with a single one there is nothing to choose
		BView* bankView;
		if (fBankHosts.size() == 1) {
			bankView = new BStringView("bank", fBankHosts[0].c_str());
			// in a grid the narrowest maximum limits the whole column
			bankView->SetExplicitMaxSize(
				BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
		} else {
			BPopUpMenu* bankMenu = new BPopUpMenu("bank");
			for (size_t i = 0; i < fBankHosts.size(); i++)
				bankMenu->AddItem(new BMenuItem(fBankHosts[i].c_str(), NULL));
			bankMenu->ItemAt(0)->SetMarked(true);
			fBankField = new BMenuField("bank", NULL, bankMenu);
			fBankField->SetExplicitMaxSize(
				BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
			bankView = fBankField;
		}
		BStringView* bankLabel = new BStringView("bank label",
			B_TRANSLATE("Bank:"));
		bankLabel->SetExplicitMaxSize(BSize(labelWidth, B_SIZE_UNSET));
		grid->AddView(bankLabel, 0, row);
		grid->AddView(bankView, 1, row++);
	}
	grid->AddItem(LabelItem(fAccountControl->CreateLabelLayoutItem(),
		labelWidth), 0, row);
	grid->AddItem(Unlimited(fAccountControl->CreateTextViewLayoutItem()), 1,
		row++);
	grid->AddItem(LabelItem(fAmountControl->CreateLabelLayoutItem(),
		labelWidth), 0, row);
	// a plain layout: BLayoutBuilder::Group would make a view of its own,
	// and the text control would end up with two parents
	BGroupLayout* amountGroup = new BGroupLayout(B_HORIZONTAL,
		B_USE_SMALL_SPACING);
	grid->AddItem(amountGroup, 1, row++);
	amountGroup->AddItem(fAmountControl->CreateTextViewLayoutItem());
	amountGroup->AddView(currencyView);
	amountGroup->AddItem(BSpaceLayoutItem::CreateGlue());
	grid->AddView(availableView, 1, row++);
	grid->SetColumnWeight(0, 0);
	grid->SetColumnWeight(1, 1);

	SetDefaultButton(continueButton);
	fHolderControl->MakeFocus(true);
	ResizeToPreferred();
	CenterOnScreen();
}


void
DepositWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgContinue:
		{
			BString holder(fHolderControl->Text());
			holder.Trim();
			if (holder.IsEmpty()) {
				_ShowError(B_TRANSLATE("Enter the name of the account "
					"holder, as the bank knows it."));
				fHolderControl->MakeFocus(true);
				break;
			}

			std::string payto;
			if (fBankHosts.empty()) {
				std::string iban = NormalizeIban(fAccountControl->Text());
				if (!IsValidIban(iban)) {
					_ShowError(B_TRANSLATE("This IBAN is not valid: check it "
						"for typing errors."));
					fAccountControl->MakeFocus(true);
					break;
				}
				payto = IbanPayto(iban, holder.String());
			} else {
				BString account(fAccountControl->Text());
				account.Trim();
				if (account.IsEmpty() || account.FindFirst('/') >= 0
					|| account.FindFirst(' ') >= 0) {
					_ShowError(B_TRANSLATE("Enter the account name, as shown "
						"by the bank."));
					fAccountControl->MakeFocus(true);
					break;
				}
				BMenuItem* bank = fBankField != NULL
					? fBankField->Menu()->FindMarked() : NULL;
				payto = TalerBankPayto(bank != NULL ? bank->Label()
						: fBankHosts[0].c_str(),
					account.String(), holder.String());
			}

			Amount amount;
			if (!ParseAmountInput(fAmountControl->Text(), fBalance.currency,
					amount)) {
				_ShowError(B_TRANSLATE("Enter the amount to transfer, for "
					"example 12,50."));
				fAmountControl->MakeFocus(true);
				break;
			}
			if (Amount::Compare(amount, fBalance.available) > 0) {
				_ShowError(B_TRANSLATE("The amount is more than the money "
					"available."));
				fAmountControl->MakeFocus(true);
				break;
			}

			BMessage deposit(kMsgDepositMoney);
			deposit.AddString("payto", payto.c_str());
			deposit.AddString("amount", amount.ToString().c_str());
			deposit.AddString("holder", holder);
			fTarget.SendMessage(&deposit);
			Quit();
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
DepositWindow::_ShowError(const char* text)
{
	fErrorView->SetText(text);
}

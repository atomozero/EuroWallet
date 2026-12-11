/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "BankAccountsWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollView.h>
#include <StringView.h>

#include "JsonValue.h"
#include "Payto.h"
#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "BankAccountsWindow"


static const uint32 kMsgSelectionChanged = 'slch';
static const uint32 kMsgForget = 'fgt ';
static const float kTextWidth = 34;
	// in ems
static const float kHeadingFontScale = 1.3f;


BankAccountsWindow::BankAccountsWindow(const BMessenger& target)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Bank accounts"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE),
	fTarget(target)
{
	BStringView* heading = new BStringView("heading",
		B_TRANSLATE("Bank accounts"));
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BView* intro = CreateWrappedText(B_TRANSLATE("SkeiWallet offers these "
		"accounts when you transfer money to a bank account. The accounts "
		"you withdraw from are remembered too. Forgetting an account does "
		"not change any transfer."), kTextWidth, false);

	fList = new BListView("accounts");
	fList->SetSelectionMessage(new BMessage(kMsgSelectionChanged));
	BScrollView* scrollView = new BScrollView("scroll", fList, 0, false,
		true);
	float lineHeight = be_plain_font->Size() * 1.6f;
	scrollView->SetExplicitMinSize(BSize(B_SIZE_UNSET, lineHeight * 6));

	fEmptyView = new BStringView("empty",
		B_TRANSLATE("No bank account is remembered yet."));
	fEmptyView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);

	fForgetButton = new BButton("forget", B_TRANSLATE("Forget"),
		new BMessage(kMsgForget));
	BButton* closeButton = new BButton("close", B_TRANSLATE("Close"),
		new BMessage(B_QUIT_REQUESTED));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(heading)
		.Add(intro)
		.Add(scrollView)
		.Add(fEmptyView)
		.AddGroup(B_HORIZONTAL)
			.Add(fForgetButton)
			.AddGlue()
			.Add(closeButton)
		.End();

	_UpdateButtons();
	ResizeToPreferred();
	CenterOnScreen();
}


BankAccountsWindow::~BankAccountsWindow()
{
	_ClearList();
}


void
BankAccountsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgBankAccountsUpdated:
			_SetAccounts(message);
			break;

		case kMsgSelectionChanged:
			_UpdateButtons();
			break;

		case kMsgForget:
		{
			int32 index = fList->CurrentSelection();
			if (index < 0 || index >= (int32)fAccounts.size())
				break;
			BMessage forget(kMsgForgetBankAccount);
			forget.AddString("id", fAccounts[index].id.c_str());
			fTarget.SendMessage(&forget);
			fForgetButton->SetEnabled(false);
			break;
		}

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
BankAccountsWindow::_SetAccounts(const BMessage* message)
{
	JsonValue result;
	std::vector<BankAccount> accounts;
	if (!JsonValue::Parse(message->GetString("result", "{}"), result)
		|| !ParseBankAccounts(result, accounts)) {
		return;
	}

	fAccounts = accounts;
	_ClearList();
	for (size_t i = 0; i < fAccounts.size(); i++) {
		const BankAccount& account = fAccounts[i];
		BString name(account.label.c_str());
		if (name.IsEmpty())
			name = account.holder.c_str();
		BString text(PaytoDisplayName(account.paytoUri).c_str());
		if (!name.IsEmpty())
			text.Prepend(BString(name) << " · ");
		if (!account.currencies.empty()) {
			text << " (";
			for (size_t j = 0; j < account.currencies.size(); j++) {
				if (j > 0)
					text << ", ";
				text << account.currencies[j].c_str();
			}
			text << ")";
		}
		fList->AddItem(new BStringItem(text));
	}
	_UpdateButtons();
}


void
BankAccountsWindow::_ClearList()
{
	// the list does not own its items
	for (int32 i = fList->CountItems() - 1; i >= 0; i--)
		delete fList->RemoveItem(i);
}


void
BankAccountsWindow::_UpdateButtons()
{
	fForgetButton->SetEnabled(fList->CurrentSelection() >= 0);
	if (fAccounts.empty()) {
		if (fEmptyView->IsHidden(fEmptyView))
			fEmptyView->Show();
	} else if (!fEmptyView->IsHidden(fEmptyView))
		fEmptyView->Hide();
}

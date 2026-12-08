/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "MainWindow.h"

#include <Application.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuItem.h>
#include <ScrollView.h>
#include <SeparatorView.h>
#include <StringView.h>

#include <vector>

#include "JsonValue.h"
#include "TransactionItem.h"
#include "WalletMessages.h"
#include "WalletModels.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


static const float kBalanceFontScale = 2.0f;
static const float kMinListWidthEms = 32.0f;
static const float kMinListHeightEms = 22.0f;


MainWindow::MainWindow()
	:
	BWindow(BRect(100, 100, 560, 640), B_TRANSLATE_SYSTEM_NAME("EuroWallet"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE)
{
	fBalanceView = new BStringView("balance", "–");
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kBalanceFontScale);
	fBalanceView->SetFont(&font);
	fBalanceView->SetAlignment(B_ALIGN_CENTER);

	fPendingView = new BStringView("pending", "");
	fPendingView->SetAlignment(B_ALIGN_CENTER);

	fTransactionList = new BListView("transactions");
	BScrollView* scrollView = new BScrollView("scroll", fTransactionList, 0,
		false, true);
	// The layout would otherwise shrink the window to the list's tiny
	// minimum; keep room for a readable description and amount.
	float fontSize = be_plain_font->Size();
	scrollView->SetExplicitMinSize(BSize(fontSize * kMinListWidthEms,
		fontSize * kMinListHeightEms));

	fStatusView = new BStringView("status", B_TRANSLATE("Connecting…"));
	fStatusView->SetExplicitMinSize(BSize(0, B_SIZE_UNSET));

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(_BuildMenuBar())
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS)
			.Add(fBalanceView)
			.Add(fPendingView)
			.Add(scrollView, 1.0f)
			.Add(fStatusView)
		.End();
}


MainWindow::~MainWindow()
{
	_RemoveAllTransactions();
}


BMenuBar*
MainWindow::_BuildMenuBar()
{
	BMenuBar* menuBar = new BMenuBar("menu bar");

	BMenu* walletMenu = new BMenu(B_TRANSLATE("Wallet"));
	BMenuItem* item = new BMenuItem(B_TRANSLATE("Open Taler URI…"),
		new BMessage(kMsgShowOpenUriWindow), 'O');
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Paste Taler URI"),
		new BMessage(kMsgPasteUri), 'V', B_SHIFT_KEY);
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	walletMenu->AddSeparatorItem();
	item = new BMenuItem(B_TRANSLATE("Refresh"), new BMessage(kMsgRefresh), 'R');
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	walletMenu->AddSeparatorItem();
	item = new BMenuItem(B_TRANSLATE("About EuroWallet"),
		new BMessage(B_ABOUT_REQUESTED));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	walletMenu->AddItem(new BMenuItem(B_TRANSLATE("Quit"),
		new BMessage(B_QUIT_REQUESTED), 'Q'));

	menuBar->AddItem(walletMenu);
	return menuBar;
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgBalancesUpdated:
			_UpdateBalances(message->GetString("result", "{}"));
			break;
		case kMsgTransactionsUpdated:
			_UpdateTransactions(message->GetString("result", "{}"));
			break;
		case kMsgSetStatus:
			fStatusView->SetText(message->GetString("text", ""));
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
MainWindow::_UpdateBalances(const char* json)
{
	JsonValue result;
	std::vector<Balance> balances;
	if (!JsonValue::Parse(json, result) || !ParseBalances(result, balances))
		return;

	if (balances.empty()) {
		fBalanceView->SetText(B_TRANSLATE("No money yet"));
		fPendingView->SetText(
			B_TRANSLATE("Withdraw from your bank with a taler://withdraw link"));
		return;
	}

	// One line per currency/scope; the first one is shown large.
	BString balanceText = TransactionItem::FormatAmount(balances[0].available);
	BString pendingText;
	for (size_t i = 1; i < balances.size(); i++) {
		if (!pendingText.IsEmpty())
			pendingText << "   ";
		pendingText << TransactionItem::FormatAmount(balances[i].available);
	}
	for (size_t i = 0; i < balances.size(); i++) {
		if (!balances[i].pendingIncoming.IsZero()) {
			BString incoming(B_TRANSLATE("incoming: %amount%"));
			incoming.ReplaceFirst("%amount%",
				TransactionItem::FormatAmount(balances[i].pendingIncoming));
			if (!pendingText.IsEmpty())
				pendingText << "   ";
			pendingText << incoming;
		}
	}

	fBalanceView->SetText(balanceText.String());
	fPendingView->SetText(pendingText.String());
}


void
MainWindow::_UpdateTransactions(const char* json)
{
	JsonValue result;
	std::vector<TransactionSummary> transactions;
	if (!JsonValue::Parse(json, result)
		|| !ParseTransactions(result, transactions)) {
		return;
	}

	_RemoveAllTransactions();
	for (size_t i = 0; i < transactions.size(); i++)
		fTransactionList->AddItem(new TransactionItem(transactions[i]));
}


void
MainWindow::_RemoveAllTransactions()
{
	for (int32 i = fTransactionList->CountItems() - 1; i >= 0; i--)
		delete fTransactionList->RemoveItem(i);
}

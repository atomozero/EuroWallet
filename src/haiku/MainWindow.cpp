/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "MainWindow.h"

#include <time.h>

#include <Application.h>
#include <Bitmap.h>
#include <Button.h>
#include <CardLayout.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <ControlLook.h>
#include <IconUtils.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuBar.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Mime.h>
#include <PopUpMenu.h>
#include <Resources.h>
#include <SeparatorView.h>
#include <StringFormat.h>
#include <StringView.h>
#include <TextControl.h>
#include <TimeFormat.h>

#include <vector>

#include "ConnectionView.h"
#include "Formatting.h"
#include "JsonValue.h"
#include "TransactionColumns.h"
#include "TransactionWindow.h"
#include "WalletMessages.h"
#include "WalletModels.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


static const uint32 kMsgShowTransaction = 'shtx';
static const uint32 kMsgSearchChanged = 'srch';
static const uint32 kMsgFilterChanged = 'fltr';

static const float kBalanceFontScale = 2.2f;
static const float kNoticeTitleFontScale = 1.2f;
static const float kSmallFontScale = 0.9f;

// column widths, in multiples of the plain font size
static const float kWindowWidthEms = 66.0f;
static const float kWindowHeightEms = 40.0f;
static const float kDateColumnEms = 13.0f;
static const float kDescriptionColumnEms = 16.0f;
static const float kTypeColumnEms = 9.0f;
static const float kStateColumnEms = 14.0f;
static const float kAmountColumnEms = 9.0f;
static const float kMinListHeightEms = 18.0f;

// button icons are drawn for this size, scaled with the font
static const int32 kButtonIconSize = 16;

enum {
	kListCard = 0,
	kNoticeCard
};


static BStringView*
MutedLabel(const char* name, const char* text, bool small)
{
	BStringView* view = new BStringView(name, text);
	view->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
	// a string view's maximum is its text width, which would otherwise
	// cap the width of the whole window
	view->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	if (small) {
		BFont font(be_plain_font);
		font.SetSize(font.Size() * kSmallFontScale);
		view->SetFont(&font);
	}
	return view;
}


// Puts the vector icon named like the button (ButtonIcons.rdef, generated
// by artwork/make_button_icons.py) next to its label. Without it the
// button keeps its label only.
static void
SetButtonIcon(BButton* button)
{
	BResources* resources = BApplication::AppResources();
	if (resources == NULL)
		return;

	size_t size;
	const void* data = resources->LoadResource(B_VECTOR_ICON_TYPE,
		button->Name(), &size);
	if (data == NULL)
		return;

	BBitmap icon(BRect(BPoint(0, 0),
		BControlLook::ComposeIconSize(kButtonIconSize)), B_RGBA32);
	if (icon.InitCheck() != B_OK
		|| BIconUtils::GetVectorIcon(static_cast<const uint8*>(data), size,
			&icon) != B_OK) {
		return;
	}
	button->SetIcon(&icon);
}


MainWindow::MainWindow()
	:
	BWindow(BRect(100, 100, 100 + kWindowWidthEms * be_plain_font->Size(),
			100 + kWindowHeightEms * be_plain_font->Size()),
		B_TRANSLATE_SYSTEM_NAME("SkeiWallet"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_QUIT_ON_WINDOW_CLOSE),
	fWholeHistory(false),
	fFilter(kHistoryAll),
	fConnected(false),
	fHaveBalances(false)
{
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(_BuildMenuBar())
		.Add(_BuildHeader())
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(_BuildSearchBar())
		.Add(_BuildList(), 1.0f)
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(_BuildStatusBar());

	BMessage connecting(kMsgSetConnection);
	connecting.AddInt32("state", kConnecting);
	connecting.AddString("text",
		B_TRANSLATE("Connecting to the wallet service…"));
	_SetConnection(&connecting);
}


BMenuBar*
MainWindow::_BuildMenuBar()
{
	BMenuBar* menuBar = new BMenuBar("menu bar");

	// Program menu, named after the application (Haiku HIG)
	BMenu* appMenu = new BMenu(B_TRANSLATE_SYSTEM_NAME("SkeiWallet"));
	BMenuItem* item = new BMenuItem(B_TRANSLATE("About SkeiWallet…"),
		new BMessage(B_ABOUT_REQUESTED));
	item->SetTarget(be_app);
	appMenu->AddItem(item);
	appMenu->AddSeparatorItem();
	item = new BMenuItem(B_TRANSLATE("Settings…"),
		new BMessage(kMsgShowSettingsWindow), ',');
	item->SetTarget(be_app);
	appMenu->AddItem(item);
	appMenu->AddSeparatorItem();
	item = new BMenuItem(B_TRANSLATE("Quit"), new BMessage(B_QUIT_REQUESTED),
		'Q');
	item->SetTarget(be_app);
	appMenu->AddItem(item);
	menuBar->AddItem(appMenu);

	BMenu* walletMenu = new BMenu(B_TRANSLATE("Wallet"));
	item = new BMenuItem(B_TRANSLATE("Send money…"),
		new BMessage(kMsgShowSendWindow));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Request money…"),
		new BMessage(kMsgShowRequestWindow));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Withdraw by bank transfer…"),
		new BMessage(kMsgShowWithdrawWindow));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Transfer to a bank account…"),
		new BMessage(kMsgShowDepositWindow));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	walletMenu->AddSeparatorItem();
	item = new BMenuItem(B_TRANSLATE("Open Taler link…"),
		new BMessage(kMsgShowOpenUriWindow), 'O');
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Open Taler link from clipboard"),
		new BMessage(kMsgPasteUri), 'V', B_SHIFT_KEY);
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	walletMenu->AddSeparatorItem();
	item = new BMenuItem(B_TRANSLATE("Back up the wallet…"),
		new BMessage(kMsgBackUpWallet));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Restore from a backup…"),
		new BMessage(kMsgRestoreWallet));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Export the history…"),
		new BMessage(kMsgExportHistory));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	walletMenu->AddSeparatorItem();
	item = new BMenuItem(B_TRANSLATE("Exchanges…"),
		new BMessage(kMsgShowExchangesWindow), 'E');
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Bank accounts…"),
		new BMessage(kMsgShowBankAccountsWindow));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Statistics…"),
		new BMessage(kMsgShowSpendingWindow));
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	item = new BMenuItem(B_TRANSLATE("Refresh"), new BMessage(kMsgRefresh),
		'R');
	item->SetTarget(be_app);
	walletMenu->AddItem(item);
	menuBar->AddItem(walletMenu);

	BMenu* transactionMenu = new BMenu(B_TRANSLATE("Transaction"));
	transactionMenu->AddItem(new BMenuItem(B_TRANSLATE("Show details…"),
		new BMessage(kMsgShowTransaction), 'I'));
	menuBar->AddItem(transactionMenu);

	return menuBar;
}


BView*
MainWindow::_BuildHeader()
{
	BStringView* captionView = MutedLabel("caption",
		B_TRANSLATE("Available balance"), false);

	fBalanceView = new BStringView("balance", "—");
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kBalanceFontScale);
	fBalanceView->SetFont(&font);

	fBalanceNoteView = MutedLabel("balance note", "", true);
	// the text changes later; leave room for the longest one, the warning
	// shown while not connected
	fBalanceNoteView->SetExplicitMinSize(BSize(
		fBalanceNoteView->StringWidth(B_TRANSLATE("Not connected: this "
			"balance may be out of date.")), B_SIZE_UNSET));

	BButton* openButton = new BButton("open", B_TRANSLATE("Open Taler link…"),
		new BMessage(kMsgShowOpenUriWindow));
	openButton->SetTarget(be_app);
	BButton* sendButton = new BButton("send", B_TRANSLATE("Send money…"),
		new BMessage(kMsgShowSendWindow));
	sendButton->SetTarget(be_app);
	BButton* requestButton = new BButton("request",
		B_TRANSLATE("Request money…"), new BMessage(kMsgShowRequestWindow));
	requestButton->SetTarget(be_app);
	BButton* depositButton = new BButton("deposit",
		B_TRANSLATE("Transfer to bank…"),
		new BMessage(kMsgShowDepositWindow));
	depositButton->SetTarget(be_app);

	SetButtonIcon(sendButton);
	SetButtonIcon(requestButton);
	SetButtonIcon(depositButton);
	SetButtonIcon(openButton);

	BGroupView* header = new BGroupView(B_HORIZONTAL);
	BLayoutBuilder::Group<>(header)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGroup(B_VERTICAL, 0)
			.Add(captionView)
			.Add(fBalanceView)
			.Add(fBalanceNoteView)
		.End()
		.AddGlue()
		.AddGroup(B_VERTICAL)
			.AddGlue()
			.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
				.Add(sendButton)
				.Add(requestButton)
				.Add(depositButton)
				.Add(openButton)
			.End()
		.End();
	return header;
}


BView*
MainWindow::_BuildSearchBar()
{
	fSearchControl = new BTextControl("search", B_TRANSLATE("Search:"), "",
		NULL);
	fSearchControl->SetModificationMessage(new BMessage(kMsgSearchChanged));
	fSearchControl->SetToolTip(B_TRANSLATE("Shops, descriptions, amounts, "
		"types and states"));

	BPopUpMenu* filterMenu = new BPopUpMenu("filter");
	const char* labels[] = {
		B_TRANSLATE("All transactions"),
		B_TRANSLATE("Money in"),
		B_TRANSLATE("Money out"),
		B_TRANSLATE("Not finished")
	};
	for (int32 i = 0; i < 4; i++) {
		BMessage* message = new BMessage(kMsgFilterChanged);
		message->AddInt32("filter", i);
		filterMenu->AddItem(new BMenuItem(labels[i], message));
	}
	filterMenu->ItemAt(0)->SetMarked(true);
	fFilterField = new BMenuField("filter", B_TRANSLATE("Show:"), filterMenu);

	fFoundView = MutedLabel("found", "", false);

	BGroupView* bar = new BGroupView(B_HORIZONTAL, B_USE_DEFAULT_SPACING);
	BLayoutBuilder::Group<>(bar)
		.SetInsets(B_USE_WINDOW_INSETS, B_USE_SMALL_INSETS,
			B_USE_WINDOW_INSETS, B_USE_SMALL_INSETS)
		.Add(fSearchControl, 2.0f)
		.Add(fFilterField, 0.0f)
		.Add(fFoundView, 1.0f);
	return bar;
}


BView*
MainWindow::_BuildList()
{
	float em = be_plain_font->Size();

	fTransactionList = new BColumnListView("transactions", B_NAVIGABLE,
		B_NO_BORDER, false);
	fTransactionList->SetSelectionMode(B_SINGLE_SELECTION_LIST);
	fTransactionList->SetColumnFlags(B_ALLOW_COLUMN_RESIZE);
	fTransactionList->SetInvocationMessage(new BMessage(kMsgShowTransaction));
	fTransactionList->SetExplicitMinSize(BSize(B_SIZE_UNSET,
		em * kMinListHeightEms));

	BDateColumn* dateColumn = new BDateColumn(B_TRANSLATE("Date"),
		em * kDateColumnEms, em * 5, em * 20);
	fTransactionList->AddColumn(dateColumn, kDateColumn);
	fTransactionList->AddColumn(new BStringColumn(B_TRANSLATE("Description"),
		em * kDescriptionColumnEms, em * 6, em * 60, B_TRUNCATE_END),
		kDescriptionColumn);
	fTransactionList->AddColumn(new BStringColumn(B_TRANSLATE("Type"),
		em * kTypeColumnEms, em * 4, em * 20, B_TRUNCATE_END), kTypeColumn);
	fTransactionList->AddColumn(new StateColumn(B_TRANSLATE("Status"),
		em * kStateColumnEms, em * 4, em * 24), kStateColumn);
	fTransactionList->AddColumn(new AmountColumn(B_TRANSLATE("Amount"),
		em * kAmountColumnEms, em * 5, em * 20), kAmountColumn);
	fTransactionList->SetSortColumn(dateColumn, false, false);

	// shown instead of the list when there is nothing to list
	fNoticeTitleView = new BStringView("notice title", "");
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kNoticeTitleFontScale);
	fNoticeTitleView->SetFont(&font);
	fNoticeTitleView->SetAlignment(B_ALIGN_CENTER);
	fNoticeTitleView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	fNoticeTextView = MutedLabel("notice text", "", false);
	fNoticeTextView->SetAlignment(B_ALIGN_CENTER);
	fNoticeHintView = MutedLabel("notice hint", "", false);
	fNoticeHintView->SetAlignment(B_ALIGN_CENTER);

	BGroupView* notice = new BGroupView(B_VERTICAL, B_USE_SMALL_SPACING);
	BLayoutBuilder::Group<>(notice)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGlue()
		.Add(fNoticeTitleView)
		.Add(fNoticeTextView)
		.Add(fNoticeHintView)
		.AddGlue(2.0f);

	BView* cards = new BView("cards", 0);
	fListCards = new BCardLayout();
	cards->SetLayout(fListCards);
	fListCards->AddView(fTransactionList);
	fListCards->AddView(notice);
	fListCards->SetVisibleItem(kNoticeCard);
	return cards;
}


BView*
MainWindow::_BuildStatusBar()
{
	fConnectionView = new ConnectionView("connection");
	fActivityView = MutedLabel("activity", "", false);
	fActivityView->SetAlignment(B_ALIGN_RIGHT);
	fActivityView->SetExplicitMinSize(BSize(0, B_SIZE_UNSET));

	fReconnectButton = new BButton("reconnect", B_TRANSLATE("Reconnect"),
		new BMessage(kMsgReconnect));
	fReconnectButton->SetTarget(be_app);
	fReconnectButton->Hide();

	BGroupView* statusBar = new BGroupView(B_HORIZONTAL);
	BLayoutBuilder::Group<>(statusBar)
		.SetInsets(B_USE_WINDOW_INSETS, B_USE_SMALL_INSETS,
			B_USE_WINDOW_INSETS, B_USE_SMALL_INSETS)
		.Add(fConnectionView)
		.AddGlue()
		.Add(fActivityView)
		.Add(fReconnectButton);
	return statusBar;
}


void
MainWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgBalancesUpdated:
			_UpdateBalances(message->GetString("result", "{}"));
			break;
		case kMsgTransactionsUpdated:
			_UpdateTransactions(message);
			break;
		case kMsgSearchChanged:
		case kMsgFilterChanged:
		{
			if (message->what == kMsgFilterChanged)
				fFilter = message->GetInt32("filter", kHistoryAll);
			bool searching = fFilter != kHistoryAll
				|| strlen(fSearchControl->Text()) > 0;
			// a search goes through the whole history, which App then
			// lists instead of the latest transactions only
			if (searching != fWholeHistory) {
				BMessage scope(kMsgHistoryScope);
				scope.AddBool("whole", searching);
				be_app->PostMessage(&scope);
			}
			_FillList();
			break;
		}
		case kMsgSetStatus:
			_SetActivity(message->GetString("text", ""));
			break;
		case kMsgSetConnection:
			_SetConnection(message);
			break;
		case kMsgShowTransaction:
			_ShowSelectedTransaction();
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

	fHaveBalances = true;
	_MarkUpdated();

	if (balances.empty()) {
		fBalanceView->SetText(B_TRANSLATE("No funds"));
		fBalanceNote = "";
		_UpdateNotice();
		return;
	}

	// The first currency with money is shown large; further currencies
	// with money and money on its way in or out go to the line below.
	// An exchange added without withdrawing from it has a balance of
	// zero, which is left out.
	size_t main = 0;
	while (main < balances.size() && balances[main].available.IsZero())
		main++;
	if (main == balances.size())
		main = 0;
	fBalanceView->SetText(FormatAmount(balances[main].available).String());

	BString note;
	for (size_t i = 0; i < balances.size(); i++) {
		if (i == main || balances[i].available.IsZero())
			continue;
		if (!note.IsEmpty())
			note << "  ·  ";
		note << FormatAmount(balances[i].available);
	}
	for (size_t i = 0; i < balances.size(); i++) {
		if (!balances[i].pendingIncoming.IsZero()) {
			BString incoming(B_TRANSLATE("Incoming: %amount%"));
			incoming.ReplaceFirst("%amount%",
				FormatAmount(balances[i].pendingIncoming));
			if (!note.IsEmpty())
				note << "  ·  ";
			note << incoming;
		}
		if (!balances[i].pendingOutgoing.IsZero()) {
			BString outgoing(B_TRANSLATE("Outgoing: %amount%"));
			outgoing.ReplaceFirst("%amount%",
				FormatAmount(balances[i].pendingOutgoing));
			if (!note.IsEmpty())
				note << "  ·  ";
			note << outgoing;
		}
	}
	fBalanceNote = note;
	_UpdateNotice();
}


void
MainWindow::_UpdateTransactions(const BMessage* message)
{
	JsonValue result;
	std::vector<TransactionSummary> transactions;
	if (!JsonValue::Parse(message->GetString("result", "{}"), result)
		|| !ParseTransactions(result, transactions)) {
		return;
	}
	fTransactions = transactions;
	fWholeHistory = message->GetBool("whole", false);

	// the search started or stopped while this list was on its way
	bool searching = fFilter != kHistoryAll
		|| strlen(fSearchControl->Text()) > 0;
	if (searching != fWholeHistory) {
		BMessage scope(kMsgHistoryScope);
		scope.AddBool("whole", searching);
		be_app->PostMessage(&scope);
	}
	_FillList();
	_MarkUpdated();
}


bool
MainWindow::_Matches(const TransactionSummary& transaction,
	const BString& query) const
{
	if (!MatchesHistoryFilter(transaction,
			static_cast<HistoryFilter>(fFilter))) {
		return false;
	}
	if (query.IsEmpty())
		return true;

	// what the row shows, and the order behind it
	BString text(transaction.summary.c_str());
	text << "\n" << transaction.description.c_str()
		<< "\n" << transaction.merchant.c_str()
		<< "\n" << TransactionTypeLabel(transaction.type)
		<< "\n" << TransactionStateLabel(transaction)
		<< "\n" << FormatAmount(transaction.amountEffective)
		<< "\n" << FormatAmount(transaction.amountRaw);
	if (transaction.timestamp > 0)
		text << "\n" << FormatDateTime((time_t)transaction.timestamp);

	// every word somewhere, in any case
	int32 start = 0;
	while (start < query.Length()) {
		int32 end = query.FindFirst(' ', start);
		if (end < 0)
			end = query.Length();
		BString word;
		query.CopyInto(word, start, end - start);
		start = end + 1;
		if (!word.IsEmpty() && text.IFindFirst(word) < 0)
			return false;
	}
	return true;
}


void
MainWindow::_FillList()
{
	BString query(fSearchControl->Text());
	query.Trim();
	bool searching = fFilter != kHistoryAll || !query.IsEmpty();

	// keep the selection across refreshes
	std::string selectedId;
	TransactionRow* selected = dynamic_cast<TransactionRow*>(
		fTransactionList->CurrentSelection());
	if (selected != NULL)
		selectedId = selected->Transaction().transactionId;

	fTransactionList->Clear();
	int32 shown = 0;
	for (size_t i = 0; i < fTransactions.size(); i++) {
		if (searching && !_Matches(fTransactions[i], query))
			continue;
		TransactionRow* row = new TransactionRow(fTransactions[i]);
		fTransactionList->AddRow(row);
		shown++;
		if (!selectedId.empty() && fTransactions[i].transactionId == selectedId)
			fTransactionList->AddToSelection(row);
	}

	BString found;
	if (searching && fWholeHistory) {
		BStringFormat format(B_TRANSLATE("{0, plural, one{# found} "
			"other{# found}}"));
		format.Format(found, shown);
	} else if (searching) {
		// until the whole history has arrived
		found = B_TRANSLATE("Searching…");
	}
	fFoundView->SetText(found.String());

	_UpdateNotice();
}


void
MainWindow::_SetConnection(const BMessage* message)
{
	int32 state = message->GetInt32("state", kDisconnected);
	fConnected = state == kConnected;
	fConnectionView->SetState(static_cast<connection_state>(state),
		message->GetString("text", ""));
	fNoticeTitle = message->GetString("noticeTitle", "");
	fNoticeText = message->GetString("noticeText", "");
	fNoticeHint = message->GetString("noticeHint", "");

	if (state == kDisconnected) {
		if (fReconnectButton->IsHidden())
			fReconnectButton->Show();
	} else if (!fReconnectButton->IsHidden())
		fReconnectButton->Hide();

	_UpdateNotice();
}


void
MainWindow::_SetActivity(const char* text)
{
	// the outcome of the last action stays until the next one starts
	fActivityText = text;
	if (!fActivityText.IsEmpty())
		fActivityView->SetText(fActivityText.String());
	else
		fActivityView->SetText(fUpdatedText.String());
}


void
MainWindow::_MarkUpdated()
{
	BString time;
	BTimeFormat().Format(time, ::time(NULL), B_SHORT_TIME_FORMAT);
	fUpdatedText = B_TRANSLATE("Updated at %time%");
	fUpdatedText.ReplaceFirst("%time%", time);
	if (fActivityText.IsEmpty())
		fActivityView->SetText(fUpdatedText.String());
}


void
MainWindow::_UpdateNotice()
{
	// An old balance must never look current: when the wallet service is
	// gone, the figures are dimmed and say so.
	if (fConnected) {
		fBalanceView->SetHighUIColor(B_PANEL_TEXT_COLOR);
		fBalanceNoteView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
		fBalanceNoteView->SetText(fBalanceNote.String());
	} else if (fHaveBalances) {
		fBalanceView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_2_TINT);
		fBalanceNoteView->SetHighColor(tint_color(ui_color(B_FAILURE_COLOR),
			B_DARKEN_1_TINT));
		fBalanceNoteView->SetText(B_TRANSLATE("Not connected: this balance "
			"may be out of date."));
	}
	fBalanceView->Invalidate();
	fBalanceNoteView->Invalidate();

	if (fTransactionList->CountRows() > 0) {
		fListCards->SetVisibleItem(kListCard);
		return;
	}

	if (fConnected && !fTransactions.empty()) {
		fNoticeTitleView->SetText(B_TRANSLATE("No matching transactions"));
		fNoticeTextView->SetText(B_TRANSLATE("No transaction matches the "
			"search and what is shown."));
		fNoticeHintView->SetText(B_TRANSLATE("Change the search, or show "
			"all transactions."));
	} else if (fConnected) {
		fNoticeTitleView->SetText(B_TRANSLATE("No transactions yet"));
		fNoticeTextView->SetText(B_TRANSLATE("To add money, start a withdrawal "
			"on your bank's website and open the Taler link it gives you, or "
			"choose Withdraw by bank transfer… in the Wallet menu."));
		fNoticeHintView->SetText(B_TRANSLATE("Payments, refunds and money "
			"received will be listed here."));
	} else if (!fNoticeTitle.IsEmpty()) {
		// App explains what is going on: starting, not installed, ...
		fNoticeTitleView->SetText(fNoticeTitle.String());
		fNoticeTextView->SetText(fNoticeText.String());
		fNoticeHintView->SetText(fNoticeHint.String());
	} else if (fConnectionView->State() == kDisconnected) {
		fNoticeTitleView->SetText(B_TRANSLATE("Not connected to the wallet "
			"service"));
		fNoticeTextView->SetText(B_TRANSLATE("Your coins are kept by the GNU "
			"Taler wallet service, which SkeiWallet could not reach."));
		fNoticeHintView->SetText(B_TRANSLATE("Click Reconnect to try "
			"again."));
	} else {
		fNoticeTitleView->SetText(B_TRANSLATE("Connecting…"));
		fNoticeTextView->SetText("");
		fNoticeHintView->SetText("");
	}
	fListCards->SetVisibleItem(kNoticeCard);
}


void
MainWindow::_ShowSelectedTransaction()
{
	TransactionRow* row = dynamic_cast<TransactionRow*>(
		fTransactionList->CurrentSelection());
	if (row == NULL)
		return;
	(new TransactionWindow(row->Transaction(), BMessenger(be_app)))->Show();
}

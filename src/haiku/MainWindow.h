/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <Window.h>


class BListView;
class BMenuBar;
class BStringView;


// Shows balances and transactions. Holds no wallet logic: App sends it
// kMsgBalancesUpdated, kMsgTransactionsUpdated and kMsgSetStatus, and menu
// commands go back to App.
class MainWindow : public BWindow {
public:
								MainWindow();
	virtual						~MainWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			BMenuBar*			_BuildMenuBar();
			void				_UpdateBalances(const char* json);
			void				_UpdateTransactions(const char* json);
			void				_RemoveAllTransactions();

private:
			BStringView*		fBalanceView;
			BStringView*		fPendingView;
			BListView*			fTransactionList;
			BStringView*		fStatusView;
};


#endif	// MAIN_WINDOW_H

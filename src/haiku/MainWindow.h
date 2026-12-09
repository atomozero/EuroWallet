/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef MAIN_WINDOW_H
#define MAIN_WINDOW_H


#include <String.h>
#include <Window.h>


class BButton;
class BCardLayout;
class BColumnListView;
class BMenuBar;
class BStringView;
class ConnectionView;


// Shows the balance and the transaction history. Holds no wallet logic:
// App sends it kMsgBalancesUpdated, kMsgTransactionsUpdated,
// kMsgSetConnection and kMsgSetStatus; commands go back to App.
class MainWindow : public BWindow {
public:
								MainWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			BMenuBar*			_BuildMenuBar();
			BView*				_BuildHeader();
			BView*				_BuildList();
			BView*				_BuildStatusBar();

			void				_UpdateBalances(const char* json);
			void				_UpdateTransactions(const char* json);
			void				_SetConnection(const BMessage* message);
			void				_SetActivity(const char* text);
			void				_UpdateNotice();
			void				_ShowSelectedTransaction();
			void				_MarkUpdated();

private:
			BStringView*		fBalanceView;
			BStringView*		fBalanceNoteView;
			BColumnListView*	fTransactionList;
			BCardLayout*		fListCards;
			BStringView*		fNoticeTitleView;
			BStringView*		fNoticeTextView;
			BStringView*		fNoticeHintView;
			ConnectionView*		fConnectionView;
			BStringView*		fActivityView;
			BButton*			fReconnectButton;

			bool				fConnected;
			bool				fHaveBalances;
			BString				fBalanceNote;
			BString				fUpdatedText;
			BString				fActivityText;
			BString				fNoticeTitle;
			BString				fNoticeText;
			BString				fNoticeHint;
};


#endif	// MAIN_WINDOW_H

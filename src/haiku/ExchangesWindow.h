/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef EXCHANGES_WINDOW_H
#define EXCHANGES_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <vector>

#include "WalletModels.h"


class BButton;
class BColumnListView;
class BStringView;
class BTextControl;


// Lists the exchanges this wallet knows. The target (the application)
// fills it with kMsgExchangesUpdated and gets kMsgAddExchange,
// kMsgShowExchangeTos and kMsgRemoveExchange with an "exchange" URL.
class ExchangesWindow : public BWindow {
public:
								ExchangesWindow(const BMessenger& target);

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_SetError(const char* text);
			void				_SetExchanges(const BMessage* message);
			const ExchangeSummary* _Selected() const;
			void				_UpdateButtons();
			void				_Add();
			void				_SendForSelected(uint32 what);

private:
			BMessenger			fTarget;
			std::vector<ExchangeSummary> fExchanges;
			BColumnListView*	fList;
			BButton*			fTosButton;
			BButton*			fRemoveButton;
			BTextControl*		fUrlControl;
			BStringView*		fErrorView;
};


#endif	// EXCHANGES_WINDOW_H

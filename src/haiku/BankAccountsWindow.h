/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef BANK_ACCOUNTS_WINDOW_H
#define BANK_ACCOUNTS_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <vector>

#include "WalletModels.h"


class BButton;
class BListView;
class BStringView;


// Lists the bank accounts the wallet remembers for transfers. The target
// (the application) fills it with kMsgBankAccountsUpdated and gets
// kMsgForgetBankAccount with the "id" of the account to forget.
class BankAccountsWindow : public BWindow {
public:
								BankAccountsWindow(const BMessenger& target);
	virtual						~BankAccountsWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_SetAccounts(const BMessage* message);
			void				_ClearList();
			void				_UpdateButtons();

private:
			BMessenger			fTarget;
			std::vector<BankAccount> fAccounts;
			BListView*			fList;
			BStringView*		fEmptyView;
			BButton*			fForgetButton;
};


#endif	// BANK_ACCOUNTS_WINDOW_H

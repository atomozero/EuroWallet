/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef DEPOSIT_WINDOW_H
#define DEPOSIT_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <string>
#include <vector>

#include "WalletModels.h"


class BMenuField;
class BStringView;
class BTextControl;


// Asks for the bank account and the amount of a transfer from the wallet
// to a bank account. With an empty bankHosts list the account is an
// IBAN; otherwise an account at one of these GNU Taler banks (as the demo
// bank). On Continue it sends kMsgDepositMoney with "payto", "amount"
// (wire form) and "holder" to the target.
class DepositWindow : public BWindow {
public:
								DepositWindow(const BMessenger& target,
									const Balance& balance,
									const std::vector<std::string>& bankHosts);

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_ShowError(const char* text);

private:
			BMessenger			fTarget;
			Balance				fBalance;
			std::vector<std::string> fBankHosts;
			BTextControl*		fHolderControl;
			BTextControl*		fAccountControl;
			BMenuField*			fBankField;
			BTextControl*		fAmountControl;
			BStringView*		fErrorView;
};


#endif	// DEPOSIT_WINDOW_H

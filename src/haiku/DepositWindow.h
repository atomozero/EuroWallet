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


class BButton;
class BCheckBox;
class BMenuField;
class BStringView;
class BTextControl;


// Asks for the bank account and the amount of a transfer from the wallet
// to a bank account. With an empty bankHosts list the account is an
// IBAN; otherwise an account at one of these GNU Taler banks (as the demo
// bank). The accounts the wallet remembers (already filtered for this
// currency and these banks) are offered first; a new one can be
// remembered. "All" asks the target for the most that can be transferred
// (kMsgAskMaxAmount). On Continue it sends kMsgDepositMoney to the target.
class DepositWindow : public BWindow {
public:
								DepositWindow(const BMessenger& target,
									const Balance& balance,
									const std::vector<std::string>& bankHosts,
									const std::vector<BankAccount>& accounts);

	virtual	void				MessageReceived(BMessage* message);

private:
			const BankAccount*	_SelectedAccount() const;
			void				_AccountChosen();
			// the payto URI of the account entered or chosen; false, with
			// the error shown, if it is not valid
			bool				_Payto(std::string& _payto, BString& _holder,
									bool showErrors);
			void				_ShowError(const char* text);

private:
			BMessenger			fTarget;
			Balance				fBalance;
			std::vector<std::string> fBankHosts;
			std::vector<BankAccount> fAccounts;
			BMenuField*			fSavedField;
			BTextControl*		fHolderControl;
			BTextControl*		fAccountControl;
			BMenuField*			fBankField;
			BCheckBox*			fRememberBox;
			BTextControl*		fAmountControl;
			BButton*			fAllButton;
			BStringView*		fErrorView;
};


#endif	// DEPOSIT_WINDOW_H

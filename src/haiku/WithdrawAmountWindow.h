/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WITHDRAW_AMOUNT_WINDOW_H
#define WITHDRAW_AMOUNT_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include "WalletModels.h"


class BStringView;
class BTextControl;


// Asks how much to withdraw when a withdrawal started at the bank
// (taler://withdraw) leaves the amount to the wallet. On Continue it sends
// kMsgWithdrawalAmount with "transactionId", "exchange", "amount" (wire
// form) and "wireFee"; on Cancel or close, kMsgCancelTransaction, since the
// withdrawal exists already.
class WithdrawAmountWindow : public BWindow {
public:
								WithdrawAmountWindow(const BMessenger& target,
									const BankWithdrawal& withdrawal);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			BMessenger			fTarget;
			BankWithdrawal		fWithdrawal;
			BTextControl*		fAmountControl;
			BStringView*		fErrorView;
			bool				fAnswered;
};


#endif	// WITHDRAW_AMOUNT_WINDOW_H

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SEND_WINDOW_H
#define SEND_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <vector>

#include "WalletModels.h"


class BButton;
class BMenuField;
class BStringView;
class BTextControl;


enum send_window_mode {
	kSendMoneyMode,
	kRequestMoneyMode
};


// Asks how much to send, or to ask for, and why. On Continue it sends
// kMsgSendMoney or kMsgRequestMoney with "amount" (wire form), "summary"
// and "days" (validity) to the target; wallet-core then quotes the fees
// before anything is reserved. "All" asks the target for the most that
// can be sent (kMsgAskMaxAmount).
class SendWindow : public BWindow {
public:
								SendWindow(const BMessenger& target,
									const std::vector<Balance>& balances,
									send_window_mode mode = kSendMoneyMode);

	virtual	void				MessageReceived(BMessage* message);

private:
			const Balance*		_SelectedBalance() const;
			void				_UpdateAvailable();
			void				_ShowError(const char* text);

private:
			BMessenger			fTarget;
			send_window_mode	fMode;
			std::vector<Balance> fBalances;
			BTextControl*		fAmountControl;
			BButton*			fAllButton;
			BMenuField*			fCurrencyField;
			BStringView*		fAvailableView;
			BTextControl*		fSummaryControl;
			BMenuField*			fValidityField;
			BStringView*		fErrorView;
};


#endif	// SEND_WINDOW_H

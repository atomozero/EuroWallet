/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SEND_WINDOW_H
#define SEND_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <vector>

#include "WalletModels.h"


class BMenuField;
class BStringView;
class BTextControl;


// Asks how much to send and why. On Continue it sends kMsgSendMoney with
// "amount" (wire form), "summary" and "days" (validity) to the target;
// wallet-core then quotes the fees before anything is reserved.
class SendWindow : public BWindow {
public:
								SendWindow(const BMessenger& target,
									const std::vector<Balance>& balances);

	virtual	void				MessageReceived(BMessage* message);

private:
			const Balance*		_SelectedBalance() const;
			void				_UpdateAvailable();
			void				_ShowError(const char* text);

private:
			BMessenger			fTarget;
			std::vector<Balance> fBalances;
			BTextControl*		fAmountControl;
			BMenuField*			fCurrencyField;
			BStringView*		fAvailableView;
			BTextControl*		fSummaryControl;
			BMenuField*			fValidityField;
			BStringView*		fErrorView;
};


#endif	// SEND_WINDOW_H

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WITHDRAW_WINDOW_H
#define WITHDRAW_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include <vector>

#include "WalletModels.h"


class BMenuField;
class BStringView;
class BTextControl;


// Asks from which exchange and how much to withdraw by a bank transfer
// the user makes. On Continue it sends kMsgWithdrawManually with
// "exchange" and "amount" (wire form) to the target, which then has the
// terms of service accepted and the fees quoted. A taler://withdraw-exchange
// link names the exchange, and may name the amount.
class WithdrawWindow : public BWindow {
public:
								WithdrawWindow(const BMessenger& target,
									const std::vector<ExchangeSummary>&
										exchanges,
									const std::string& exchange = "",
									const std::string& amount = "");

	virtual	void				MessageReceived(BMessage* message);

private:
			const ExchangeSummary* _SelectedExchange() const;
			void				_UpdateCurrency();

private:
			BMessenger			fTarget;
			std::vector<ExchangeSummary> fExchanges;
			BMenuField*			fExchangeField;
			BTextControl*		fAmountControl;
			BStringView*		fCurrencyView;
			BStringView*		fErrorView;
};


#endif	// WITHDRAW_WINDOW_H

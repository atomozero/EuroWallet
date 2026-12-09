/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef BANK_TRANSFER_WINDOW_H
#define BANK_TRANSFER_WINDOW_H


#include <Window.h>

#include "WalletModels.h"


class BGridLayout;


// What to enter in the bank transfer that funds a withdrawal from an
// exchange, each value with a button that copies it as the bank's form
// expects it.
class BankTransferWindow : public BWindow {
public:
								BankTransferWindow(
									const TransactionSummary& transaction);

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_AddRow(BGridLayout* grid, int32 row,
									const char* label, const char* value,
									const char* copyText, bool fixedFont);
};


#endif	// BANK_TRANSFER_WINDOW_H

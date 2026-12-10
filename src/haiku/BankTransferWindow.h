/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef BANK_TRANSFER_WINDOW_H
#define BANK_TRANSFER_WINDOW_H


#include <Window.h>

#include "WalletModels.h"


class BGridLayout;


enum BankTransferKind {
	kWithdrawalTransfer,
		// funds a withdrawal
	kAccountProofTransfer
		// proves that a bank account is the user's (KYC auth)
};


// What to enter in a bank transfer to an exchange, each value with a
// button that copies it as the bank's form expects it.
class BankTransferWindow : public BWindow {
public:
								BankTransferWindow(
									const TransactionSummary& transaction,
									BankTransferKind kind
										= kWithdrawalTransfer);

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_AddRow(BGridLayout* grid, int32 row,
									const char* label, const char* value,
									const char* copyText, bool fixedFont);
};


#endif	// BANK_TRANSFER_WINDOW_H

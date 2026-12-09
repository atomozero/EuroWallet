/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef TRANSACTION_WINDOW_H
#define TRANSACTION_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include "WalletModels.h"


// Read-only details of one transaction, like a line of a bank statement,
// with the actions wallet-core allows on it (cancel, delete).
class TransactionWindow : public BWindow {
public:
								TransactionWindow(
									const TransactionSummary& transaction,
									const BMessenger& target);

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_SendAction(uint32 what);

private:
			TransactionSummary	fTransaction;
			BMessenger			fTarget;
};


#endif	// TRANSACTION_WINDOW_H

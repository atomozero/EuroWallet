/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef TRANSACTION_ITEM_H
#define TRANSACTION_ITEM_H


#include <ListItem.h>
#include <String.h>

#include "WalletModels.h"


// Two-line list row: description and date/state on the left, signed amount
// on the right.
class TransactionItem : public BListItem {
public:
								TransactionItem(
									const TransactionSummary& transaction);

	virtual	void				DrawItem(BView* owner, BRect frame,
									bool complete = false);
	virtual	void				Update(BView* owner, const BFont* font);

			const TransactionSummary& Transaction() const
									{ return fTransaction; }

	static	BString				TypeLabel(const std::string& type);
	static	BString				StateLabel(const TransactionSummary& transaction);
	static	BString				FormatAmount(const Amount& amount);

private:
			TransactionSummary	fTransaction;
			BString				fTitle;
			BString				fSubtitle;
			BString				fAmount;
			float				fBaseline;
			float				fLineHeight;
};


#endif	// TRANSACTION_ITEM_H

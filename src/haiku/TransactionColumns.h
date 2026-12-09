/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef TRANSACTION_COLUMNS_H
#define TRANSACTION_COLUMNS_H


#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <String.h>

#include "WalletModels.h"


// Logical column indexes of the transaction list.
enum {
	kDateColumn = 0,
	kDescriptionColumn,
	kTypeColumn,
	kStateColumn,
	kAmountColumn
};


// Signed amount, drawn right aligned; incoming money in the success color.
class AmountField : public BField {
public:
								AmountField(const Amount& amount,
									bool incoming);

			const Amount&		Value() const { return fAmount; }
			bool				IsIncoming() const { return fIncoming; }
			const BString&		Text() const { return fText; }

private:
			Amount				fAmount;
			bool				fIncoming;
			BString				fText;
};


class AmountColumn : public BTitledColumn {
public:
								AmountColumn(const char* title, float width,
									float minWidth, float maxWidth);

	virtual	void				DrawField(BField* field, BRect rect,
									BView* parent);
	virtual	int					CompareFields(BField* field1, BField* field2);
	virtual	float				GetPreferredWidth(BField* field,
									BView* parent) const;
	virtual	bool				AcceptsField(const BField* field) const;
};


// Transaction state. States waiting for the user are drawn bold, failures
// in the failure color, so that they stand out in a long history.
class StateField : public BStringField {
public:
								StateField(const char* text, bool attention,
									bool failed);

			bool				NeedsAttention() const { return fAttention; }
			bool				HasFailed() const { return fFailed; }

private:
			bool				fAttention;
			bool				fFailed;
};


class StateColumn : public BStringColumn {
public:
								StateColumn(const char* title, float width,
									float minWidth, float maxWidth);

	virtual	void				DrawField(BField* field, BRect rect,
									BView* parent);
	virtual	bool				AcceptsField(const BField* field) const;
};


class TransactionRow : public BRow {
public:
								TransactionRow(
									const TransactionSummary& transaction);

			const TransactionSummary& Transaction() const
									{ return fTransaction; }

private:
			TransactionSummary	fTransaction;
};


#endif	// TRANSACTION_COLUMNS_H

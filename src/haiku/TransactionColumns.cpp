/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "TransactionColumns.h"

#include <InterfaceDefs.h>
#include <View.h>

#include "Formatting.h"


static void
DrawRightAligned(BView* parent, BRect rect, const char* text)
{
	float padding = 8.0f;
	BString truncated(text);
	parent->TruncateString(&truncated, B_TRUNCATE_MIDDLE,
		rect.Width() - 2 * padding);

	font_height height;
	parent->GetFontHeight(&height);
	float baseline = floorf(rect.top + (rect.Height() + height.ascent
		- height.descent) / 2);
	float width = parent->StringWidth(truncated.String());
	parent->DrawString(truncated.String(),
		BPoint(rect.right - padding - width, baseline));
}


// #pragma mark - AmountField


AmountField::AmountField(const Amount& amount, bool incoming)
	:
	fAmount(amount),
	fIncoming(incoming),
	fText(FormatSignedAmount(amount, incoming))
{
}


// #pragma mark - AmountColumn


AmountColumn::AmountColumn(const char* title, float width, float minWidth,
	float maxWidth)
	:
	BTitledColumn(title, width, minWidth, maxWidth, B_ALIGN_RIGHT)
{
}


void
AmountColumn::DrawField(BField* _field, BRect rect, BView* parent)
{
	AmountField* field = static_cast<AmountField*>(_field);
	rgb_color previous = parent->HighColor();
	if (field->IsIncoming() && !field->Value().IsZero()) {
		// the plain success color is too light on a white list
		parent->SetHighColor(tint_color(ui_color(B_SUCCESS_COLOR),
			B_DARKEN_2_TINT));
	}
	DrawRightAligned(parent, rect, field->Text().String());
	parent->SetHighColor(previous);
}


int
AmountColumn::CompareFields(BField* _field1, BField* _field2)
{
	AmountField* field1 = static_cast<AmountField*>(_field1);
	AmountField* field2 = static_cast<AmountField*>(_field2);

	// by currency first; within it outgoing amounts are negative
	int currency = field1->Value().Currency().compare(
		field2->Value().Currency());
	if (currency != 0)
		return currency;
	int sign1 = field1->IsIncoming() ? 1 : -1;
	int sign2 = field2->IsIncoming() ? 1 : -1;
	if (sign1 != sign2)
		return sign1 < sign2 ? -1 : 1;
	return sign1 * Amount::Compare(field1->Value(), field2->Value());
}


float
AmountColumn::GetPreferredWidth(BField* _field, BView* parent) const
{
	AmountField* field = static_cast<AmountField*>(_field);
	return parent->StringWidth(field->Text().String()) + 16.0f;
}


bool
AmountColumn::AcceptsField(const BField* field) const
{
	return dynamic_cast<const AmountField*>(field) != NULL;
}


// #pragma mark - StateField


StateField::StateField(const char* text, bool attention, bool failed)
	:
	BStringField(text),
	fAttention(attention),
	fFailed(failed)
{
}


// #pragma mark - StateColumn


StateColumn::StateColumn(const char* title, float width, float minWidth,
	float maxWidth)
	:
	BStringColumn(title, width, minWidth, maxWidth, B_TRUNCATE_END)
{
}


void
StateColumn::DrawField(BField* _field, BRect rect, BView* parent)
{
	StateField* field = static_cast<StateField*>(_field);
	rgb_color previousColor = parent->HighColor();
	BFont previousFont;
	parent->GetFont(&previousFont);

	if (field->HasFailed()) {
		parent->SetHighColor(tint_color(ui_color(B_FAILURE_COLOR),
			B_DARKEN_1_TINT));
	} else if (field->NeedsAttention()) {
		BFont bold(previousFont);
		bold.SetFace(B_BOLD_FACE);
		parent->SetFont(&bold, B_FONT_FACE);
	}
	BStringColumn::DrawField(field, rect, parent);

	parent->SetHighColor(previousColor);
	parent->SetFont(&previousFont, B_FONT_FACE);
}


bool
StateColumn::AcceptsField(const BField* field) const
{
	return dynamic_cast<const StateField*>(field) != NULL;
}


// #pragma mark - TransactionRow


TransactionRow::TransactionRow(const TransactionSummary& transaction)
	:
	BRow(),
	fTransaction(transaction)
{
	time_t timestamp = static_cast<time_t>(transaction.timestamp);
	SetField(new BDateField(&timestamp), kDateColumn);

	BString description(transaction.summary.c_str());
	if (description.IsEmpty())
		description = TransactionTypeLabel(transaction.type);
	else if (transaction.description.empty())
		description = HostOf(transaction.summary);
	SetField(new BStringField(description.String()), kDescriptionColumn);

	SetField(new BStringField(TransactionTypeLabel(transaction.type).String()),
		kTypeColumn);
	SetField(new StateField(TransactionStateLabel(transaction).String(),
		TransactionNeedsAttention(transaction),
		transaction.stateMajor == "failed"), kStateColumn);
	SetField(new AmountField(transaction.amountEffective, transaction.incoming),
		kAmountColumn);
}

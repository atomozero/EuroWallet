/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "TransactionItem.h"

#include <math.h>

#include <Catalog.h>
#include <ControlLook.h>
#include <DateTimeFormat.h>
#include <InterfaceDefs.h>
#include <NumberFormat.h>
#include <View.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TransactionItem"


TransactionItem::TransactionItem(const TransactionSummary& transaction)
	:
	BListItem(),
	fTransaction(transaction),
	fBaseline(0),
	fLineHeight(0)
{
	fTitle = transaction.summary.c_str();
	if (fTitle.IsEmpty())
		fTitle = TypeLabel(transaction.type);

	if (transaction.timestamp > 0) {
		BDateTimeFormat format;
		format.Format(fSubtitle, static_cast<time_t>(transaction.timestamp),
			B_SHORT_DATE_FORMAT, B_SHORT_TIME_FORMAT);
		fSubtitle << " · ";
	}
	fSubtitle << TypeLabel(transaction.type);
	BString state = StateLabel(transaction);
	if (!state.IsEmpty())
		fSubtitle << " · " << state;

	fAmount = transaction.incoming ? "+" : "−";
	fAmount << FormatAmount(transaction.amountEffective);
}


/*static*/ BString
TransactionItem::TypeLabel(const std::string& type)
{
	if (type == "withdrawal" || type == "internal-withdrawal")
		return B_TRANSLATE("Withdrawal");
	if (type == "payment")
		return B_TRANSLATE("Payment");
	if (type == "refund")
		return B_TRANSLATE("Refund");
	if (type == "refresh")
		return B_TRANSLATE("Coin refresh");
	if (type == "deposit")
		return B_TRANSLATE("Deposit to bank account");
	if (type == "peer-push-debit")
		return B_TRANSLATE("Money sent");
	if (type == "peer-push-credit")
		return B_TRANSLATE("Money received");
	if (type == "peer-pull-debit")
		return B_TRANSLATE("Invoice paid");
	if (type == "peer-pull-credit")
		return B_TRANSLATE("Invoice");
	if (type == "recoup")
		return B_TRANSLATE("Recoup");
	if (type == "denom-loss")
		return B_TRANSLATE("Expired coins");
	return BString(type.c_str());
}


/*static*/ BString
TransactionItem::StateLabel(const TransactionSummary& transaction)
{
	const std::string& major = transaction.stateMajor;
	if (major == "done")
		return BString();
	if (major == "pending" || major == "finalizing") {
		if (transaction.stateMinor == "kyc")
			return B_TRANSLATE("identity check required");
		if (transaction.stateMinor == "bank-confirm-transfer")
			return B_TRANSLATE("confirm the transfer at your bank");
		return B_TRANSLATE("pending");
	}
	if (major == "dialog")
		return B_TRANSLATE("waiting for your decision");
	if (major == "aborted" || major == "aborting")
		return B_TRANSLATE("aborted");
	if (major == "failed")
		return B_TRANSLATE("failed");
	if (major == "expired")
		return B_TRANSLATE("expired");
	if (major == "suspended" || major == "suspended-finalizing"
		|| major == "suspended-aborting") {
		return B_TRANSLATE("suspended");
	}
	return BString(major.c_str());
}


/*static*/ BString
TransactionItem::FormatAmount(const Amount& amount)
{
	char separator = '.';
	BNumberFormat numberFormat;
	BString localeSeparator = numberFormat.GetSeparator(B_DECIMAL_SEPARATOR);
	if (localeSeparator.Length() == 1)
		separator = localeSeparator[0];

	BString text(amount.FormatNumber(2, separator).c_str());
	text << " " << amount.Currency().c_str();
	return text;
}


void
TransactionItem::Update(BView* owner, const BFont* font)
{
	font_height height;
	font->GetHeight(&height);
	fLineHeight = ceilf(height.ascent + height.descent + height.leading);
	fBaseline = ceilf(height.ascent);

	float padding = be_control_look->DefaultLabelSpacing();
	SetHeight(2 * fLineHeight + 2 * padding);
	SetWidth(owner->Bounds().Width());
}


void
TransactionItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	rgb_color background = ui_color(IsSelected()
		? B_LIST_SELECTED_BACKGROUND_COLOR : B_LIST_BACKGROUND_COLOR);
	rgb_color text = ui_color(IsSelected()
		? B_LIST_SELECTED_ITEM_TEXT_COLOR : B_LIST_ITEM_TEXT_COLOR);

	owner->SetLowColor(background);
	owner->FillRect(frame, B_SOLID_LOW);

	float padding = be_control_look->DefaultLabelSpacing();
	float left = frame.left + padding;
	float right = frame.right - padding;
	float firstBaseline = frame.top + padding + fBaseline;
	float secondBaseline = firstBaseline + fLineHeight;

	// amount, right aligned, colored by direction
	owner->SetHighColor(fTransaction.incoming
		? ui_color(B_SUCCESS_COLOR) : text);
	float amountWidth = owner->StringWidth(fAmount.String());
	owner->DrawString(fAmount.String(),
		BPoint(right - amountWidth, firstBaseline));

	// title, truncated to the space left by the amount
	owner->SetHighColor(text);
	BString title(fTitle);
	owner->TruncateString(&title, B_TRUNCATE_END,
		right - amountWidth - left - padding);
	owner->DrawString(title.String(), BPoint(left, firstBaseline));

	// date and state, dimmed
	owner->SetHighColor(tint_color(text, IsSelected()
		? B_DARKEN_1_TINT : B_LIGHTEN_1_TINT));
	BString subtitle(fSubtitle);
	owner->TruncateString(&subtitle, B_TRUNCATE_END, right - left);
	owner->DrawString(subtitle.String(), BPoint(left, secondBaseline));
}

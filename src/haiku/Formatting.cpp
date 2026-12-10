/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "Formatting.h"

#include <Catalog.h>
#include <DateTimeFormat.h>
#include <NumberFormat.h>

#include "JsonValue.h"
#include "WalletClient.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Formatting"


static const char* const kMinusSign = "\xE2\x88\x92";
	// U+2212 MINUS SIGN: as wide as "+", unlike the hyphen

// TalerErrorCode values with a dedicated explanation (taler-error-codes.ts)
static const int64 kErrorExchangeProtocolVersionIncompatible = 7000;
static const int64 kErrorReceivedMalformedResponse = 7002;
static const int64 kErrorNetworkError = 7003;
static const int64 kErrorHttpRequestThrottled = 7004;
static const int64 kErrorUnexpectedRequestError = 7005;
	// also what a failed DNS lookup or refused connection ends up as
static const int64 kErrorOrderAlreadyClaimed = 7014;
static const int64 kErrorDepositInsufficientBalance = 7026;
static const int64 kErrorPeerPushInsufficientBalance = 7027;
static const int64 kErrorPeerPullInsufficientBalance = 7028;


static void
InsertGroupSeparators(BString& integerPart, const BString& separator)
{
	if (separator.IsEmpty())
		return;
	for (int32 position = integerPart.Length() - 3; position > 0;
			position -= 3) {
		integerPart.Insert(separator, position);
	}
}


BString
FormatAmount(const Amount& amount)
{
	BNumberFormat numberFormat;
	BString decimalSeparator = numberFormat.GetSeparator(B_DECIMAL_SEPARATOR);
	BString groupSeparator = numberFormat.GetSeparator(B_GROUPING_SEPARATOR);
	if (decimalSeparator.IsEmpty())
		decimalSeparator = ".";

	// FormatNumber() takes a single byte; the locale's separators may be
	// longer (e.g. a narrow no-break space), so split and rebuild.
	BString number(amount.FormatNumber(2, '.').c_str());
	BString integerPart;
	BString fractionPart;
	int32 point = number.FindFirst('.');
	if (point < 0)
		integerPart = number;
	else {
		number.CopyInto(integerPart, 0, point);
		number.CopyInto(fractionPart, point + 1, number.Length() - point - 1);
	}
	InsertGroupSeparators(integerPart, groupSeparator);

	BString text(integerPart);
	if (!fractionPart.IsEmpty())
		text << decimalSeparator << fractionPart;
	text << " " << amount.Currency().c_str();
	return text;
}


bool
ParseAmountInput(const char* text, const std::string& currency,
	Amount& _amount)
{
	BNumberFormat numberFormat;
	BString decimalSeparator = numberFormat.GetSeparator(B_DECIMAL_SEPARATOR);
	BString groupSeparator = numberFormat.GetSeparator(B_GROUPING_SEPARATOR);
	if (decimalSeparator.IsEmpty())
		decimalSeparator = ".";

	BString number(text);
	number.Trim();
	if (!groupSeparator.IsEmpty() && groupSeparator != decimalSeparator)
		number.ReplaceAll(groupSeparator.String(), "");
	number.ReplaceAll(" ", "");
	number.ReplaceAll(decimalSeparator.String(), ".");

	int32 points = 0;
	int32 decimals = 0;
	for (int32 i = 0; i < number.Length(); i++) {
		char c = number[i];
		if (c == '.')
			points++;
		else if (c < '0' || c > '9')
			return false;
		else if (points > 0)
			decimals++;
	}
	if (number.IsEmpty() || number == "." || points > 1 || decimals > 8)
		return false;
	if (number[0] == '.')
		number.Prepend("0");
	if (number[number.Length() - 1] == '.')
		number.Truncate(number.Length() - 1);

	Amount amount;
	if (!Amount::Parse(currency + ":" + number.String(), amount)
		|| amount.IsZero())
		return false;
	_amount = amount;
	return true;
}


BString
AmountInputText(const std::string& amount)
{
	Amount parsed;
	if (!Amount::Parse(amount, parsed))
		return BString();

	BNumberFormat numberFormat;
	BString decimalSeparator = numberFormat.GetSeparator(B_DECIMAL_SEPARATOR);
	BString text(parsed.FormatNumber(0).c_str());
	if (!decimalSeparator.IsEmpty())
		text.ReplaceAll(".", decimalSeparator.String());
	return text;
}


BString
FormatSignedAmount(const Amount& amount, bool incoming)
{
	BString text(incoming ? "+" : kMinusSign);
	if (amount.IsZero())
		text = "";
	text << FormatAmount(amount);
	return text;
}


BString
FormatAmountString(const std::string& text)
{
	Amount amount;
	if (!Amount::Parse(text, amount))
		return BString(text.c_str());
	return FormatAmount(amount);
}


BString
FormatAmountField(const JsonValue& value)
{
	return FormatAmountString(value.AsString());
}


BString
FormatDateTime(time_t time)
{
	BString text;
	if (time <= 0)
		return text;
	BDateTimeFormat format;
	format.Format(text, time, B_MEDIUM_DATE_FORMAT, B_SHORT_TIME_FORMAT);
	return text;
}


BString
HostOf(const std::string& url)
{
	BString host(url.c_str());
	int32 scheme = host.FindFirst("://");
	if (scheme >= 0)
		host.Remove(0, scheme + 3);
	int32 slash = host.FindFirst('/');
	if (slash >= 0)
		host.Truncate(slash);
	return host;
}


BString
TransactionTypeLabel(const std::string& type)
{
	if (type == "withdrawal" || type == "internal-withdrawal")
		return B_TRANSLATE("Withdrawal");
	if (type == "payment")
		return B_TRANSLATE("Payment");
	if (type == "refund")
		return B_TRANSLATE("Refund");
	if (type == "refresh")
		return B_TRANSLATE("Coin renewal");
	if (type == "deposit")
		return B_TRANSLATE("Bank transfer");
	if (type == "peer-push-debit")
		return B_TRANSLATE("Money sent");
	if (type == "peer-push-credit")
		return B_TRANSLATE("Money received");
	if (type == "peer-pull-debit")
		return B_TRANSLATE("Request paid");
	if (type == "peer-pull-credit")
		return B_TRANSLATE("Money requested");
	if (type == "recoup")
		return B_TRANSLATE("Recovery");
	if (type == "denom-loss")
		return B_TRANSLATE("Expired coins");
	return BString(type.c_str());
}


BString
TransactionStateLabel(const TransactionSummary& transaction)
{
	const std::string& major = transaction.stateMajor;
	const std::string& minor = transaction.stateMinor;
	if (major == "done")
		return B_TRANSLATE("Completed");
	if (major == "pending" || major == "finalizing") {
		if (minor == "kyc-auth")
			return B_TRANSLATE("Confirm bank account");
		if (minor == "kyc-init")
			return B_TRANSLATE("Asking the exchange");
		if (minor == "kyc-hard-limit")
			return B_TRANSLATE("Above the exchange's limit");
		if (IsIdentityCheckState(minor))
			return B_TRANSLATE("Identity check required");
		if (minor == "bank-confirm-transfer")
			return B_TRANSLATE("Confirm at your bank");
		if (minor == "exchange-wait-reserve")
			return B_TRANSLATE("Waiting for the bank transfer");
		if (transaction.type == "peer-push-debit" && minor == "ready")
			return B_TRANSLATE("Waiting for the recipient");
		if (transaction.type == "peer-pull-credit" && minor == "ready")
			return B_TRANSLATE("Waiting for the payer");
		return B_TRANSLATE("In progress");
	}
	if (major == "dialog")
		return B_TRANSLATE("Awaiting your confirmation");
	if (major == "aborting")
		return B_TRANSLATE("Cancelling");
	if (major == "aborted")
		return B_TRANSLATE("Cancelled");
	if (major == "failed")
		return B_TRANSLATE("Failed");
	if (major == "expired")
		return B_TRANSLATE("Expired");
	if (major == "suspended" || major == "suspended-finalizing"
		|| major == "suspended-aborting") {
		return B_TRANSLATE("Suspended");
	}
	return BString(major.c_str());
}


bool
TransactionNeedsAttention(const TransactionSummary& transaction)
{
	const std::string& major = transaction.stateMajor;
	const std::string& minor = transaction.stateMinor;
	// the user has to act: confirm, prove who they are, or make the bank
	// transfer of a manual withdrawal ("kyc-init": wallet-core is still
	// asking the exchange what it needs)
	return major == "dialog"
		|| (IsIdentityCheckState(minor) && minor != "kyc-init")
		|| minor == "bank-confirm-transfer"
		|| (minor == "exchange-wait-reserve"
			&& !transaction.transfer.payto.empty());
}


BString
ErrorExplanation(int64 code)
{
	switch (code) {
		case kTransportErrorCode:
			return B_TRANSLATE("SkeiWallet lost the connection to the wallet "
				"service.");
		case kErrorNetworkError:
		case kErrorUnexpectedRequestError:
			return B_TRANSLATE("The server could not be reached. Check your "
				"internet connection and try again.");
		case kErrorHttpRequestThrottled:
			return B_TRANSLATE("The server is busy. Please try again in a few "
				"minutes.");
		case kErrorReceivedMalformedResponse:
			return B_TRANSLATE("The server sent an answer that could not be "
				"understood. Please try again later.");
		case kErrorExchangeProtocolVersionIncompatible:
			return B_TRANSLATE("The installed wallet service is not "
				"compatible with this exchange. Please update the wallet "
				"service.");
		case kOperationUnknownErrorCode:
			return B_TRANSLATE("The installed wallet service does not support "
				"this operation. Please update the wallet service.");
		case kErrorOrderAlreadyClaimed:
			return B_TRANSLATE("This order has already been taken by another "
				"wallet.");
		case kErrorDepositInsufficientBalance:
		case kErrorPeerPushInsufficientBalance:
		case kErrorPeerPullInsufficientBalance:
			return B_TRANSLATE("The balance in this wallet is not sufficient "
				"for this operation.");
		default:
			return B_TRANSLATE("The operation could not be completed.");
	}
}

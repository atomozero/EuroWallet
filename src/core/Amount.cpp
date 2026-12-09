/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "Amount.h"

#include <stdio.h>


static const size_t kMaxCurrencyLength = 11;
static const int32 kMaxFractionDigits = 8;


Amount::Amount()
	:
	fValue(0),
	fFraction(0)
{
}


Amount::Amount(const std::string& currency, uint64 value, uint32 fraction)
	:
	fCurrency(currency),
	fValue(value),
	fFraction(fraction)
{
}


/*static*/ Amount
Amount::Zero(const std::string& currency)
{
	return Amount(currency, 0, 0);
}


/*static*/ bool
Amount::Parse(const std::string& text, Amount& _amount)
{
	size_t colon = text.find(':');
	if (colon == std::string::npos || colon == 0 || colon > kMaxCurrencyLength)
		return false;

	std::string currency = text.substr(0, colon);
	for (size_t i = 0; i < currency.size(); i++) {
		char character = currency[i];
		if ((character < 'A' || character > 'Z')
			&& (character < 'a' || character > 'z')) {
			return false;
		}
	}

	size_t position = colon + 1;
	uint64 value = 0;
	bool haveDigit = false;
	while (position < text.size() && text[position] >= '0'
		&& text[position] <= '9') {
		value = value * 10 + static_cast<uint64>(text[position] - '0');
		if (value > kMaxValue)
			return false;
		haveDigit = true;
		position++;
	}
	if (!haveDigit)
		return false;

	uint32 fraction = 0;
	if (position < text.size()) {
		if (text[position] != '.')
			return false;
		position++;

		uint32 unit = kFractionBase / 10;
		int32 digits = 0;
		for (; position < text.size(); position++) {
			char character = text[position];
			if (character < '0' || character > '9')
				return false;
			if (++digits > kMaxFractionDigits)
				return false;
			fraction += static_cast<uint32>(character - '0') * unit;
			unit /= 10;
		}
		if (digits == 0)
			return false;
	}

	_amount = Amount(currency, value, fraction);
	return true;
}


std::string
Amount::FormatNumber(int32 minDecimals, char decimalSeparator) const
{
	char buffer[16];
	snprintf(buffer, sizeof(buffer), "%08u", static_cast<unsigned>(fFraction));
	std::string digits(buffer);

	// strip trailing zeros, but keep at least minDecimals digits
	size_t keep = digits.size();
	while (keep > static_cast<size_t>(minDecimals) && digits[keep - 1] == '0')
		keep--;
	digits.resize(keep);

	snprintf(buffer, sizeof(buffer), "%llu",
		static_cast<unsigned long long>(fValue));
	std::string output(buffer);
	if (!digits.empty()) {
		output += decimalSeparator;
		output += digits;
	}
	return output;
}


std::string
Amount::ToString() const
{
	return fCurrency + ":" + FormatNumber(0, '.');
}


/*static*/ bool
Amount::Add(const Amount& first, const Amount& second, Amount& _sum)
{
	if (first.fCurrency != second.fCurrency)
		return false;

	uint64 fraction = static_cast<uint64>(first.fFraction) + second.fFraction;
	uint64 value = first.fValue + second.fValue + fraction / kFractionBase;
	if (value > kMaxValue)
		return false;

	_sum = Amount(first.fCurrency, value,
		static_cast<uint32>(fraction % kFractionBase));
	return true;
}


/*static*/ bool
Amount::Subtract(const Amount& first, const Amount& second, Amount& _difference)
{
	if (first.fCurrency != second.fCurrency || Compare(first, second) < 0)
		return false;

	uint64 value = first.fValue;
	uint32 fraction = first.fFraction;
	if (fraction < second.fFraction) {
		value--;
		fraction += kFractionBase;
	}

	_difference = Amount(first.fCurrency, value - second.fValue,
		fraction - second.fFraction);
	return true;
}


/*static*/ int32
Amount::Compare(const Amount& first, const Amount& second)
{
	if (first.fValue != second.fValue)
		return first.fValue < second.fValue ? -1 : 1;
	if (first.fFraction != second.fFraction)
		return first.fFraction < second.fFraction ? -1 : 1;
	return 0;
}

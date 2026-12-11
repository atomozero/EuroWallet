/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "Amount.h"

#include <stdio.h>

#include <vector>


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


static bool
AllDigits(const std::string& text)
{
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] < '0' || text[i] > '9')
			return false;
	}
	return true;
}


bool
NormalizeAmountInput(const std::string& text,
	const std::string& decimalSeparator, const std::string& groupSeparator,
	std::string& _number)
{
	std::string decimal = decimalSeparator.empty() ? "." : decimalSeparator;
	std::string group = groupSeparator == decimal ? "" : groupSeparator;

	size_t start = text.find_first_not_of(" \t");
	if (start == std::string::npos)
		return false;
	size_t end = text.find_last_not_of(" \t");
	std::string number = text.substr(start, end - start + 1);

	std::string integer = number;
	std::string fraction;
	size_t point = number.find(decimal);
	if (point != std::string::npos) {
		integer = number.substr(0, point);
		fraction = number.substr(point + decimal.size());
	}
	if (!AllDigits(fraction) || fraction.size() > (size_t)kMaxFractionDigits)
		return false;

	// the integer part in groups: the first of one to three digits, the
	// others of exactly three
	std::string digits;
	std::vector<std::string> groups;
	size_t position = 0;
	while (true) {
		size_t next = std::string::npos;
		size_t length = 0;
		if (!group.empty()) {
			next = integer.find(group, position);
			length = group.size();
		}
		size_t space = integer.find(' ', position);
		if (space < next) {
			next = space;
			length = 1;
		}
		groups.push_back(integer.substr(position,
			next == std::string::npos ? std::string::npos : next - position));
		if (next == std::string::npos)
			break;
		position = next + length;
	}
	for (size_t i = 0; i < groups.size(); i++) {
		if (!AllDigits(groups[i]))
			return false;
		if (groups.size() > 1 && (i == 0
				? groups[i].empty() || groups[i].size() > 3
				: groups[i].size() != 3)) {
			return false;
		}
		digits += groups[i];
	}

	if (digits.empty() && fraction.empty())
		return false;
	if (digits.empty())
		digits = "0";
	_number = fraction.empty() ? digits : digits + "." + fraction;
	return true;
}

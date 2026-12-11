/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef AMOUNT_H
#define AMOUNT_H


#include <string>

#include "CoreDefs.h"


// A GNU Taler amount, "CURRENCY:VALUE[.FRACTION]" (e.g. "EUR:1.50"), stored
// like Taler does: an integer value plus a fraction in units of 1e-8.
// Never uses floating point.
class Amount {
public:
	static	const uint32		kFractionBase = 100000000;
	static	const uint64		kMaxValue = 1ULL << 52;

								Amount();
								Amount(const std::string& currency, uint64 value,
									uint32 fraction);

	static	bool				Parse(const std::string& text, Amount& _amount);
	static	Amount				Zero(const std::string& currency);

			const std::string&	Currency() const { return fCurrency; }
			uint64				Value() const { return fValue; }
			uint32				Fraction() const { return fFraction; }
			bool				IsZero() const
									{ return fValue == 0 && fFraction == 0; }

			// Canonical wire form without trailing zeros, e.g. "EUR:1.5".
			std::string			ToString() const;

			// Number only, with at least minDecimals digits, e.g. "1,50".
			std::string			FormatNumber(int32 minDecimals = 2,
									char decimalSeparator = '.') const;

			// Return false on currency mismatch, overflow or underflow.
	static	bool				Add(const Amount& first, const Amount& second,
									Amount& _sum);
	static	bool				Subtract(const Amount& first, const Amount& second,
									Amount& _difference);

			// -1, 0 or 1; the currencies are not compared.
	static	int32				Compare(const Amount& first, const Amount& second);

private:
			std::string			fCurrency;
			uint64				fValue;
			uint32				fFraction;
};


// The number of an amount typed by the user, in the notation of their
// locale, as Amount::Parse() reads it: "1.234,5" with "," as decimal and
// "." as grouping separator gives "1234.5". Grouping separators (or
// spaces) count only between groups of three digits before the decimal
// separator: "12,5" where "," groups digits is refused, not read as 125.
// At most eight decimals; false if the text is not such a number.
bool NormalizeAmountInput(const std::string& text,
	const std::string& decimalSeparator, const std::string& groupSeparator,
	std::string& _number);


#endif	// AMOUNT_H

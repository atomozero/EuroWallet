/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SPENDING_H
#define SPENDING_H


#include <string>
#include <vector>

#include "Amount.h"
#include "WalletModels.h"


// How the money of one currency came in and went out over a period, from
// the wallet's transactions, for the charts of the Spending window.
//
// The figures follow the balance: money in counts what arrived in the
// wallet (withdrawals, refunds, money received), once it has arrived;
// money out counts what left it, fees included, from the moment it left
// (a transfer still on its way to the bank has left). wallet-core gives an
// amount of zero to transactions that failed or were aborted, so they
// count for nothing; payments and requests to pay that wait for the user
// ("dialog") do not count either, whatever amount they carry. Refreshes,
// which wallet-core lists only when asked to (includeRefreshes), cost
// their fees.
//
// Times are those of the transactions, cut into days, weeks (from Monday)
// or months of local time.


enum SpendingInterval {
	kSpendingDay,
	kSpendingWeek,
	kSpendingMonth,
	kSpendingYear
};


// The start of the interval that holds time, in local time.
int64 SpendingIntervalStart(int64 time, SpendingInterval interval);

// The start of the interval after the one that starts at start.
int64 NextSpendingInterval(int64 start, SpendingInterval interval);


struct SpendingBucket {
								SpendingBucket();

			int64				start;
			int64				end;
				// the next bucket's start
			Amount				in;
			Amount				out;
				// fees included
			Amount				fees;
				// on money in and money out
};


enum SpendingKind {
	kSpendingMerchant,
		// payments to one shop, by its name
	kSpendingOtherMerchants,
		// the shops past the ones named
	kSpendingPeople,
		// money sent to people and their requests paid
	kSpendingBank,
		// transfers to bank accounts
	kSpendingFees,
		// the fees on money out, refreshes included
	kSpendingLost,
		// coins that lost their value (denom-loss)
	kSpendingPayments,
		// all the shops together (outTypes only)

	// money in
	kSpendingWithdrawn,
		// from a bank or by bank transfer
	kSpendingReceived,
		// from people, or requests of ours they paid
	kSpendingRefunds,
	kSpendingRecouped
		// coins the exchange paid back (recoup)
};


struct SpendingCategory {
								SpendingCategory();

			SpendingKind		kind;
			std::string			name;
				// the shop, for kSpendingMerchant
			Amount				amount;
			int32				count;
				// transactions; 0 for fees
};


struct SpendingReport {
								SpendingReport();

			std::string			currency;
			SpendingInterval	interval;
			int64				start;
			int64				end;
			std::vector<SpendingBucket> buckets;
				// from start to end, empty ones included
			Amount				in;
			Amount				out;
			Amount				fees;
				// on money in (taken before it arrives) and money out
			int32				count;
				// transactions that moved money in the period
			std::vector<SpendingCategory> categories;
				// where the money out went, largest first, "other shops"
				// last; together they make up out
			std::vector<SpendingCategory> inTypes;
			std::vector<SpendingCategory> outTypes;
				// money in and money out by kind of transaction, in the
				// order of SpendingKind (so each keeps its place and
				// color), empty kinds left out; they make up in and out
};


// Money of currency from start (included) to end (excluded) in buckets of
// interval; start should be the start of an interval. At most maxMerchants
// shops are named, the others make one category. Returns false if an amount
// cannot be added (overflow).
bool BuildSpendingReport(const std::vector<TransactionSummary>& transactions,
	const std::string& currency, int64 start, int64 end,
	SpendingInterval interval, size_t maxMerchants, SpendingReport& _report);

// The time of the oldest transaction of currency that moved money, or 0.
int64 FirstSpendingTime(const std::vector<TransactionSummary>& transactions,
	const std::string& currency);


#endif	// SPENDING_H

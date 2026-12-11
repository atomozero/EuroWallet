/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "Spending.h"

#include <time.h>

#include <algorithm>
#include <map>


static bool
LocalTime(int64 time, struct tm& _tm)
{
	time_t seconds = static_cast<time_t>(time);
	return localtime_r(&seconds, &_tm) != NULL;
}


static int64
MakeLocalTime(struct tm& tm)
{
	tm.tm_hour = 0;
	tm.tm_min = 0;
	tm.tm_sec = 0;
	tm.tm_isdst = -1;
	return static_cast<int64>(mktime(&tm));
}


int64
SpendingIntervalStart(int64 time, SpendingInterval interval)
{
	struct tm tm;
	if (!LocalTime(time, tm))
		return time;

	switch (interval) {
		case kSpendingDay:
			break;
		case kSpendingWeek:
			// weeks start on Monday
			tm.tm_mday -= (tm.tm_wday + 6) % 7;
			break;
		case kSpendingMonth:
			tm.tm_mday = 1;
			break;
		case kSpendingYear:
			tm.tm_mday = 1;
			tm.tm_mon = 0;
			break;
	}
	return MakeLocalTime(tm);
}


int64
NextSpendingInterval(int64 start, SpendingInterval interval)
{
	struct tm tm;
	if (!LocalTime(start, tm))
		return start + 86400;

	switch (interval) {
		case kSpendingDay:
			tm.tm_mday += 1;
			break;
		case kSpendingWeek:
			tm.tm_mday += 7;
			break;
		case kSpendingMonth:
			tm.tm_mday = 1;
			tm.tm_mon += 1;
			break;
		case kSpendingYear:
			tm.tm_mday = 1;
			tm.tm_mon = 0;
			tm.tm_year += 1;
			break;
	}
	int64 next = MakeLocalTime(tm);
	return next > start ? next : start + 86400;
}


SpendingBucket::SpendingBucket()
	:
	start(0),
	end(0)
{
}


SpendingCategory::SpendingCategory()
	:
	kind(kSpendingMerchant),
	count(0)
{
}


SpendingReport::SpendingReport()
	:
	interval(kSpendingMonth),
	start(0),
	end(0),
	count(0)
{
}


namespace {


// What one transaction did to the balance, in its currency.
struct Movement {
	bool		counts;
	bool		incoming;
	Amount		amount;
		// what came in or went out, fees included
	Amount		fee;
	Amount		net;
		// money out without the fee
};


bool
IsZeroAmount(const Amount& amount)
{
	return amount.IsZero();
}


Movement
MovementOf(const TransactionSummary& transaction, const std::string& currency)
{
	Movement movement;
	movement.counts = false;
	movement.incoming = transaction.incoming;

	const Amount& effective = transaction.amountEffective;
	if (effective.Currency() != currency || IsZeroAmount(effective))
		return movement;
	// money coming in counts once it has arrived
	if (transaction.incoming && transaction.stateMajor != "done")
		return movement;
	// an offer or a request the user has not accepted yet: wallet-core
	// may already give it its amount (a request to pay does)
	if (!transaction.incoming && transaction.stateMajor == "dialog")
		return movement;

	movement.counts = true;
	movement.amount = effective;
	movement.fee = Amount::Zero(currency);
	movement.net = effective;

	const Amount& raw = transaction.amountRaw;
	if (raw.Currency() != currency)
		return movement;

	if (transaction.incoming) {
		// the fee is taken before the money arrives
		if (Amount::Compare(raw, effective) > 0)
			Amount::Subtract(raw, effective, movement.fee);
	} else if (Amount::Compare(effective, raw) > 0) {
		Amount::Subtract(effective, raw, movement.fee);
		movement.net = raw;
	}
	return movement;
}


bool
AddTo(Amount& total, const Amount& amount)
{
	Amount sum;
	if (!Amount::Add(total, amount, sum))
		return false;
	total = sum;
	return true;
}


bool
CategoryLess(const SpendingCategory& first, const SpendingCategory& second)
{
	bool firstLast = first.kind == kSpendingOtherMerchants;
	bool secondLast = second.kind == kSpendingOtherMerchants;
	if (firstLast != secondLast)
		return secondLast;
	int32 compare = Amount::Compare(first.amount, second.amount);
	if (compare != 0)
		return compare > 0;
	if (first.kind != second.kind)
		return first.kind < second.kind;
	return first.name < second.name;
}


}	// namespace


bool
BuildSpendingReport(const std::vector<TransactionSummary>& transactions,
	const std::string& currency, int64 start, int64 end,
	SpendingInterval interval, size_t maxMerchants, SpendingReport& _report)
{
	SpendingReport report;
	report.currency = currency;
	report.interval = interval;
	report.start = start;
	report.end = end;
	Amount zero = Amount::Zero(currency);
	report.in = zero;
	report.out = zero;
	report.fees = zero;

	for (int64 time = start; time < end;) {
		SpendingBucket bucket;
		bucket.start = time;
		bucket.end = NextSpendingInterval(time, interval);
		bucket.in = zero;
		bucket.out = zero;
		bucket.fees = zero;
		report.buckets.push_back(bucket);
		time = bucket.end;
	}

	std::map<std::string, SpendingCategory> merchants;
	SpendingCategory incoming[4];
	const SpendingKind kIncomingKinds[4] = { kSpendingWithdrawn,
		kSpendingReceived, kSpendingRefunds, kSpendingRecouped };
	for (int32 i = 0; i < 4; i++) {
		incoming[i].kind = kIncomingKinds[i];
		incoming[i].amount = zero;
	}
	SpendingCategory fixed[4];
	const SpendingKind kFixedKinds[4] = { kSpendingPeople, kSpendingBank,
		kSpendingFees, kSpendingLost };
	for (int32 i = 0; i < 4; i++) {
		fixed[i].kind = kFixedKinds[i];
		fixed[i].amount = zero;
	}

	for (size_t i = 0; i < transactions.size(); i++) {
		const TransactionSummary& transaction = transactions[i];
		if (transaction.timestamp < start || transaction.timestamp >= end)
			continue;
		Movement movement = MovementOf(transaction, currency);
		if (!movement.counts)
			continue;

		// buckets are few, a linear search is fine
		SpendingBucket* bucket = NULL;
		for (size_t j = 0; j < report.buckets.size(); j++) {
			if (transaction.timestamp < report.buckets[j].end) {
				bucket = &report.buckets[j];
				break;
			}
		}
		if (bucket == NULL)
			continue;

		report.count++;
		if (!AddTo(report.fees, movement.fee)
			|| !AddTo(bucket->fees, movement.fee))
			return false;

		if (movement.incoming) {
			const std::string& type = transaction.type;
			SpendingCategory& kind = incoming[type == "refund" ? 2
				: type == "recoup" ? 3
				: type == "peer-push-credit" || type == "peer-pull-credit"
					? 1 : 0];
			if (!AddTo(report.in, movement.amount)
				|| !AddTo(bucket->in, movement.amount)
				|| !AddTo(kind.amount, movement.amount))
				return false;
			kind.count++;
			continue;
		}

		if (!AddTo(report.out, movement.amount)
			|| !AddTo(bucket->out, movement.amount)
			|| !AddTo(fixed[2].amount, movement.fee))
			return false;

		SpendingCategory* category;
		const std::string& type = transaction.type;
		if (type == "payment") {
			SpendingCategory& merchant = merchants[transaction.merchant];
			if (merchant.amount.Currency().empty()) {
				merchant.kind = kSpendingMerchant;
				merchant.name = transaction.merchant;
				merchant.amount = zero;
			}
			category = &merchant;
		} else if (type == "peer-push-debit" || type == "peer-pull-debit")
			category = &fixed[0];
		else if (type == "deposit")
			category = &fixed[1];
		else if (type == "denom-loss")
			category = &fixed[3];
		else {
			// a refresh, or a kind of transaction wallet-core adds later:
			// what it cost is a fee
			if (!AddTo(fixed[2].amount, movement.net))
				return false;
			continue;
		}
		if (!AddTo(category->amount, movement.net))
			return false;
		category->count++;
	}

	std::vector<SpendingCategory> named;
	for (std::map<std::string, SpendingCategory>::const_iterator iterator
			= merchants.begin(); iterator != merchants.end(); iterator++) {
		if (!iterator->second.amount.IsZero())
			named.push_back(iterator->second);
	}
	std::sort(named.begin(), named.end(), CategoryLess);

	SpendingCategory others;
	others.kind = kSpendingOtherMerchants;
	others.amount = zero;
	size_t shown = 0;
	for (size_t i = 0; i < named.size(); i++) {
		// a shop without a name is never named
		if (shown < maxMerchants && !named[i].name.empty()) {
			report.categories.push_back(named[i]);
			shown++;
		}
		else {
			if (!AddTo(others.amount, named[i].amount))
				return false;
			others.count += named[i].count;
		}
	}
	if (!others.amount.IsZero())
		report.categories.push_back(others);
	for (int32 i = 0; i < 4; i++) {
		if (!fixed[i].amount.IsZero())
			report.categories.push_back(fixed[i]);
	}
	std::sort(report.categories.begin(), report.categories.end(),
		CategoryLess);

	SpendingCategory payments;
	payments.kind = kSpendingPayments;
	payments.amount = zero;
	for (size_t i = 0; i < named.size(); i++) {
		if (!AddTo(payments.amount, named[i].amount))
			return false;
		payments.count += named[i].count;
	}
	if (!payments.amount.IsZero())
		report.outTypes.push_back(payments);
	for (int32 i = 0; i < 4; i++) {
		if (!fixed[i].amount.IsZero())
			report.outTypes.push_back(fixed[i]);
	}
	for (int32 i = 0; i < 4; i++) {
		if (!incoming[i].amount.IsZero())
			report.inTypes.push_back(incoming[i]);
	}

	_report = report;
	return true;
}


int64
FirstSpendingTime(const std::vector<TransactionSummary>& transactions,
	const std::string& currency)
{
	int64 first = 0;
	for (size_t i = 0; i < transactions.size(); i++) {
		const TransactionSummary& transaction = transactions[i];
		if (transaction.timestamp <= 0
			|| !MovementOf(transaction, currency).counts)
			continue;
		if (first == 0 || transaction.timestamp < first)
			first = transaction.timestamp;
	}
	return first;
}

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef HISTORY_CSV_H
#define HISTORY_CSV_H


#include <string>
#include <vector>

#include "WalletModels.h"


// The transaction history as CSV (RFC 4180, CRLF line ends), one row per
// transaction in the order given:
//
//	date, type, state, description, amount, fees, currency, transaction id
//
// date is local time ("2026-12-11 15:12:03"); type and state are
// wallet-core's names ("payment", "done"). amount is what reached or left
// the wallet, negative when it left, as a plain decimal with a point;
// fees the difference to what the other side got. Text that starts like a
// spreadsheet formula ("=", "+", "-", "@") gets a leading apostrophe.
std::string HistoryCsv(const std::vector<TransactionSummary>& transactions);

// One field, quoted when needed.
std::string CsvField(const std::string& text);


#endif	// HISTORY_CSV_H

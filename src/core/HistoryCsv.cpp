/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "HistoryCsv.h"

#include <time.h>


std::string
CsvField(const std::string& text)
{
	std::string field(text);
	// a merchant's text must not run as a formula in a spreadsheet
	if (!field.empty() && (field[0] == '=' || field[0] == '+'
			|| field[0] == '-' || field[0] == '@' || field[0] == '\t'
			|| field[0] == '\r')) {
		field.insert(0, "'");
	}
	if (field.find_first_of(",\"\r\n") == std::string::npos)
		return field;
	std::string quoted("\"");
	for (size_t i = 0; i < field.size(); i++) {
		if (field[i] == '"')
			quoted += '"';
		quoted += field[i];
	}
	quoted += '"';
	return quoted;
}


static std::string
LocalTime(int64 timestamp)
{
	if (timestamp <= 0)
		return "";
	time_t time = (time_t)timestamp;
	struct tm local;
	localtime_r(&time, &local);
	char text[32];
	strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &local);
	return text;
}


std::string
HistoryCsv(const std::vector<TransactionSummary>& transactions)
{
	std::string csv("date,type,state,description,amount,fees,currency,"
		"transaction id\r\n");
	for (size_t i = 0; i < transactions.size(); i++) {
		const TransactionSummary& transaction = transactions[i];
		const Amount& effective = transaction.amountEffective;
		const Amount& raw = transaction.amountRaw;

		// money in: the fees are what did not arrive; money out: what
		// left on top of what the other side got
		Amount fees;
		bool hasFees = transaction.incoming
			? Amount::Subtract(raw, effective, fees)
			: Amount::Subtract(effective, raw, fees);

		std::string amount;
		if (!effective.Currency().empty()) {
			amount = effective.FormatNumber(2);
			if (!transaction.incoming && !effective.IsZero())
				amount.insert(0, "-");
		}
		std::string currency(effective.Currency().empty()
			? raw.Currency() : effective.Currency());
		std::string description(transaction.summary);
		if (!transaction.description.empty()
			&& description.find(transaction.description)
				== std::string::npos) {
			description += " – " + transaction.description;
		}

		csv += CsvField(LocalTime(transaction.timestamp)) + ","
			+ CsvField(transaction.type) + ","
			+ CsvField(transaction.stateMajor) + ","
			+ CsvField(description) + ","
			+ amount + ","
			+ (hasFees ? fees.FormatNumber(2) : std::string()) + ","
			+ CsvField(currency) + ","
			+ CsvField(transaction.transactionId) + "\r\n";
	}
	return csv;
}

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef PAYTO_H
#define PAYTO_H


#include <string>


// Bank account addresses as payto:// URIs (RFC 8905), the form in which
// wallet-core expects the target of a deposit to a bank account.


// Removes spaces and turns letters to upper case: "de89 3704..." becomes
// "DE893704...".
std::string NormalizeIban(const std::string& text);

// Length and ISO 13616 check digits (mod 97) of a normalized IBAN. Says
// nothing about whether the account exists.
bool IsValidIban(const std::string& iban);

// Groups of four characters, the way an IBAN is printed.
std::string FormatIban(const std::string& iban);

// Percent-encodes everything except unreserved characters (RFC 3986).
std::string PercentEncode(const std::string& text);

// "payto://iban/<IBAN>?receiver-name=<name>"
std::string IbanPayto(const std::string& iban, const std::string& receiverName);

// "payto://x-taler-bank/<host>/<account>?receiver-name=<name>", the
// accounts of a GNU Taler demo or test bank.
std::string TalerBankPayto(const std::string& host, const std::string& account,
	const std::string& receiverName);

// The account part of a payto URI, for display: the IBAN, or
// "account (host)" for a Taler bank; the URI itself otherwise.
std::string PaytoDisplayName(const std::string& payto);


#endif	// PAYTO_H

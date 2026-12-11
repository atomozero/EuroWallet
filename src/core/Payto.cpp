/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "Payto.h"

#include <ctype.h>
#include <stdio.h>


static const char* const kIbanPrefix = "payto://iban/";
static const char* const kTalerBankPrefix = "payto://x-taler-bank/";


std::string
NormalizeIban(const std::string& text)
{
	std::string iban;
	for (size_t i = 0; i < text.size(); i++) {
		unsigned char c = text[i];
		if (isspace(c))
			continue;
		iban += static_cast<char>(toupper(c));
	}
	return iban;
}


bool
IsValidIban(const std::string& iban)
{
	if (iban.size() < 15 || iban.size() > 34)
		return false;
	if (!isupper(static_cast<unsigned char>(iban[0]))
		|| !isupper(static_cast<unsigned char>(iban[1]))
		|| !isdigit(static_cast<unsigned char>(iban[2]))
		|| !isdigit(static_cast<unsigned char>(iban[3])))
		return false;

	// Move the first four characters to the end, letters become 10..35,
	// and the whole number must be 1 modulo 97.
	std::string rearranged = iban.substr(4) + iban.substr(0, 4);
	unsigned int remainder = 0;
	for (size_t i = 0; i < rearranged.size(); i++) {
		unsigned char c = rearranged[i];
		if (isdigit(c))
			remainder = (remainder * 10 + (c - '0')) % 97;
		else if (isupper(c)) {
			unsigned int value = c - 'A' + 10;
			remainder = (remainder * 100 + value) % 97;
		} else
			return false;
	}
	return remainder == 1;
}


std::string
FormatIban(const std::string& iban)
{
	std::string formatted;
	for (size_t i = 0; i < iban.size(); i++) {
		if (i > 0 && i % 4 == 0)
			formatted += ' ';
		formatted += iban[i];
	}
	return formatted;
}


std::string
PercentEncode(const std::string& text)
{
	std::string encoded;
	for (size_t i = 0; i < text.size(); i++) {
		unsigned char c = text[i];
		if (isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~')
			encoded += static_cast<char>(c);
		else {
			char escape[4];
			snprintf(escape, sizeof(escape), "%%%02X", c);
			encoded += escape;
		}
	}
	return encoded;
}


static int
HexValue(char character)
{
	if (character >= '0' && character <= '9')
		return character - '0';
	if (character >= 'a' && character <= 'f')
		return character - 'a' + 10;
	if (character >= 'A' && character <= 'F')
		return character - 'A' + 10;
	return -1;
}


std::string
PercentDecode(const std::string& text)
{
	std::string decoded;
	for (size_t i = 0; i < text.size(); i++) {
		if (text[i] == '+')
			decoded += ' ';
		else if (text[i] == '%' && i + 2 < text.size()
			&& HexValue(text[i + 1]) >= 0 && HexValue(text[i + 2]) >= 0) {
			decoded += static_cast<char>(HexValue(text[i + 1]) * 16
				+ HexValue(text[i + 2]));
			i += 2;
		} else
			decoded += text[i];
	}
	return decoded;
}


std::string
PaytoParameter(const std::string& payto, const std::string& name)
{
	size_t start = payto.find('?');
	while (start != std::string::npos) {
		start++;
		size_t end = payto.find('&', start);
		std::string pair = payto.substr(start,
			end == std::string::npos ? std::string::npos : end - start);
		size_t equals = pair.find('=');
		if (equals != std::string::npos && pair.substr(0, equals) == name)
			return PercentDecode(pair.substr(equals + 1));
		start = end;
	}
	return "";
}


std::string
PaytoAccount(const std::string& payto)
{
	std::string target = payto.substr(0, payto.find('?'));
	if (target.compare(0, sizeof("payto://iban/") - 1, kIbanPrefix) == 0
		|| target.compare(0, sizeof("payto://x-taler-bank/") - 1,
			kTalerBankPrefix) == 0) {
		// the last path segment: the IBAN after an optional BIC, or the
		// account after the bank's host
		return target.substr(target.rfind('/') + 1);
	}
	return target;
}


std::string
IbanPayto(const std::string& iban, const std::string& receiverName)
{
	return kIbanPrefix + iban + "?receiver-name=" + PercentEncode(receiverName);
}


std::string
TalerBankPayto(const std::string& host, const std::string& account,
	const std::string& receiverName)
{
	return kTalerBankPrefix + host + "/" + PercentEncode(account)
		+ "?receiver-name=" + PercentEncode(receiverName);
}


std::string
PaytoDisplayName(const std::string& payto)
{
	std::string target = payto.substr(0, payto.find('?'));
	if (target.compare(0, sizeof("payto://iban/") - 1, kIbanPrefix) == 0) {
		// payto://iban/[BIC/]IBAN
		std::string rest = target.substr(sizeof("payto://iban/") - 1);
		size_t slash = rest.rfind('/');
		if (slash != std::string::npos)
			rest = rest.substr(slash + 1);
		return FormatIban(rest);
	}
	if (target.compare(0, sizeof("payto://x-taler-bank/") - 1,
			kTalerBankPrefix) == 0) {
		std::string rest = target.substr(sizeof("payto://x-taler-bank/") - 1);
		size_t slash = rest.find('/');
		if (slash != std::string::npos)
			return rest.substr(slash + 1) + " (" + rest.substr(0, slash) + ")";
	}
	return payto;
}


std::string
PaytoAccountKey(const std::string& payto)
{
	std::string target = payto.substr(0, payto.find('?'));
	if (target.compare(0, sizeof("payto://iban/") - 1, kIbanPrefix) == 0)
		return "iban:" + NormalizeIban(PaytoAccount(payto));
	std::string host = PaytoTalerBankHost(payto);
	if (!host.empty())
		return "x-taler-bank:" + host + ":" + PercentDecode(PaytoAccount(payto));
	return std::string();
}


std::string
PaytoTalerBankHost(const std::string& payto)
{
	std::string target = payto.substr(0, payto.find('?'));
	if (target.compare(0, sizeof("payto://x-taler-bank/") - 1,
			kTalerBankPrefix) != 0) {
		return std::string();
	}
	std::string rest = target.substr(sizeof("payto://x-taler-bank/") - 1);
	size_t slash = rest.find('/');
	if (slash == std::string::npos || slash == 0 || slash + 1 == rest.size())
		return std::string();
	std::string host = rest.substr(0, slash);
	for (size_t i = 0; i < host.size(); i++)
		host[i] = tolower((unsigned char)host[i]);
	return host;
}

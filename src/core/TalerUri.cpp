/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "TalerUri.h"

#include <ctype.h>
#include <string.h>


struct uri_scheme {
	const char*			prefix;
	bool				insecure;
};

struct uri_action_entry {
	const char*			name;
	taler_uri_action	action;
};


static const uri_scheme kSchemes[] = {
	{ "taler+http://", true },
	{ "taler://", false }
};

static const uri_action_entry kActions[] = {
	{ "pay", TALER_URI_PAY },
	{ "pay-template", TALER_URI_PAY_TEMPLATE },
	{ "withdraw", TALER_URI_WITHDRAW },
	{ "withdraw-exchange", TALER_URI_WITHDRAW_EXCHANGE },
	{ "refund", TALER_URI_REFUND },
	{ "pay-push", TALER_URI_PAY_PUSH },
	{ "pay-pull", TALER_URI_PAY_PULL },
	{ "add-exchange", TALER_URI_ADD_EXCHANGE }
};


static std::string
ToLower(const std::string& text)
{
	std::string output(text);
	for (size_t i = 0; i < output.size(); i++)
		output[i] = static_cast<char>(tolower(static_cast<unsigned char>(output[i])));
	return output;
}


static std::string
Trim(const std::string& text)
{
	size_t begin = 0;
	size_t end = text.size();
	while (begin < end && isspace(static_cast<unsigned char>(text[begin])) != 0)
		begin++;
	while (end > begin && isspace(static_cast<unsigned char>(text[end - 1])) != 0)
		end--;
	return text.substr(begin, end - begin);
}


TalerUri::TalerUri()
	:
	action(TALER_URI_INVALID),
	insecureHttp(false)
{
}


TalerUri
ParseTalerUri(const std::string& input)
{
	TalerUri result;
	std::string text = Trim(input);
	std::string lowered = ToLower(text);

	size_t schemeLength = 0;
	for (size_t i = 0; i < sizeof(kSchemes) / sizeof(kSchemes[0]); i++) {
		size_t length = strlen(kSchemes[i].prefix);
		if (lowered.compare(0, length, kSchemes[i].prefix) == 0) {
			schemeLength = length;
			result.insecureHttp = kSchemes[i].insecure;
			break;
		}
	}
	if (schemeLength == 0)
		return result;

	size_t slash = text.find('/', schemeLength);
	if (slash == std::string::npos || slash == schemeLength)
		return result;

	result.actionName = lowered.substr(schemeLength, slash - schemeLength);
	result.normalized = lowered.substr(0, schemeLength) + result.actionName
		+ text.substr(slash);

	result.action = TALER_URI_UNSUPPORTED;
	for (size_t i = 0; i < sizeof(kActions) / sizeof(kActions[0]); i++) {
		if (result.actionName == kActions[i].name) {
			result.action = kActions[i].action;
			break;
		}
	}
	return result;
}


const char*
TalerUriActionName(taler_uri_action action)
{
	for (size_t i = 0; i < sizeof(kActions) / sizeof(kActions[0]); i++) {
		if (kActions[i].action == action)
			return kActions[i].name;
	}
	if (action == TALER_URI_UNSUPPORTED)
		return "unsupported";
	return "invalid";
}

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef TALER_URI_H
#define TALER_URI_H


#include <string>


// What a taler:// URI asks the wallet to do, and which wallet-core
// operation handles it.
enum taler_uri_action {
	TALER_URI_INVALID = 0,
	TALER_URI_PAY,					// preparePayForUriV2
	TALER_URI_PAY_TEMPLATE,			// preparePayForTemplateV2
	TALER_URI_WITHDRAW,				// prepareBankIntegratedWithdrawal
	TALER_URI_WITHDRAW_EXCHANGE,	// prepareWithdrawExchange
	TALER_URI_REFUND,				// startRefundQueryForUri
	TALER_URI_PAY_PUSH,				// preparePeerPushCredit
	TALER_URI_PAY_PULL,				// preparePeerPullDebit
	TALER_URI_ADD_EXCHANGE,			// addExchange
	TALER_URI_UNSUPPORTED			// well-formed, not handled yet
};


struct TalerUri {
								TalerUri();

			taler_uri_action	action;
			std::string			actionName;
				// lower-case action as found in the URI
			std::string			normalized;
				// scheme and action lower-cased, rest untouched
			bool				insecureHttp;
				// taler+http:// is only meant for local test setups
};


// Trims whitespace; accepts "taler://" and "taler+http://", case-insensitive.
TalerUri ParseTalerUri(const std::string& text);

const char* TalerUriActionName(taler_uri_action action);


#endif	// TALER_URI_H

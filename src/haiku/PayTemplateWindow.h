/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef PAY_TEMPLATE_WINDOW_H
#define PAY_TEMPLATE_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include "WalletModels.h"


class BStringView;
class BTextControl;


// Asks what a payment template (taler://pay-template) leaves to the buyer:
// the amount, what the payment is for, or both. On Continue it sends
// kMsgPayTemplate with "uri", "amount" (wire form) and "summary", empty
// when the merchant fixed them; the merchant then creates the order, and
// the payment is confirmed as any other.
class PayTemplateWindow : public BWindow {
public:
								PayTemplateWindow(const BMessenger& target,
									const char* uri,
									const TemplateOffer& offer);

	virtual	void				MessageReceived(BMessage* message);

private:
			BMessenger			fTarget;
			BString				fUri;
			TemplateOffer		fOffer;
			BTextControl*		fAmountControl;
			BTextControl*		fSummaryControl;
			BStringView*		fErrorView;
};


#endif	// PAY_TEMPLATE_WINDOW_H

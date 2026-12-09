/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SHARE_LINK_WINDOW_H
#define SHARE_LINK_WINDOW_H


#include <String.h>
#include <Window.h>


class BButton;


enum share_link_kind {
	kShareSentMoney,
		// taler://pay-push: money sent, for the recipient to accept
	kShareRequest
		// taler://pay-pull: money asked for, for the payer to pay
};


// Shows a peer-to-peer link for the user to pass on.
class ShareLinkWindow : public BWindow {
public:
								ShareLinkWindow(share_link_kind kind,
									const char* amount, const char* summary,
									const char* link, time_t expiration);

	virtual	void				MessageReceived(BMessage* message);

private:
			BString				fLink;
			BButton*			fCopyButton;
};


#endif	// SHARE_LINK_WINDOW_H

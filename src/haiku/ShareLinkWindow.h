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


// Shows the taler://pay-push link of money that was just sent, for the
// user to pass on to the recipient.
class ShareLinkWindow : public BWindow {
public:
								ShareLinkWindow(const char* amount,
									const char* summary, const char* link,
									time_t expiration);

	virtual	void				MessageReceived(BMessage* message);

private:
			BString				fLink;
			BButton*			fCopyButton;
};


#endif	// SHARE_LINK_WINDOW_H

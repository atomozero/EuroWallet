/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef TOS_WINDOW_H
#define TOS_WINDOW_H


#include <Message.h>
#include <Messenger.h>
#include <Window.h>


// Shows the terms of service of an exchange. "Accept" sends a copy of the
// given reply message to the target; "Decline" just closes the window.
class TosWindow : public BWindow {
public:
								TosWindow(const char* exchangeBaseUrl,
									const char* terms, const BMessenger& target,
									const BMessage& acceptMessage);

	virtual	void				MessageReceived(BMessage* message);

private:
			BMessenger			fTarget;
			BMessage			fAcceptMessage;
};


#endif	// TOS_WINDOW_H

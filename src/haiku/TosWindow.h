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


// Shows the terms of service of an exchange. "Accept" sends the accept
// message to the target; "Decline", Escape or closing the window send the
// decline message, so that the pending withdrawal can be cancelled.
class TosWindow : public BWindow {
public:
								TosWindow(const char* exchangeName,
									const char* terms, const BMessenger& target,
									const BMessage& acceptMessage,
									const BMessage& declineMessage);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			BMessenger			fTarget;
			BMessage			fAcceptMessage;
			BMessage			fDeclineMessage;
			bool				fAnswered;
};


#endif	// TOS_WINDOW_H

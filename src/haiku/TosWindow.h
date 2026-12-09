/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef TOS_WINDOW_H
#define TOS_WINDOW_H


#include <Message.h>
#include <Messenger.h>
#include <Window.h>


class BTextView;


// Shows the terms of service of an exchange. "Accept" sends the accept
// message to the target; "Decline", Escape or closing the window send the
// decline message, so that a pending withdrawal can be cancelled. Without
// an accept label the terms are only shown; without a decline label the
// other button is called Close.
class TosWindow : public BWindow {
public:
								TosWindow(const char* intro, const char* terms,
									const char* acceptLabel,
									const char* declineLabel,
									const BMessenger& target,
									const BMessage& acceptMessage,
									const BMessage& declineMessage);

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
	static	void				_SetTerms(BTextView* textView,
									const char* terms);

			BMessenger			fTarget;
			BMessage			fAcceptMessage;
			BMessage			fDeclineMessage;
			bool				fAnswered;
};


#endif	// TOS_WINDOW_H

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef OPEN_URI_WINDOW_H
#define OPEN_URI_WINDOW_H


#include <Messenger.h>
#include <Window.h>


class BButton;
class BTextControl;


// Asks for a taler:// URI and sends kMsgOpenUri ("uri") to the target.
class OpenUriWindow : public BWindow {
public:
								OpenUriWindow(const BMessenger& target);

	virtual	void				MessageReceived(BMessage* message);

private:
			BMessenger			fTarget;
			BTextControl*		fUriControl;
			BButton*			fOpenButton;
};


#endif	// OPEN_URI_WINDOW_H

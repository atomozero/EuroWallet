/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef CONFIRM_WINDOW_H
#define CONFIRM_WINDOW_H


#include <Messenger.h>
#include <String.h>
#include <Window.h>

#include <vector>


class BButton;
class DetailsView;


// Asks the user to approve a movement of money. Shows what, to whom and
// how much including fees, and names the action on the default button
// ("Pay 5,10 EUR"), never a plain "OK".
//
// Exactly one of the two messages is sent to the target: the confirm
// message from the default button, the cancel message otherwise (Cancel,
// Escape or closing the window), so that the caller can clean up.
//
// With choices (AddChoice()) the user picks one first: its own confirm
// message and button label replace the window's, and a choice that cannot
// be taken is shown but cannot be picked.
class ConfirmWindow : public BWindow {
public:
								ConfirmWindow(const char* title,
									const char* heading, const char* intro,
									const BMessenger& target,
									const BMessage& confirmMessage,
									const BMessage& cancelMessage);

			// Fill in before Go().
			DetailsView*		Details() const { return fDetails; }
			void				SetNote(const char* note);
			void				SetConfirmLabel(const char* label);
			void				AddChoice(const char* label,
									const char* details, bool enabled,
									const BMessage& confirmMessage,
									const char* confirmLabel);
			void				SelectChoice(int32 index);

			void				Go();

	virtual	void				MessageReceived(BMessage* message);
	virtual	bool				QuitRequested();

private:
			struct Choice {
				BString			label;
				BString			details;
				bool			enabled;
				BMessage		confirmMessage;
				BString			confirmLabel;
			};

			void				_UpdateChoice();

private:
			std::vector<Choice>	fChoices;
			int32				fSelectedChoice;
			BButton*			fConfirmButton;
			BString				fHeading;
			BString				fIntro;
			BString				fNote;
			BString				fConfirmLabel;
			DetailsView*		fDetails;
			BMessenger			fTarget;
			BMessage			fConfirmMessage;
			BMessage			fCancelMessage;
			bool				fAnswered;
};


#endif	// CONFIRM_WINDOW_H

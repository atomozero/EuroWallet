/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "TosWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextView.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TosWindow"


static const uint32 kMsgAcceptClicked = 'acpt';
static const uint32 kMsgDeclineClicked = 'decl';


TosWindow::TosWindow(const char* exchangeBaseUrl, const char* terms,
	const BMessenger& target, const BMessage& acceptMessage)
	:
	BWindow(BRect(0, 0, 560, 480), B_TRANSLATE("Terms of service"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fAcceptMessage(acceptMessage)
{
	BString intro(B_TRANSLATE("To use %exchange% you must accept its terms of "
		"service."));
	intro.ReplaceFirst("%exchange%", exchangeBaseUrl);
	BStringView* introView = new BStringView("intro", intro.String());

	BTextView* textView = new BTextView("terms");
	textView->SetText(terms);
	textView->MakeEditable(false);
	textView->SetWordWrap(true);
	BScrollView* scrollView = new BScrollView("scroll", textView, 0, false,
		true);

	BButton* acceptButton = new BButton("accept", B_TRANSLATE("Accept"),
		new BMessage(kMsgAcceptClicked));
	BButton* declineButton = new BButton("decline", B_TRANSLATE("Decline"),
		new BMessage(kMsgDeclineClicked));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(introView)
		.Add(scrollView, 1.0f)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(declineButton)
			.Add(acceptButton)
		.End();

	CenterOnScreen();
}


void
TosWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAcceptClicked:
			fTarget.SendMessage(&fAcceptMessage);
			Quit();
			break;
		case kMsgDeclineClicked:
			Quit();
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}

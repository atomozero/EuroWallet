/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "OpenUriWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <TextControl.h>

#include "WalletMessages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "OpenUriWindow"


static const uint32 kMsgOpenClicked = 'opcl';
static const uint32 kMsgCancelClicked = 'cncl';


OpenUriWindow::OpenUriWindow(const BMessenger& target)
	:
	BWindow(BRect(0, 0, 480, 100), B_TRANSLATE("Open Taler link"),
		B_FLOATING_WINDOW_LOOK, B_MODAL_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE),
	fTarget(target)
{
	fUriControl = new BTextControl("uri", B_TRANSLATE("Link:"), "", NULL);
	fUriControl->SetExplicitMinSize(BSize(be_plain_font->StringWidth("m") * 40,
		B_SIZE_UNSET));

	fOpenButton = new BButton("open", B_TRANSLATE("Open"),
		new BMessage(kMsgOpenClicked));
	BButton* cancelButton = new BButton("cancel", B_TRANSLATE("Cancel"),
		new BMessage(kMsgCancelClicked));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(fUriControl)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(fOpenButton)
		.End();

	SetDefaultButton(fOpenButton);
	fUriControl->MakeFocus(true);
	CenterOnScreen();
}


void
OpenUriWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgOpenClicked:
		{
			BString uri(fUriControl->Text());
			uri.Trim();
			if (uri.IsEmpty())
				break;

			BMessage openMessage(kMsgOpenUri);
			openMessage.AddString("uri", uri);
			fTarget.SendMessage(&openMessage);
			Quit();
			break;
		}
		case kMsgCancelClicked:
			Quit();
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}

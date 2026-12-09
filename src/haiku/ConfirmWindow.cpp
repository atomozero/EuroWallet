/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "ConfirmWindow.h"

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <StringView.h>

#include "DetailsView.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ConfirmWindow"


static const uint32 kMsgConfirmClicked = 'cfok';
static const float kHeadingFontScale = 1.4f;
static const float kTextWidthEms = 28.0f;


ConfirmWindow::ConfirmWindow(const char* title, const char* heading,
	const char* intro, const BMessenger& target,
	const BMessage& confirmMessage, const BMessage& cancelMessage)
	:
	BWindow(BRect(0, 0, 100, 100), title, B_TITLED_WINDOW_LOOK,
		B_MODAL_APP_WINDOW_FEEL,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_NOT_MINIMIZABLE
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fHeading(heading),
	fIntro(intro),
	fConfirmLabel(B_TRANSLATE("Confirm")),
	fDetails(new DetailsView("details")),
	fTarget(target),
	fConfirmMessage(confirmMessage),
	fCancelMessage(cancelMessage),
	fAnswered(false)
{
}


void
ConfirmWindow::SetNote(const char* note)
{
	fNote = note;
}


void
ConfirmWindow::SetConfirmLabel(const char* label)
{
	fConfirmLabel = label;
}


void
ConfirmWindow::Go()
{
	BStringView* headingView = new BStringView("heading", fHeading.String());
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	headingView->SetFont(&font);

	BBox* box = new BBox("box");
	box->AddChild(fDetails);

	BButton* cancelButton = new BButton("cancel", B_TRANSLATE("Cancel"),
		new BMessage(B_QUIT_REQUESTED));
	BButton* confirmButton = new BButton("confirm", fConfirmLabel.String(),
		new BMessage(kMsgConfirmClicked));

	BLayoutBuilder::Group<> builder(this, B_VERTICAL, B_USE_DEFAULT_SPACING);
	builder.SetInsets(B_USE_WINDOW_INSETS)
		.Add(headingView);
	if (!fIntro.IsEmpty())
		builder.Add(CreateWrappedText(fIntro.String(), kTextWidthEms, false));
	builder.Add(box);
	if (!fNote.IsEmpty())
		builder.Add(CreateWrappedText(fNote.String(), kTextWidthEms, true));
	builder.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(confirmButton)
		.End();

	SetDefaultButton(confirmButton);
	ResizeToPreferred();
	CenterOnScreen();
	Show();
}


void
ConfirmWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgConfirmClicked:
			fAnswered = true;
			fTarget.SendMessage(&fConfirmMessage);
			Quit();
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}


bool
ConfirmWindow::QuitRequested()
{
	// Cancel button, Escape and the close box all end up here.
	if (!fAnswered) {
		fAnswered = true;
		fTarget.SendMessage(&fCancelMessage);
	}
	return true;
}

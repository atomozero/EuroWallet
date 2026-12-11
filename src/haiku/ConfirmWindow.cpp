/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "ConfirmWindow.h"

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <LayoutBuilder.h>
#include <RadioButton.h>
#include <StringView.h>

#include "DetailsView.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ConfirmWindow"


static const uint32 kMsgConfirmClicked = 'cfok';
static const uint32 kMsgChoiceClicked = 'cfch';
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
	fSelectedChoice(-1),
	fConfirmButton(NULL),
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
ConfirmWindow::AddChoice(const char* label, const char* details, bool enabled,
	const BMessage& confirmMessage, const char* confirmLabel)
{
	Choice choice;
	choice.label = label;
	choice.details = details;
	choice.enabled = enabled;
	choice.confirmMessage = confirmMessage;
	choice.confirmLabel = confirmLabel;
	fChoices.push_back(choice);
}


void
ConfirmWindow::SelectChoice(int32 index)
{
	if (index >= 0 && index < (int32)fChoices.size()
		&& fChoices[index].enabled) {
		fSelectedChoice = index;
	}
}


void
ConfirmWindow::_UpdateChoice()
{
	if (fConfirmButton == NULL || fChoices.empty())
		return;
	if (fSelectedChoice < 0) {
		fConfirmButton->SetEnabled(false);
		return;
	}
	const Choice& choice = fChoices[fSelectedChoice];
	fConfirmMessage = choice.confirmMessage;
	fConfirmButton->SetLabel(choice.confirmLabel.String());
	fConfirmButton->SetEnabled(true);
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
	fConfirmButton = confirmButton;

	// the choices, one radio button each with what it means below
	BGroupView* choicesView = NULL;
	if (!fChoices.empty()) {
		if (fSelectedChoice < 0) {
			for (size_t i = 0; i < fChoices.size(); i++) {
				if (fChoices[i].enabled) {
					fSelectedChoice = (int32)i;
					break;
				}
			}
		}
		choicesView = new BGroupView(B_VERTICAL, 0);
		BLayoutBuilder::Group<> choices(choicesView);
		for (size_t i = 0; i < fChoices.size(); i++) {
			BMessage* clicked = new BMessage(kMsgChoiceClicked);
			clicked->AddInt32("index", (int32)i);
			BRadioButton* radio = new BRadioButton(fChoices[i].label.String(),
				clicked);
			radio->SetEnabled(fChoices[i].enabled);
			radio->SetValue((int32)i == fSelectedChoice
				? B_CONTROL_ON : B_CONTROL_OFF);
			choices.Add(radio);
			if (!fChoices[i].details.IsEmpty()) {
				BView* details = CreateWrappedText(fChoices[i].details.String(),
					kTextWidthEms, true);
				BGroupView* indented = new BGroupView(B_VERTICAL, 0);
				BLayoutBuilder::Group<>(indented)
					.SetInsets(be_control_look->DefaultLabelSpacing() * 4, 0,
						0, B_USE_SMALL_SPACING)
					.Add(details);
				choices.Add(indented);
			}
		}
	}

	BLayoutBuilder::Group<> builder(this, B_VERTICAL, B_USE_DEFAULT_SPACING);
	builder.SetInsets(B_USE_WINDOW_INSETS)
		.Add(headingView);
	if (!fIntro.IsEmpty())
		builder.Add(CreateWrappedText(fIntro.String(), kTextWidthEms, false));
	builder.Add(box);
	if (choicesView != NULL)
		builder.Add(choicesView);
	if (!fNote.IsEmpty())
		builder.Add(CreateWrappedText(fNote.String(), kTextWidthEms, true));
	builder.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(cancelButton)
			.Add(confirmButton)
		.End();

	SetDefaultButton(confirmButton);
	_UpdateChoice();
	ResizeToPreferred();
	CenterOnScreen();
	Show();
}


void
ConfirmWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgChoiceClicked:
			SelectChoice(message->GetInt32("index", -1));
			_UpdateChoice();
			break;

		case kMsgConfirmClicked:
			if (!fChoices.empty() && fSelectedChoice < 0)
				break;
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

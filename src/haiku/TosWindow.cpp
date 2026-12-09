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

#include "MarkdownText.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TosWindow"


static const uint32 kMsgAcceptClicked = 'acpt';
static const float kHeadingFontScale = 1.4f;
static const float kTermsWidthEms = 40.0f;
static const float kTermsHeightEms = 20.0f;
static const float kTitleFontScale = 1.25f;
static const float kSectionFontScale = 1.1f;


TosWindow::TosWindow(const char* intro, const char* terms,
	const char* acceptLabel, const char* declineLabel,
	const BMessenger& target,
	const BMessage& acceptMessage, const BMessage& declineMessage)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Terms of service"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fAcceptMessage(acceptMessage),
	fDeclineMessage(declineMessage),
	fAnswered(false)
{
	BStringView* headingView = new BStringView("heading",
		B_TRANSLATE("Terms of service"));
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	headingView->SetFont(&font);

	BView* introView = CreateWrappedText(intro, kTermsWidthEms, false);

	BTextView* textView = new BTextView("terms");
	textView->MakeEditable(false);
	_SetTerms(textView, terms);
	textView->SetWordWrap(true);
	textView->SetInsets(be_plain_font->Size(), be_plain_font->Size() / 2,
		be_plain_font->Size(), be_plain_font->Size() / 2);
	BScrollView* scrollView = new BScrollView("scroll", textView, 0, false,
		true);
	float em = be_plain_font->Size();
	// the preferred size of a scroll view is tiny: ask for room to read
	scrollView->SetExplicitMinSize(BSize(em * kTermsWidthEms,
		em * kTermsHeightEms));

	BButton* acceptButton = new BButton("accept",
		acceptLabel != NULL ? acceptLabel : "", new BMessage(kMsgAcceptClicked));
	BButton* declineButton = new BButton("decline", declineLabel != NULL
			? declineLabel : B_TRANSLATE("Close"),
		new BMessage(B_QUIT_REQUESTED));

	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(headingView)
		.Add(introView)
		.Add(scrollView, 1.0f)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(declineButton)
			.Add(acceptButton)
		.End();

	if (acceptLabel != NULL)
		SetDefaultButton(acceptButton);
	else {
		acceptButton->Hide();
		SetDefaultButton(declineButton);
	}
	ResizeToPreferred();
	CenterOnScreen();
}


void
TosWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAcceptClicked:
			fAnswered = true;
			fTarget.SendMessage(&fAcceptMessage);
			Quit();
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
TosWindow::_SetTerms(BTextView* textView, const char* terms)
{
	if (!LooksLikeMarkdown(terms)) {
		textView->SetText(terms);
		return;
	}

	// read as text, with the headings in bold
	std::vector<TextHeading> headings;
	std::string text = MarkdownToText(terms, headings);
	textView->SetStylable(true);
	textView->SetText(text.c_str());
	for (size_t i = 0; i < headings.size(); i++) {
		BFont font(be_bold_font);
		font.SetSize(be_plain_font->Size() * (headings[i].level == 1
			? kTitleFontScale : kSectionFontScale));
		textView->SetFontAndColor(headings[i].offset,
			headings[i].offset + headings[i].length, &font, B_FONT_ALL);
	}
}


bool
TosWindow::QuitRequested()
{
	if (!fAnswered) {
		fAnswered = true;
		fTarget.SendMessage(&fDeclineMessage);
	}
	return true;
}

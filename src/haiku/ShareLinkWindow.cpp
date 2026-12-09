/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "ShareLinkWindow.h"

#include <Box.h>
#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <TextControl.h>

#include "DetailsView.h"
#include "Formatting.h"
#include "QrCodeView.h"
#include "TextClipboard.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ShareLinkWindow"


static const uint32 kMsgCopyLink = 'cpln';
static const float kTextWidth = 34;
	// in ems
static const float kHeadingFontScale = 1.3f;


ShareLinkWindow::ShareLinkWindow(share_link_kind kind, const char* amount,
	const char* summary, const char* link, time_t expiration)
	:
	BWindow(BRect(0, 0, 100, 100), kind == kShareRequest
			? B_TRANSLATE("Request money") : B_TRANSLATE("Send money"),
		B_TITLED_WINDOW, B_NOT_ZOOMABLE | B_NOT_RESIZABLE
			| B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fLink(link)
{
	bool request = kind == kShareRequest;
	BStringView* heading = new BStringView("heading", request
		? B_TRANSLATE("The payment request is ready")
		: B_TRANSLATE("The money is ready to be sent"));
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BView* intro = CreateWrappedText(request
		? B_TRANSLATE("Send this link to the person who should pay, for "
			"example by e-mail or in a chat. They pay it with a GNU Taler "
			"wallet and the money arrives in this wallet.")
		: B_TRANSLATE("Send this link to the recipient, for example by e-mail "
			"or in a chat. Whoever opens it first with a GNU Taler wallet "
			"receives the money, so share it only with them."),
		kTextWidth, false);

	DetailsView* details = new DetailsView("details");
	details->AddRow(B_TRANSLATE("Purpose:"), summary);
	details->AddTotalRow(B_TRANSLATE("Amount:"), amount);
	BBox* box = new BBox("box");
	box->AddChild(details);

	BTextControl* linkControl = new BTextControl("link",
		B_TRANSLATE("Link:"), link, NULL);
	linkControl->TextView()->MakeEditable(false);

	BString note(request
		? B_TRANSLATE("The request can be paid until %date%. Until then you "
			"can find the link again in the transaction's details.")
		: B_TRANSLATE("If nobody accepts it by %date%, the money comes back "
			"to this wallet. Until then you can find the link again in the "
			"transaction's details."));
	note.ReplaceFirst("%date%", FormatDateTime(expiration));
	BView* noteView = CreateWrappedText(note.String(), kTextWidth, true);

	fCopyButton = new BButton("copy", B_TRANSLATE("Copy link"),
		new BMessage(kMsgCopyLink));
	BButton* closeButton = new BButton("close", B_TRANSLATE("Close"),
		new BMessage(B_QUIT_REQUESTED));

	// a phone wallet can scan the link off the screen
	QrCodeView* qrView = new QrCodeView("qr code", link);
	BView* scanView = CreateWrappedText(request
		? B_TRANSLATE("Or let the payer scan this code with a GNU Taler "
			"wallet on a phone.")
		: B_TRANSLATE("Or let the recipient scan this code with a GNU Taler "
			"wallet on a phone."), kTextWidth / 2, true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(heading)
		.Add(intro)
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.Add(qrView)
			.AddGroup(B_VERTICAL, B_USE_DEFAULT_SPACING)
				.Add(box)
				.Add(scanView)
				.AddGlue()
			.End()
		.End()
		.Add(linkControl)
		.Add(noteView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(closeButton)
			.Add(fCopyButton)
		.End();

	if (!qrView->IsValid()) {
		qrView->Hide();
		scanView->Hide();
	}

	SetDefaultButton(fCopyButton);
	ResizeToPreferred();
	CenterOnScreen();
}


void
ShareLinkWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgCopyLink:
			if (CopyTextToClipboard(fLink.String()) == B_OK)
				fCopyButton->SetLabel(B_TRANSLATE("Link copied"));
			break;
		default:
			BWindow::MessageReceived(message);
			break;
	}
}

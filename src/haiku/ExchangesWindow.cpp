/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "ExchangesWindow.h"

#include <math.h>

#include <algorithm>

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <Invoker.h>
#include <LayoutBuilder.h>
#include <StringView.h>
#include <TextControl.h>

#include "Formatting.h"
#include "JsonValue.h"
#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "ExchangesWindow"


static const uint32 kMsgSelectionChanged = 'exsl';
static const uint32 kMsgTosClicked = 'extc';
static const uint32 kMsgRemoveClicked = 'exrc';
static const uint32 kMsgAddClicked = 'exac';
static const uint32 kMsgUrlChanged = 'excu';
static const uint32 kMsgRemoveConfirmed = 'exrk';

static const float kTextWidth = 40;
	// in ems
static const float kHeadingFontScale = 1.3f;

enum {
	kExchangeColumn,
	kCurrencyColumn,
	kTermsColumn,
	kStatusColumn
};


static BString
UpdateStatusLabel(const std::string& status)
{
	if (status == "ready" || status == "ready-update")
		return B_TRANSLATE("Available");
	if (status == "unavailable-update")
		return B_TRANSLATE("Unreachable");
	if (status == "outdated-update")
		return B_TRANSLATE("Out of date");
	if (status == "suspended")
		return B_TRANSLATE("Suspended");
	return B_TRANSLATE("Updating…");
}


static BString
TosStatusLabel(const std::string& status)
{
	if (status == "accepted")
		return B_TRANSLATE("Accepted");
	if (status == "missing-tos")
		return B_TRANSLATE("None");
	return B_TRANSLATE("Not accepted yet");
}


// Wide enough for the title and every value, in any language.
static float
ColumnWidth(const char* title, const char* const* values, int32 count)
{
	float width = be_bold_font->StringWidth(title);
	for (int32 i = 0; i < count; i++)
		width = std::max(width, be_plain_font->StringWidth(values[i]));
	return ceilf(width + be_plain_font->Size() * 2);
}


ExchangesWindow::ExchangesWindow(const BMessenger& target)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Exchanges"), B_TITLED_WINDOW,
		B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target)
{
	float em = be_plain_font->Size();

	BStringView* heading = new BStringView("heading",
		B_TRANSLATE("Exchanges"));
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	heading->SetFont(&font);

	BView* intro = CreateWrappedText(B_TRANSLATE("Exchanges issue the coins "
		"in this wallet and change them back into money. SkeiWallet adds one "
		"by itself when you withdraw from a bank; here you can add one by "
		"its address, read its terms of service or remove it."),
		kTextWidth, false);

	fList = new BColumnListView("exchanges", B_NAVIGABLE, B_FANCY_BORDER,
		false);
	fList->SetSelectionMode(B_SINGLE_SELECTION_LIST);
	fList->SetColumnFlags(B_ALLOW_COLUMN_RESIZE);
	fList->SetSelectionMessage(new BMessage(kMsgSelectionChanged));
	fList->SetInvocationMessage(new BMessage(kMsgTosClicked));
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Exchange"), em * 16,
		em * 6, em * 40, B_TRUNCATE_MIDDLE), kExchangeColumn);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Currency"), em * 7,
		em * 4, em * 12, B_TRUNCATE_END), kCurrencyColumn);
	BString terms[] = { TosStatusLabel("accepted"),
		TosStatusLabel("missing-tos"), TosStatusLabel("proposed") };
	BString states[] = { UpdateStatusLabel("ready"),
		UpdateStatusLabel("unavailable-update"),
		UpdateStatusLabel("outdated-update"), UpdateStatusLabel("suspended"),
		UpdateStatusLabel("") };
	const char* termValues[] = { terms[0], terms[1], terms[2] };
	const char* stateValues[] = { states[0], states[1], states[2], states[3],
		states[4] };
	float termsWidth = ColumnWidth(B_TRANSLATE("Terms of service"),
		termValues, B_COUNT_OF(termValues));
	float statusWidth = ColumnWidth(B_TRANSLATE("Status"), stateValues,
		B_COUNT_OF(stateValues));
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Terms of service"),
		termsWidth, em * 5, termsWidth * 2, B_TRUNCATE_END), kTermsColumn);
	fList->AddColumn(new BStringColumn(B_TRANSLATE("Status"), statusWidth,
		em * 5, statusWidth * 2, B_TRUNCATE_END), kStatusColumn);
	fList->SetExplicitMinSize(BSize(em * 25 + termsWidth + statusWidth,
		em * 10));

	fTosButton = new BButton("tos", B_TRANSLATE("Terms of service…"),
		new BMessage(kMsgTosClicked));
	fRemoveButton = new BButton("remove", B_TRANSLATE("Remove…"),
		new BMessage(kMsgRemoveClicked));

	fUrlControl = new BTextControl("url", B_TRANSLATE("Add an exchange:"),
		"", NULL);
	fUrlControl->SetModificationMessage(new BMessage(kMsgUrlChanged));
	BButton* addButton = new BButton("add", B_TRANSLATE("Add"),
		new BMessage(kMsgAddClicked));

	fErrorView = new BStringView("error", "");
	fErrorView->SetHighColor(tint_color(ui_color(B_FAILURE_COLOR),
		B_DARKEN_1_TINT));
	fErrorView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));
	// takes room only while it has something to say
	fErrorView->Hide();

	BButton* closeButton = new BButton("close", B_TRANSLATE("Close"),
		new BMessage(B_QUIT_REQUESTED));

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(heading)
		.Add(intro)
		.Add(fList, 1.0f)
		.AddGroup(B_HORIZONTAL)
			.Add(fTosButton)
			.Add(fRemoveButton)
			.AddGlue()
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(fUrlControl->CreateLabelLayoutItem())
			.Add(fUrlControl->CreateTextViewLayoutItem(), 1.0f)
			.Add(addButton)
		.End()
		.Add(fErrorView)
		.AddGroup(B_HORIZONTAL)
			.AddGlue()
			.Add(closeButton)
		.End();

	// Enter adds what was typed; nothing else here needs a default
	SetDefaultButton(addButton);
	fUrlControl->MakeFocus(true);
	_UpdateButtons();
	ResizeToPreferred();
	CenterOnScreen();
}


void
ExchangesWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgExchangesUpdated:
			_SetExchanges(message);
			break;

		case kMsgSelectionChanged:
			_UpdateButtons();
			break;

		case kMsgTosClicked:
			_SendForSelected(kMsgShowExchangeTos);
			break;

		case kMsgRemoveClicked:
		{
			const ExchangeSummary* exchange = _Selected();
			if (exchange == NULL)
				break;
			BString text(B_TRANSLATE("Remove %exchange% from this wallet?\n\n"
				"SkeiWallet adds it again when you withdraw from a bank that "
				"uses it."));
			text.ReplaceFirst("%exchange%", HostOf(exchange->baseUrl));
			BAlert* alert = new BAlert(B_TRANSLATE("Remove exchange"),
				text.String(), B_TRANSLATE("Cancel"), B_TRANSLATE("Remove"),
				NULL, B_WIDTH_AS_USUAL, B_WARNING_ALERT);
			alert->SetShortcut(0, B_ESCAPE);
			BMessage* reply = new BMessage(kMsgRemoveConfirmed);
			reply->AddString("exchange", exchange->baseUrl.c_str());
			alert->Go(new BInvoker(reply, this));
			break;
		}

		case kMsgRemoveConfirmed:
			if (message->GetInt32("which", 0) == 1) {
				BMessage remove(kMsgRemoveExchange);
				remove.AddString("exchange",
					message->GetString("exchange", ""));
				fTarget.SendMessage(&remove);
			}
			break;

		case kMsgAddClicked:
			_Add();
			break;

		case kMsgUrlChanged:
			_SetError(NULL);
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
ExchangesWindow::_SetExchanges(const BMessage* message)
{
	JsonValue result;
	JsonValue::Parse(message->GetString("result", "{}"), result);
	std::vector<ExchangeSummary> exchanges;
	if (!ParseExchanges(result, exchanges))
		return;

	// keep the selection across updates
	std::string selected;
	if (const ExchangeSummary* exchange = _Selected())
		selected = exchange->baseUrl;

	fList->Clear();
	fExchanges = exchanges;
	for (size_t i = 0; i < fExchanges.size(); i++) {
		const ExchangeSummary& exchange = fExchanges[i];
		BRow* row = new BRow();
		row->SetField(new BStringField(HostOf(exchange.baseUrl)),
			kExchangeColumn);
		row->SetField(new BStringField(exchange.currency.c_str()),
			kCurrencyColumn);
		row->SetField(new BStringField(TosStatusLabel(exchange.tosStatus)),
			kTermsColumn);
		row->SetField(new BStringField(
			UpdateStatusLabel(exchange.updateStatus)), kStatusColumn);
		fList->AddRow(row);
		if (exchange.baseUrl == selected)
			fList->AddToSelection(row);
	}
	_UpdateButtons();
}


const ExchangeSummary*
ExchangesWindow::_Selected() const
{
	BRow* row = fList->CurrentSelection();
	if (row == NULL)
		return NULL;
	// the user may have sorted the list: find the row by its host
	BStringField* field = static_cast<BStringField*>(
		row->GetField(kExchangeColumn));
	for (size_t i = 0; i < fExchanges.size(); i++) {
		if (HostOf(fExchanges[i].baseUrl) == field->String())
			return &fExchanges[i];
	}
	return NULL;
}


void
ExchangesWindow::_UpdateButtons()
{
	bool selected = _Selected() != NULL;
	fTosButton->SetEnabled(selected);
	fRemoveButton->SetEnabled(selected);
}


void
ExchangesWindow::_Add()
{
	BString url(fUrlControl->Text());
	url.Trim();
	if (url.IsEmpty())
		return;
	if (url.FindFirst("://") < 0)
		url.Prepend("https://");
	if ((!url.StartsWith("https://") && !url.StartsWith("http://"))
		|| url.Length() <= 8 || url.FindFirst(' ') >= 0) {
		_SetError(B_TRANSLATE("Enter the exchange's web address, "
			"for example https://exchange.demo.taler.net/."));
		fUrlControl->MakeFocus(true);
		return;
	}
	if (!url.EndsWith("/"))
		url << "/";

	BMessage add(kMsgAddExchange);
	add.AddString("exchange", url);
	fTarget.SendMessage(&add);
	fUrlControl->SetText("");
}


void
ExchangesWindow::_SendForSelected(uint32 what)
{
	const ExchangeSummary* exchange = _Selected();
	if (exchange == NULL)
		return;
	BMessage message(what);
	message.AddString("exchange", exchange->baseUrl.c_str());
	fTarget.SendMessage(&message);
}


void
ExchangesWindow::_SetError(const char* text)
{
	if (text == NULL || text[0] == '\0') {
		if (!fErrorView->IsHidden())
			fErrorView->Hide();
		return;
	}
	fErrorView->SetText(text);
	if (fErrorView->IsHidden())
		fErrorView->Show();
}

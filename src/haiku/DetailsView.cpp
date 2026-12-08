/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "DetailsView.h"

#include <GridLayout.h>
#include <SeparatorView.h>
#include <StringView.h>


static const float kMaxValueWidthEms = 30.0f;
	// longer values (URLs, identifiers) are truncated in the middle


DetailsView::DetailsView(const char* name)
	:
	BView(name, 0),
	fLayout(new BGridLayout(B_USE_DEFAULT_SPACING, B_USE_SMALL_SPACING)),
	fRows(0)
{
	SetLayout(fLayout);
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	fLayout->SetInsets(B_USE_SMALL_INSETS);
}


void
DetailsView::AddRow(const char* label, const char* value)
{
	_AddRow(label, value, false);
}


void
DetailsView::AddTotalRow(const char* label, const char* value)
{
	_AddRow(label, value, true);
}


void
DetailsView::AddSeparator()
{
	fLayout->AddView(new BSeparatorView(B_HORIZONTAL), 0, fRows, 2, 1);
	fRows++;
}


void
DetailsView::_AddRow(const char* label, const char* value, bool total)
{
	BStringView* labelView = new BStringView(NULL, label);
	BStringView* valueView = new BStringView(NULL, value);

	if (total) {
		labelView->SetFont(be_bold_font);
		valueView->SetFont(be_bold_font);
	} else {
		labelView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
	}

	BFont font;
	valueView->GetFont(&font);
	BString text(value);
	font.TruncateString(&text, B_TRUNCATE_MIDDLE,
		font.Size() * kMaxValueWidthEms);
	valueView->SetText(text.String());
	if (text != value)
		valueView->SetToolTip(value);

	valueView->SetAlignment(B_ALIGN_RIGHT);
	valueView->SetExplicitAlignment(BAlignment(B_ALIGN_RIGHT,
		B_ALIGN_VERTICAL_CENTER));

	fLayout->AddView(labelView, 0, fRows);
	fLayout->AddView(valueView, 1, fRows);
	fRows++;
}

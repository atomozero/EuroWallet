/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "ConnectionView.h"

#include <ControlLook.h>
#include <InterfaceDefs.h>


ConnectionView::ConnectionView(const char* name)
	:
	BView(name, B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
	fState(kConnecting)
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	SetLowUIColor(B_PANEL_BACKGROUND_COLOR);
	SetHighUIColor(B_PANEL_TEXT_COLOR);
}


void
ConnectionView::SetState(connection_state state, const char* text)
{
	if (fState == state && fText == text)
		return;
	fState = state;
	fText = text;
	InvalidateLayout();
	Invalidate();
}


float
ConnectionView::_DotSize() const
{
	font_height height;
	GetFontHeight(&height);
	return floorf((height.ascent + height.descent) * 0.6f);
}


void
ConnectionView::Draw(BRect /*updateRect*/)
{
	BRect bounds = Bounds();
	font_height height;
	GetFontHeight(&height);

	rgb_color dotColor;
	switch (fState) {
		case kConnected:
			dotColor = ui_color(B_SUCCESS_COLOR);
			break;
		case kDisconnected:
			dotColor = ui_color(B_FAILURE_COLOR);
			break;
		case kConnecting:
		default:
			dotColor = tint_color(ui_color(B_PANEL_BACKGROUND_COLOR),
				B_DARKEN_3_TINT);
			break;
	}

	float dotSize = _DotSize();
	BRect dot(0, 0, dotSize - 1, dotSize - 1);
	dot.OffsetTo(bounds.left + 1,
		floorf(bounds.top + (bounds.Height() - dotSize) / 2));
	SetHighColor(dotColor);
	FillEllipse(dot);
	SetHighColor(tint_color(dotColor, B_DARKEN_2_TINT));
	StrokeEllipse(dot);

	float left = dot.right + be_control_look->DefaultLabelSpacing();
	BString text(fText);
	TruncateString(&text, B_TRUNCATE_END, bounds.right - left);
	SetHighUIColor(B_PANEL_TEXT_COLOR);
	DrawString(text.String(), BPoint(left, floorf(bounds.top
		+ (bounds.Height() + height.ascent - height.descent) / 2)));
}


BSize
ConnectionView::MinSize()
{
	font_height height;
	GetFontHeight(&height);
	// the whole text: it says whether the figures can be trusted
	return BSize(_DotSize() + be_control_look->DefaultLabelSpacing()
			+ StringWidth(fText.String()) + 2,
		ceilf(height.ascent + height.descent + height.leading));
}


BSize
ConnectionView::PreferredSize()
{
	return MinSize();
}

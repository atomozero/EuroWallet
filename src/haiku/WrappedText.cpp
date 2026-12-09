/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WrappedText.h"

#include <GroupView.h>
#include <String.h>
#include <StringView.h>


static const float kSmallFontScale = 0.9f;


BView*
CreateWrappedText(const char* text, float widthEms, bool small)
{
	BFont font(be_plain_font);
	if (small)
		font.SetSize(font.Size() * kSmallFontScale);
	float maxWidth = be_plain_font->Size() * widthEms;

	BGroupView* group = new BGroupView(B_VERTICAL, 0);
	// reserve the wrapping width, so that no line touches the window edge
	group->SetExplicitMinSize(BSize(maxWidth, B_SIZE_UNSET));
	BString remaining(text);
	while (!remaining.IsEmpty()) {
		BString line;
		int32 position = 0;
		while (position < remaining.Length()) {
			int32 next = remaining.FindFirst(' ', position + 1);
			if (next < 0)
				next = remaining.Length();
			BString candidate;
			remaining.CopyInto(candidate, 0, next);
			if (!line.IsEmpty() && font.StringWidth(candidate) > maxWidth)
				break;
			line = candidate;
			position = next;
		}
		remaining.Remove(0, position);
		remaining.Trim();

		BStringView* view = new BStringView(NULL, line.String());
		view->SetFont(&font);
		if (small)
			view->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
		group->GroupLayout()->AddView(view);
	}
	return group;
}

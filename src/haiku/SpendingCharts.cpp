/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "SpendingCharts.h"

#include <InterfaceDefs.h>
#include <Window.h>

#include <math.h>

#include "Amount.h"
#include "Formatting.h"


static const float kBarMaxWidth = 24;
static const float kBarRadius = 4;
static const float kMarkGap = 2;
static const float kPadding = 8;


static rgb_color
Color(uint8 red, uint8 green, uint8 blue)
{
	return make_color(red, green, blue);
}


// first, with weight of second (0 to 1) mixed in
static rgb_color
Mix(rgb_color first, rgb_color second, float weight)
{
	rgb_color color;
	color.red = (uint8)(first.red + (second.red - first.red) * weight + 0.5f);
	color.green = (uint8)(first.green + (second.green - first.green) * weight
		+ 0.5f);
	color.blue = (uint8)(first.blue + (second.blue - first.blue) * weight
		+ 0.5f);
	color.alpha = 255;
	return color;
}


ChartColors
CurrentChartColors()
{
	ChartColors colors;
	colors.surface = ui_color(B_DOCUMENT_BACKGROUND_COLOR);
	colors.text = ui_color(B_DOCUMENT_TEXT_COLOR);
	colors.secondaryText = Mix(colors.text, colors.surface, 0.4f);
	colors.grid = Mix(colors.surface, colors.text, 0.09f);
	colors.axis = Mix(colors.surface, colors.text, 0.24f);
	colors.hover = Mix(colors.surface, colors.text, 0.05f);
	colors.border = Mix(colors.surface, colors.text, 0.15f);

	// validated for color blindness and contrast on white and on a dark
	// gray surface (#2b2b2b); the light orange is below 3:1 on white, so
	// the values are also printed and listed in the table
	if (colors.surface.Brightness() >= 128) {
		colors.in = Color(0x25, 0x7d, 0xe0);
		colors.out = Color(0xf4, 0x72, 0x30);
		colors.series[0] = Color(0x25, 0x7d, 0xe0);
		colors.series[1] = Color(0xf4, 0x72, 0x30);
		colors.series[2] = Color(0x00, 0xb8, 0x94);
		colors.series[3] = Color(0xf2, 0xa6, 0x00);
		colors.series[4] = Color(0xee, 0x7f, 0xac);
	} else {
		colors.in = Color(0x33, 0x8c, 0xed);
		colors.out = Color(0xe7, 0x66, 0x24);
		colors.series[0] = Color(0x33, 0x8c, 0xed);
		colors.series[1] = Color(0xe7, 0x66, 0x24);
		colors.series[2] = Color(0x00, 0xa8, 0x88);
		colors.series[3] = Color(0xd2, 0x8e, 0x05);
		colors.series[4] = Color(0xe2, 0x4d, 0x8b);
	}
	return colors;
}


static float
LineHeight(const BFont& font)
{
	font_height height;
	font.GetHeight(&height);
	return ceilf(height.ascent + height.descent + height.leading);
}


static float
Ascent(const BFont& font)
{
	font_height height;
	font.GetHeight(&height);
	return ceilf(height.ascent);
}


// A bar with a rounded data end and a square end on the baseline.
static void
FillBar(BView* view, BRect bar, bool vertical)
{
	float radius = kBarRadius;
	float length = vertical ? bar.Height() : bar.Width();
	float thickness = vertical ? bar.Width() : bar.Height();
	if (radius > length)
		radius = length;
	if (radius > thickness / 2)
		radius = thickness / 2;
	if (radius < 1) {
		view->FillRect(bar);
		return;
	}
	view->FillRoundRect(bar, radius, radius);
	BRect square(bar);
	if (vertical)
		square.top += radius;
	else
		square.right -= radius;
	view->FillRect(square);
}


struct TooltipLine {
	rgb_color	key;
	bool		hasKey;
	BString		value;
	BString		name;
};


// A box near anchor with a title and lines of "value name", the value
// strong; kept inside bounds.
static void
DrawTooltipBox(BView* view, const ChartColors& colors, BRect bounds,
	BRect anchor, const BString& title, const std::vector<TooltipLine>& lines)
{
	BFont plain;
	view->GetFont(&plain);
	BFont bold(plain);
	bold.SetFace(B_BOLD_FACE);
	float lineHeight = LineHeight(plain);
	float keyWidth = roundf(lineHeight * 0.8f);

	float width = plain.StringWidth(title.String());
	for (size_t i = 0; i < lines.size(); i++) {
		float lineWidth = bold.StringWidth(lines[i].value.String());
		if (!lines[i].name.IsEmpty())
			lineWidth += kPadding / 2 + plain.StringWidth(lines[i].name.String());
		if (lines[i].hasKey)
			lineWidth += keyWidth + kPadding / 2;
		if (lineWidth > width)
			width = lineWidth;
	}
	width += 2 * kPadding;
	float height = lineHeight * (1 + lines.size()) + kPadding * 1.5f;

	BRect box(0, 0, width, height);
	box.OffsetTo(anchor.right + kPadding, anchor.top);
	if (box.right > bounds.right - 1)
		box.OffsetTo(anchor.left - kPadding - box.Width(), box.top);
	if (box.left < bounds.left + 1)
		box.OffsetTo(bounds.left + 1, box.top);
	if (box.bottom > bounds.bottom - 1)
		box.OffsetBy(0, bounds.bottom - 1 - box.bottom);
	if (box.top < bounds.top + 1)
		box.OffsetTo(box.left, bounds.top + 1);

	view->SetHighColor(colors.surface);
	view->FillRoundRect(box, 4, 4);
	view->SetHighColor(colors.border);
	view->StrokeRoundRect(box, 4, 4);

	float ascent = Ascent(plain);
	float x = box.left + kPadding;
	float y = box.top + kPadding * 0.75f + ascent;
	view->SetFont(&plain);
	view->SetHighColor(colors.secondaryText);
	view->DrawString(title.String(), BPoint(x, y));
	for (size_t i = 0; i < lines.size(); i++) {
		y += lineHeight;
		float textX = x;
		if (lines[i].hasKey) {
			// a short stroke of the series color, not a box
			float keyY = roundf(y - ascent / 2.5f);
			view->SetHighColor(lines[i].key);
			view->SetPenSize(2);
			view->StrokeLine(BPoint(x, keyY), BPoint(x + keyWidth, keyY));
			view->SetPenSize(1);
			textX += keyWidth + kPadding / 2;
		}
		view->SetFont(&bold);
		view->SetHighColor(colors.text);
		view->DrawString(lines[i].value.String(), BPoint(textX, y));
		textX += bold.StringWidth(lines[i].value.String()) + kPadding / 2;
		view->SetFont(&plain);
		view->SetHighColor(colors.secondaryText);
		view->DrawString(lines[i].name.String(), BPoint(textX, y));
	}
	view->SetFont(&plain);
}


// #pragma mark - InOutChartView


InOutChartView::InOutChartView(const char* name)
	:
	BView(name, B_WILL_DRAW | B_FRAME_EVENTS | B_NAVIGABLE
		| B_FULL_UPDATE_ON_RESIZE),
	fTop(0),
	fStep(0),
	fHover(-1),
	fSelected(-1)
{
	fColors = CurrentChartColors();
}


void
InOutChartView::SetData(const std::vector<InOutPoint>& points,
	const char* currency)
{
	fPoints = points;
	fCurrency = currency;
	fHover = -1;
	if (fSelected >= (int32)fPoints.size())
		fSelected = (int32)fPoints.size() - 1;

	// clean ticks: 1, 2, 2.5 or 5 times a power of ten, about four of them
	double maximum = 0;
	for (size_t i = 0; i < fPoints.size(); i++) {
		if (fPoints[i].in > maximum)
			maximum = fPoints[i].in;
		if (fPoints[i].out > maximum)
			maximum = fPoints[i].out;
	}
	fTop = 0;
	fStep = 0;
	if (maximum > 0) {
		double raw = maximum / 4;
		double power = pow(10, floor(log10(raw)));
		const double kSteps[] = { 1, 2, 2.5, 5, 10 };
		for (size_t i = 0; i < sizeof(kSteps) / sizeof(kSteps[0]); i++) {
			fStep = kSteps[i] * power;
			if (fStep >= raw)
				break;
		}
		if (fStep < 0.01)
			fStep = 0.01;
		fTop = ceil(maximum / fStep - 1e-9) * fStep;
	}
	Invalidate();
}


void
InOutChartView::SetSeriesNames(const char* in, const char* out)
{
	fInName = in;
	fOutName = out;
	Invalidate();
}


void
InOutChartView::SetEmptyText(const char* text)
{
	fEmptyText = text;
	Invalidate();
}


void
InOutChartView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fColors = CurrentChartColors();
	SetViewColor(fColors.surface);
	SetLowColor(fColors.surface);
}


void
InOutChartView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	Invalidate();
}


BSize
InOutChartView::MinSize()
{
	BFont font;
	GetFont(&font);
	float line = LineHeight(font);
	return BSize(line * 20, line * 12);
}


BSize
InOutChartView::PreferredSize()
{
	BFont font;
	GetFont(&font);
	float line = LineHeight(font);
	return BSize(line * 36, line * 16);
}


void
InOutChartView::_FormatTick(double value, BString& text)
{
	uint64 whole = (uint64)floor(value + 1e-9);
	uint32 fraction = (uint32)llround((value - whole) * Amount::kFractionBase);
	if (fraction >= Amount::kFractionBase) {
		whole++;
		fraction = 0;
	}
	Amount amount(fCurrency.String(), whole, fraction);
	text = FormatAmountNumber(amount, fStep < 1 ? 2 : 0);
}


BRect
InOutChartView::_PlotFrame()
{
	BFont font;
	GetFont(&font);
	float line = LineHeight(font);
	BRect bounds = Bounds();

	float labelWidth = 0;
	for (int32 i = 0; fStep > 0 && i * fStep <= fTop + 1e-9; i++) {
		BString tick;
		_FormatTick(i * fStep, tick);
		float width = font.StringWidth(tick.String());
		if (width > labelWidth)
			labelWidth = width;
	}

	BRect plot(bounds);
	plot.top += line * 2;
		// the legend
	plot.left += labelWidth + kPadding * 1.5f;
	plot.right -= kPadding;
	plot.bottom -= line * 2 + kPadding;
		// two lines of labels
	return plot;
}


int32
InOutChartView::_PointAt(BPoint where)
{
	if (fPoints.empty() || fTop <= 0)
		return -1;
	BRect plot = _PlotFrame();
	if (where.x < plot.left || where.x > plot.right || where.y < plot.top
		|| where.y > Bounds().bottom)
		return -1;
	float groupWidth = plot.Width() / fPoints.size();
	int32 index = (int32)((where.x - plot.left) / groupWidth);
	if (index >= (int32)fPoints.size())
		index = fPoints.size() - 1;
	return index;
}


void
InOutChartView::_SetHighlight(int32 index)
{
	if (index == fHover)
		return;
	fHover = index;
	Invalidate();
}


void
InOutChartView::Draw(BRect updateRect)
{
	BRect bounds = Bounds();
	BFont font;
	GetFont(&font);
	float line = LineHeight(font);
	float ascent = Ascent(font);

	SetHighColor(fColors.surface);
	FillRect(bounds);

	if (IsFocus()) {
		SetHighColor(keyboard_navigation_color());
		StrokeRect(bounds);
	}

	if (fPoints.empty() || fTop <= 0) {
		SetHighColor(fColors.secondaryText);
		float width = font.StringWidth(fEmptyText.String());
		DrawString(fEmptyText.String(), BPoint(
			roundf((bounds.Width() - width) / 2),
			roundf(bounds.Height() / 2)));
		return;
	}

	BRect plot = _PlotFrame();
	float groupWidth = plot.Width() / fPoints.size();
	float scale = plot.Height() / fTop;

	// legend: a swatch beside each name, the text in text colors
	float x = plot.left;
	float swatch = roundf(line * 0.7f);
	const BString* names[2] = { &fInName, &fOutName };
	const rgb_color colors[2] = { fColors.in, fColors.out };
	for (int32 i = 0; i < 2; i++) {
		float top = roundf((line - swatch) / 2) + 1;
		BRect box(x, top, x + swatch - 1, top + swatch - 1);
		SetHighColor(colors[i]);
		FillRoundRect(box, 2, 2);
		SetHighColor(fColors.text);
		DrawString(names[i]->String(), BPoint(box.right + kPadding / 2,
			ascent + 1));
		x = box.right + kPadding / 2 + font.StringWidth(names[i]->String())
			+ kPadding * 2;
	}

	// the unit of the axis
	SetHighColor(fColors.secondaryText);
	DrawString(fCurrency.String(), BPoint(
		plot.right - font.StringWidth(fCurrency.String()), ascent + 1));

	// hovered or selected group
	int32 highlight = fHover >= 0 ? fHover : (IsFocus() ? fSelected : -1);
	if (highlight >= 0) {
		BRect band(plot.left + highlight * groupWidth, plot.top,
			plot.left + (highlight + 1) * groupWidth - 1, plot.bottom);
		SetHighColor(fColors.hover);
		FillRect(band);
	}

	// grid and ticks
	for (int32 i = 0; i * fStep <= fTop + 1e-9; i++) {
		float y = roundf(plot.bottom - i * fStep * scale);
		SetHighColor(i == 0 ? fColors.axis : fColors.grid);
		StrokeLine(BPoint(plot.left, y), BPoint(plot.right, y));
		BString tick;
		_FormatTick(i * fStep, tick);
		SetHighColor(fColors.secondaryText);
		DrawString(tick.String(), BPoint(
			plot.left - kPadding - font.StringWidth(tick.String()),
			y + roundf(ascent / 2) - 1));
	}

	// columns: in and out side by side, a gap between them
	float barWidth = floorf((groupWidth * 0.7f - kMarkGap) / 2);
	if (barWidth > kBarMaxWidth)
		barWidth = kBarMaxWidth;
	if (barWidth < 1)
		barWidth = 1;
	for (size_t i = 0; i < fPoints.size(); i++) {
		float center = roundf(plot.left + (i + 0.5f) * groupWidth);
		const double values[2] = { fPoints[i].in, fPoints[i].out };
		for (int32 series = 0; series < 2; series++) {
			if (values[series] <= 0)
				continue;
			float height = values[series] * scale;
			if (height < 1)
				height = 1;
			BRect bar;
			if (series == 0) {
				bar.right = center - kMarkGap / 2 - 1;
				bar.left = bar.right - barWidth + 1;
			} else {
				bar.left = center + kMarkGap / 2;
				bar.right = bar.left + barWidth - 1;
			}
			bar.bottom = plot.bottom - 1;
			bar.top = roundf(plot.bottom - height);
			SetHighColor(colors[series]);
			FillBar(this, bar, true);
		}
	}

	// labels under the columns, skipping some when they do not fit
	float labelWidth = 0;
	for (size_t i = 0; i < fPoints.size(); i++) {
		float width = font.StringWidth(fPoints[i].label.String());
		if (width > labelWidth)
			labelWidth = width;
	}
	int32 every = (int32)ceilf((labelWidth + kPadding) / groupWidth);
	if (every < 1)
		every = 1;
	float labelY = plot.bottom + kPadding / 2 + ascent;
	float contextEnd = -1e9;
	SetHighColor(fColors.secondaryText);
	for (size_t i = 0; i < fPoints.size(); i++) {
		float center = plot.left + (i + 0.5f) * groupWidth;
		if (i % every == 0) {
			float width = font.StringWidth(fPoints[i].label.String());
			DrawString(fPoints[i].label.String(),
				BPoint(roundf(center - width / 2), labelY));
		}
		if (!fPoints[i].context.IsEmpty()) {
			float width = font.StringWidth(fPoints[i].context.String());
			float left = roundf(center - groupWidth / 2 + 1);
			if (left < plot.left)
				left = plot.left;
			if (left > contextEnd + kPadding && left + width <= bounds.right) {
				DrawString(fPoints[i].context.String(),
					BPoint(left, labelY + line));
				contextEnd = left + width;
			}
		}
	}

	if (highlight >= 0)
		_DrawTooltip(plot, highlight);
}


void
InOutChartView::_DrawTooltip(BRect plot, int32 index)
{
	const InOutPoint& point = fPoints[index];
	float groupWidth = plot.Width() / fPoints.size();
	BRect anchor(plot.left + index * groupWidth, plot.top,
		plot.left + (index + 1) * groupWidth, plot.top);

	std::vector<TooltipLine> lines;
	TooltipLine in;
	in.key = fColors.in;
	in.hasKey = true;
	in.value = point.inText;
	in.name = fInName;
	lines.push_back(in);
	TooltipLine out;
	out.key = fColors.out;
	out.hasKey = true;
	out.value = point.outText;
	out.name = fOutName;
	lines.push_back(out);
	DrawTooltipBox(this, fColors, Bounds(), anchor, point.title, lines);
}


void
InOutChartView::MouseDown(BPoint where)
{
	MakeFocus(true);
	int32 index = _PointAt(where);
	if (index >= 0)
		fSelected = index;
	Invalidate();
}


void
InOutChartView::MouseMoved(BPoint where, uint32 transit,
	const BMessage* dragMessage)
{
	if (transit == B_EXITED_VIEW || transit == B_OUTSIDE_VIEW)
		_SetHighlight(-1);
	else
		_SetHighlight(_PointAt(where));
}


void
InOutChartView::KeyDown(const char* bytes, int32 numBytes)
{
	if (numBytes != 1 || fPoints.empty()) {
		BView::KeyDown(bytes, numBytes);
		return;
	}
	int32 count = fPoints.size();
	switch (bytes[0]) {
		case B_LEFT_ARROW:
			fSelected = fSelected <= 0 ? count - 1 : fSelected - 1;
			break;
		case B_RIGHT_ARROW:
			fSelected = fSelected < 0 || fSelected >= count - 1
				? (fSelected < 0 ? count - 1 : 0) : fSelected + 1;
			break;
		case B_HOME:
			fSelected = 0;
			break;
		case B_END:
			fSelected = count - 1;
			break;
		default:
			BView::KeyDown(bytes, numBytes);
			return;
	}
	fHover = -1;
	Invalidate();
}


void
InOutChartView::MakeFocus(bool focus)
{
	BView::MakeFocus(focus);
	if (focus && fSelected < 0 && !fPoints.empty())
		fSelected = fPoints.size() - 1;
	Invalidate();
}


// #pragma mark - CategoryChartView


CategoryChartView::CategoryChartView(const char* name)
	:
	BView(name, B_WILL_DRAW | B_FRAME_EVENTS | B_NAVIGABLE
		| B_FULL_UPDATE_ON_RESIZE),
	fHover(-1),
	fSelected(-1)
{
	fColors = CurrentChartColors();
}


void
CategoryChartView::SetData(const std::vector<CategoryRow>& rows)
{
	fRows = rows;
	fHover = -1;
	if (fSelected >= (int32)fRows.size())
		fSelected = (int32)fRows.size() - 1;
	InvalidateLayout();
	Invalidate();
}


void
CategoryChartView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fColors = CurrentChartColors();
	SetViewColor(fColors.surface);
	SetLowColor(fColors.surface);
}


void
CategoryChartView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	Invalidate();
}


float
CategoryChartView::_RowHeight()
{
	BFont font;
	GetFont(&font);
	return roundf(LineHeight(font) * 1.5f);
}


BSize
CategoryChartView::MinSize()
{
	BFont font;
	GetFont(&font);
	size_t rows = fRows.empty() ? 1 : fRows.size();
	return BSize(LineHeight(font) * 20, rows * _RowHeight() + kPadding);
}


BSize
CategoryChartView::PreferredSize()
{
	BSize size = MinSize();
	BFont font;
	GetFont(&font);
	size.width = LineHeight(font) * 36;
	return size;
}


int32
CategoryChartView::_RowAt(BPoint where)
{
	if (where.y < kPadding / 2)
		return -1;
	int32 index = (int32)((where.y - kPadding / 2) / _RowHeight());
	if (index < 0 || index >= (int32)fRows.size())
		return -1;
	return index;
}


void
CategoryChartView::_SetHighlight(int32 index)
{
	if (index == fHover)
		return;
	fHover = index;
	Invalidate();
}


void
CategoryChartView::Draw(BRect updateRect)
{
	BRect bounds = Bounds();
	BFont font;
	GetFont(&font);
	float line = LineHeight(font);
	float ascent = Ascent(font);
	float rowHeight = _RowHeight();

	SetHighColor(fColors.surface);
	FillRect(bounds);
	if (IsFocus()) {
		SetHighColor(keyboard_navigation_color());
		StrokeRect(bounds);
	}
	if (fRows.empty())
		return;

	float nameWidth = 0;
	float valueWidth = 0;
	double maximum = 0;
	for (size_t i = 0; i < fRows.size(); i++) {
		float width = font.StringWidth(fRows[i].name.String());
		if (width > nameWidth)
			nameWidth = width;
		width = font.StringWidth(fRows[i].valueText.String());
		if (width > valueWidth)
			valueWidth = width;
		if (fRows[i].value > maximum)
			maximum = fRows[i].value;
	}
	if (nameWidth > bounds.Width() * 0.35f)
		nameWidth = roundf(bounds.Width() * 0.35f);

	float barLeft = bounds.left + kPadding + nameWidth + kPadding * 1.5f;
	float barSpace = bounds.right - kPadding - valueWidth - kPadding
		- barLeft;
	if (barSpace < 1)
		barSpace = 1;
	float thickness = roundf(line * 0.8f);
	if (thickness > kBarMaxWidth)
		thickness = kBarMaxWidth;

	int32 highlight = fHover >= 0 ? fHover : (IsFocus() ? fSelected : -1);
	for (size_t i = 0; i < fRows.size(); i++) {
		float top = kPadding / 2 + i * rowHeight;
		if ((int32)i == highlight) {
			SetHighColor(fColors.hover);
			FillRect(BRect(bounds.left + 1, top, bounds.right - 1,
				top + rowHeight - 1));
		}
		float middle = roundf(top + rowHeight / 2);

		BString name(fRows[i].name);
		font.TruncateString(&name, B_TRUNCATE_END, nameWidth);
		SetHighColor(fColors.text);
		DrawString(name.String(), BPoint(bounds.left + kPadding,
			middle + roundf(ascent / 2) - 1));

		float length = maximum > 0 ? fRows[i].value / maximum * barSpace : 0;
		if (length < 1)
			length = 1;
		BRect bar(barLeft, middle - roundf(thickness / 2), barLeft + length,
			middle - roundf(thickness / 2) + thickness - 1);
		SetHighColor(fColors.out);
		FillBar(this, bar, false);

		SetHighColor(fColors.text);
		DrawString(fRows[i].valueText.String(), BPoint(bar.right + kPadding,
			middle + roundf(ascent / 2) - 1));
	}

	// the baseline the bars grow from
	SetHighColor(fColors.axis);
	StrokeLine(BPoint(barLeft, kPadding / 2),
		BPoint(barLeft, kPadding / 2 + fRows.size() * rowHeight - 1));

	if (highlight >= 0) {
		const CategoryRow& row = fRows[highlight];
		float top = kPadding / 2 + highlight * rowHeight;
		float length = maximum > 0 ? row.value / maximum * barSpace : 0;
		float right = barLeft + length + kPadding
			+ font.StringWidth(row.valueText.String());
		BRect anchor(barLeft, top, right, top + rowHeight);
		std::vector<TooltipLine> lines;
		TooltipLine amount;
		amount.hasKey = true;
		amount.key = fColors.out;
		amount.value = row.valueText;
		lines.push_back(amount);
		if (!row.details.IsEmpty()) {
			TooltipLine details;
			details.hasKey = false;
			details.name = row.details;
			lines.push_back(details);
		}
		DrawTooltipBox(this, fColors, bounds, anchor, row.name, lines);
	}
}


void
CategoryChartView::MouseDown(BPoint where)
{
	MakeFocus(true);
	int32 index = _RowAt(where);
	if (index >= 0)
		fSelected = index;
	Invalidate();
}


void
CategoryChartView::MouseMoved(BPoint where, uint32 transit,
	const BMessage* dragMessage)
{
	if (transit == B_EXITED_VIEW || transit == B_OUTSIDE_VIEW)
		_SetHighlight(-1);
	else
		_SetHighlight(_RowAt(where));
}


void
CategoryChartView::KeyDown(const char* bytes, int32 numBytes)
{
	if (numBytes != 1 || fRows.empty()) {
		BView::KeyDown(bytes, numBytes);
		return;
	}
	int32 count = fRows.size();
	switch (bytes[0]) {
		case B_UP_ARROW:
			fSelected = fSelected <= 0 ? 0 : fSelected - 1;
			break;
		case B_DOWN_ARROW:
			fSelected = fSelected >= count - 1 ? count - 1 : fSelected + 1;
			break;
		default:
			BView::KeyDown(bytes, numBytes);
			return;
	}
	fHover = -1;
	Invalidate();
}


void
CategoryChartView::MakeFocus(bool focus)
{
	BView::MakeFocus(focus);
	if (focus && fSelected < 0 && !fRows.empty())
		fSelected = 0;
	Invalidate();
}


// #pragma mark - DonutChartView


static const float kDegrees = 180 / M_PI;


DonutChartView::DonutChartView(const char* name)
	:
	BView(name, B_WILL_DRAW | B_FRAME_EVENTS | B_NAVIGABLE
		| B_FULL_UPDATE_ON_RESIZE),
	fHover(-1),
	fSelected(-1)
{
	fColors = CurrentChartColors();
}


void
DonutChartView::SetData(const std::vector<DonutSlice>& slices,
	const char* title, const char* total)
{
	fSlices = slices;
	fTitle = title;
	fTotalText = total;
	fHover = -1;
	if (fSelected >= (int32)fSlices.size())
		fSelected = (int32)fSlices.size() - 1;
	InvalidateLayout();
	Invalidate();
}


void
DonutChartView::SetEmptyText(const char* text)
{
	fEmptyText = text;
	Invalidate();
}


void
DonutChartView::AttachedToWindow()
{
	BView::AttachedToWindow();
	fColors = CurrentChartColors();
	SetViewColor(fColors.surface);
	SetLowColor(fColors.surface);
}


void
DonutChartView::FrameResized(float width, float height)
{
	BView::FrameResized(width, height);
	Invalidate();
}


BSize
DonutChartView::MinSize()
{
	BFont font;
	GetFont(&font);
	float line = LineHeight(font);
	// the ring, then one legend row per slice (five at most)
	return BSize(line * 14, line * 10 + kPadding * 3 + 5 * line * 1.3f);
}


BSize
DonutChartView::PreferredSize()
{
	BSize size = MinSize();
	BFont font;
	GetFont(&font);
	size.width = LineHeight(font) * 18;
	return size;
}


void
DonutChartView::_Geometry(BPoint& _center, float& _outer, float& _inner)
{
	BFont font;
	GetFont(&font);
	float line = LineHeight(font);
	BRect bounds = Bounds();
	_outer = floorf(line * 5);
	if (_outer > bounds.Width() / 2 - kPadding)
		_outer = floorf(bounds.Width() / 2 - kPadding);
	_inner = floorf(_outer * 0.62f);
	_center = BPoint(roundf(bounds.Width() / 2), kPadding + _outer);
}


double
DonutChartView::_Total() const
{
	double total = 0;
	for (size_t i = 0; i < fSlices.size(); i++)
		total += fSlices[i].value;
	return total;
}


BString
DonutChartView::_Share(size_t index) const
{
	double total = _Total();
	BString share;
	if (total <= 0)
		return share;
	double percent = fSlices[index].value / total * 100;
	if (percent > 0 && percent < 1)
		share = "<1%";
	else
		share << (int32)lround(percent) << "%";
	return share;
}


int32
DonutChartView::_SliceAt(BPoint where)
{
	double total = _Total();
	if (fSlices.empty() || total <= 0)
		return -1;
	BPoint center;
	float outer;
	float inner;
	_Geometry(center, outer, inner);

	float dx = where.x - center.x;
	float dy = where.y - center.y;
	float distance = sqrtf(dx * dx + dy * dy);
	if (distance >= inner - kPadding && distance <= outer + kPadding) {
		// clockwise from the top, as the slices are drawn
		double angle = atan2(-dy, dx) * kDegrees;
		double turn = fmod(90 - angle + 720, 360) / 360;
		double start = 0;
		for (size_t i = 0; i < fSlices.size(); i++) {
			double end = start + fSlices[i].value / total;
			if (turn < end || i == fSlices.size() - 1)
				return i;
			start = end;
		}
	}

	// or its row in the legend
	BFont font;
	GetFont(&font);
	float row = roundf(LineHeight(font) * 1.3f);
	float top = center.y + outer + kPadding * 2;
	if (where.y >= top) {
		int32 index = (int32)((where.y - top) / row);
		if (index < (int32)fSlices.size())
			return index;
	}
	return -1;
}


void
DonutChartView::_SetHighlight(int32 index)
{
	if (index == fHover)
		return;
	fHover = index;
	Invalidate();
}


void
DonutChartView::Draw(BRect updateRect)
{
	BRect bounds = Bounds();
	BFont font;
	GetFont(&font);
	BFont bold(font);
	bold.SetFace(B_BOLD_FACE);
	float line = LineHeight(font);
	float ascent = Ascent(font);

	SetHighColor(fColors.surface);
	FillRect(bounds);
	SetHighColor(IsFocus() ? keyboard_navigation_color() : fColors.border);
	StrokeRect(bounds);

	BPoint center;
	float outer;
	float inner;
	_Geometry(center, outer, inner);
	double total = _Total();
	int32 highlight = fHover >= 0 ? fHover : (IsFocus() ? fSelected : -1);

	if (fSlices.empty() || total <= 0) {
		// an empty ring
		SetHighColor(fColors.grid);
		FillEllipse(center, outer, outer);
		SetHighColor(fColors.surface);
		FillEllipse(center, inner, inner);
		SetHighColor(fColors.secondaryText);
		float width = font.StringWidth(fEmptyText.String());
		DrawString(fEmptyText.String(), BPoint(
			roundf(center.x - width / 2), center.y + outer + kPadding * 2
				+ ascent));
	} else {
		double start = 0;
		for (size_t i = 0; i < fSlices.size(); i++) {
			double share = fSlices[i].value / total;
			// clockwise from the top; Haiku turns counterclockwise
			float from = 90 - (start + share) * 360;
			float span = share * 360;
			float radius = (int32)i == highlight ? outer + 3 : outer;
			SetHighColor(fColors.series[fSlices[i].color % 5]);
			if (fSlices.size() == 1)
				FillEllipse(center, radius, radius);
			else
				FillArc(center, radius, radius, from, span);
			start += share;
		}
		// a surface gap between the slices
		if (fSlices.size() > 1) {
			SetHighColor(fColors.surface);
			SetPenSize(2);
			start = 0;
			for (size_t i = 0; i < fSlices.size(); i++) {
				double angle = (90 - start * 360) / kDegrees;
				StrokeLine(center, BPoint(center.x + (outer + 4) * cos(angle),
					center.y - (outer + 4) * sin(angle)));
				start += fSlices[i].value / total;
			}
			SetPenSize(1);
		}
		SetHighColor(fColors.surface);
		FillEllipse(center, inner, inner);
	}

	// the middle: the total, or the slice under the mouse or the keyboard
	// (there is no room for a tooltip beside the ring); the figure strong,
	// its label and details muted
	BString label(fTitle);
	BString figure(fTotalText);
	BString details;
	if (highlight >= 0 && highlight < (int32)fSlices.size() && total > 0) {
		label = fSlices[highlight].name;
		figure = fSlices[highlight].valueText;
		details = _Share(highlight);
		if (!fSlices[highlight].details.IsEmpty())
			details << " · " << fSlices[highlight].details;
	}
	float room = inner * 2 - kPadding * 2;
	font.TruncateString(&label, B_TRUNCATE_END, room);
	bold.TruncateString(&figure, B_TRUNCATE_END, room);
	font.TruncateString(&details, B_TRUNCATE_END, room);
	float middle = details.IsEmpty() ? center.y : center.y - line / 2;
	SetFont(&bold);
	SetHighColor(fColors.text);
	DrawString(figure.String(), BPoint(roundf(center.x
		- bold.StringWidth(figure.String()) / 2), middle + ascent / 2 + 1));
	SetFont(&font);
	SetHighColor(fColors.secondaryText);
	DrawString(label.String(), BPoint(roundf(center.x
		- font.StringWidth(label.String()) / 2),
		middle - ascent / 2 - kPadding / 2));
	if (!details.IsEmpty()) {
		DrawString(details.String(), BPoint(roundf(center.x
			- font.StringWidth(details.String()) / 2),
			middle + ascent / 2 + 1 + line));
	}

	// the legend: a swatch, the name, the amount and the share
	float row = roundf(line * 1.3f);
	float top = center.y + outer + kPadding * 2;
	float swatch = roundf(line * 0.7f);
	float shareWidth = font.StringWidth("100%");
	float valueWidth = 0;
	for (size_t i = 0; i < fSlices.size(); i++) {
		float w = font.StringWidth(fSlices[i].legendText.String());
		if (w > valueWidth)
			valueWidth = w;
	}
	float left = bounds.left + kPadding;
	float right = bounds.right - kPadding;
	for (size_t i = 0; i < fSlices.size() && total > 0; i++) {
		float y = top + i * row;
		if ((int32)i == highlight) {
			SetHighColor(fColors.hover);
			FillRect(BRect(bounds.left + 1, y, bounds.right - 1,
				y + row - 1));
		}
		float baseline = y + roundf((row + ascent) / 2) - 1;
		BRect box(left, roundf(y + (row - swatch) / 2), left + swatch - 1,
			roundf(y + (row - swatch) / 2) + swatch - 1);
		SetHighColor(fColors.series[fSlices[i].color % 5]);
		FillRoundRect(box, 2, 2);

		SetHighColor(fColors.secondaryText);
		BString share = _Share(i);
		DrawString(share.String(), BPoint(right - font.StringWidth(
			share.String()), baseline));
		SetHighColor(fColors.text);
		float valueRight = right - shareWidth - kPadding;
		DrawString(fSlices[i].legendText.String(), BPoint(valueRight
			- font.StringWidth(fSlices[i].legendText.String()), baseline));
		BString name(fSlices[i].name);
		font.TruncateString(&name, B_TRUNCATE_END,
			valueRight - valueWidth - kPadding - (box.right + kPadding / 2));
		DrawString(name.String(), BPoint(box.right + kPadding / 2, baseline));
	}
}


void
DonutChartView::MouseDown(BPoint where)
{
	MakeFocus(true);
	int32 index = _SliceAt(where);
	if (index >= 0)
		fSelected = index;
	Invalidate();
}


void
DonutChartView::MouseMoved(BPoint where, uint32 transit,
	const BMessage* dragMessage)
{
	if (transit == B_EXITED_VIEW || transit == B_OUTSIDE_VIEW)
		_SetHighlight(-1);
	else
		_SetHighlight(_SliceAt(where));
}


void
DonutChartView::KeyDown(const char* bytes, int32 numBytes)
{
	if (numBytes != 1 || fSlices.empty()) {
		BView::KeyDown(bytes, numBytes);
		return;
	}
	int32 count = fSlices.size();
	switch (bytes[0]) {
		case B_UP_ARROW:
		case B_LEFT_ARROW:
			fSelected = fSelected <= 0 ? count - 1 : fSelected - 1;
			break;
		case B_DOWN_ARROW:
		case B_RIGHT_ARROW:
			fSelected = fSelected >= count - 1 ? 0 : fSelected + 1;
			break;
		default:
			BView::KeyDown(bytes, numBytes);
			return;
	}
	fHover = -1;
	Invalidate();
}


void
DonutChartView::MakeFocus(bool focus)
{
	BView::MakeFocus(focus);
	if (focus && fSelected < 0 && !fSlices.empty())
		fSelected = 0;
	Invalidate();
}

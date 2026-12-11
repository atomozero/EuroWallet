/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SPENDING_CHARTS_H
#define SPENDING_CHARTS_H


#include <String.h>
#include <View.h>

#include <vector>


// The charts of the Spending window. They draw on the document background
// (white in the default theme) with colors checked for contrast and for
// color-blind readers, light or dark steps after the background. Values
// are doubles for the geometry only; the texts come formatted from the
// window. Hovering a mark, or moving to it with the arrow keys once the
// chart has the focus, shows its values.


struct ChartColors {
			rgb_color			surface;
			rgb_color			text;
			rgb_color			secondaryText;
			rgb_color			grid;
			rgb_color			axis;
			rgb_color			hover;
			rgb_color			border;
			rgb_color			in;
			rgb_color			out;
			rgb_color			series[5];
				// categorical, in a fixed order checked for neighbors
				// (around a ring too)
};

ChartColors CurrentChartColors();


struct InOutPoint {
			BString				label;
				// under the columns: "18", "Mar"
			BString				context;
				// a second line where it changes: the month, the year
			BString				title;
				// at the top of the tooltip: "March 2026"
			double				in;
			double				out;
			BString				inText;
			BString				outText;
};


// Money in and money out per period, as pairs of columns on one axis.
class InOutChartView : public BView {
public:
								InOutChartView(const char* name);

			void				SetData(const std::vector<InOutPoint>& points,
									const char* currency);
			void				SetSeriesNames(const char* in, const char* out);
			void				SetEmptyText(const char* text);

	virtual	void				AttachedToWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				FrameResized(float width, float height);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 transit,
									const BMessage* dragMessage);
	virtual	void				KeyDown(const char* bytes, int32 numBytes);
	virtual	void				MakeFocus(bool focus = true);
	virtual	BSize				MinSize();
	virtual	BSize				PreferredSize();

private:
			BRect				_PlotFrame();
			int32				_PointAt(BPoint where);
			void				_SetHighlight(int32 index);
			void				_DrawTooltip(BRect plot, int32 index);
			void				_FormatTick(double value, BString& text);

private:
			std::vector<InOutPoint> fPoints;
			BString				fCurrency;
			BString				fInName;
			BString				fOutName;
			BString				fEmptyText;
			double				fTop;
			double				fStep;
			int32				fHover;
			int32				fSelected;
			ChartColors			fColors;
};


struct CategoryRow {
			BString				name;
			double				value;
			BString				valueText;
			BString				details;
				// in the tooltip, under the amount: "2 payments · 38%"
};


// Where the money went: one bar per destination, largest first.
class CategoryChartView : public BView {
public:
								CategoryChartView(const char* name);

			void				SetData(const std::vector<CategoryRow>& rows);

	virtual	void				AttachedToWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				FrameResized(float width, float height);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 transit,
									const BMessage* dragMessage);
	virtual	void				KeyDown(const char* bytes, int32 numBytes);
	virtual	void				MakeFocus(bool focus = true);
	virtual	BSize				MinSize();
	virtual	BSize				PreferredSize();

private:
			float				_RowHeight();
			int32				_RowAt(BPoint where);
			void				_SetHighlight(int32 index);

private:
			std::vector<CategoryRow> fRows;
			int32				fHover;
			int32				fSelected;
			ChartColors			fColors;
};


struct DonutSlice {
			BString				name;
			double				value;
			BString				valueText;
				// in the middle: "7.00 KUDOS"
			BString				legendText;
				// in the legend, the currency left to the middle: "7.00"
			BString				details;
				// in the middle, after the share: "5 payments"
			int32				color;
				// index in ChartColors::series, fixed by the kind
};


// A whole split into its parts: a ring with the total in the middle and a
// legend with the amounts and shares below.
class DonutChartView : public BView {
public:
								DonutChartView(const char* name);

			void				SetData(const std::vector<DonutSlice>& slices,
									const char* title, const char* total);
			void				SetEmptyText(const char* text);

	virtual	void				AttachedToWindow();
	virtual	void				Draw(BRect updateRect);
	virtual	void				FrameResized(float width, float height);
	virtual	void				MouseDown(BPoint where);
	virtual	void				MouseMoved(BPoint where, uint32 transit,
									const BMessage* dragMessage);
	virtual	void				KeyDown(const char* bytes, int32 numBytes);
	virtual	void				MakeFocus(bool focus = true);
	virtual	BSize				MinSize();
	virtual	BSize				PreferredSize();

private:
			void				_Geometry(BPoint& _center, float& _outer,
									float& _inner);
			int32				_SliceAt(BPoint where);
			double				_Total() const;
			BString				_Share(size_t index) const;
			void				_SetHighlight(int32 index);

private:
			std::vector<DonutSlice> fSlices;
			BString				fTitle;
			BString				fTotalText;
			BString				fEmptyText;
			int32				fHover;
			int32				fSelected;
			ChartColors			fColors;
};


#endif	// SPENDING_CHARTS_H

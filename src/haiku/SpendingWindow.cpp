/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "SpendingWindow.h"

#include <Catalog.h>
#include <ColumnListView.h>
#include <ColumnTypes.h>
#include <DateFormat.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <StringFormat.h>
#include <StringView.h>
#include <TabView.h>

#include <math.h>
#include <time.h>

#include <algorithm>

#include "Formatting.h"
#include "JsonValue.h"
#include "SpendingCharts.h"
#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SpendingWindow"


static const uint32 kMsgPeriod = 'sppd';
static const uint32 kMsgCurrency = 'spcu';

enum {
	kPeriodDays = 0,
		// the last 30 days, day by day
	kPeriodWeeks,
		// the last 13 weeks, week by week
	kPeriodMonths,
		// the last 12 months
	kPeriodAll
		// from the first transaction, month by month (year by year past
		// three years)
};

static const size_t kMaxMerchants = 5;
static const float kHeadingFontScale = 1.15f;
static const float kFigureFontScale = 1.6f;
static const float kTextWidth = 40;
	// in ems

enum {
	kPeriodColumn = 0,
	kInColumn,
	kOutColumn,
	kFeesColumn
};


static double
AmountValue(const Amount& amount)
{
	return amount.Value() + amount.Fraction() / (double)Amount::kFractionBase;
}


static BStringView*
Heading(const char* text)
{
	BStringView* view = new BStringView(NULL, text);
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kHeadingFontScale);
	view->SetFont(&font);
	return view;
}


// A stat tile: a muted label over a large figure.
static BView*
Figure(const char* label, BStringView*& _value)
{
	BStringView* labelView = new BStringView(NULL, label);
	labelView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
	_value = new BStringView(NULL, "–");
	BFont font(be_bold_font);
	font.SetSize(font.Size() * kFigureFontScale);
	_value->SetFont(&font);

	BGroupView* group = new BGroupView(B_VERTICAL, 0);
	BLayoutBuilder::Group<>(group)
		.Add(labelView)
		.Add(_value);
	return group;
}


static BString
MonthName(const struct tm& tm, BDateFormatStyle style)
{
	BString name;
	BDateFormat format;
	if (format.GetMonthName(tm.tm_mon + 1, name, style) != B_OK)
		name << tm.tm_mon + 1;
	return name;
}


SpendingWindow::SpendingWindow()
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Statistics"),
		B_TITLED_WINDOW, B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fPeriod(kPeriodMonths),
	fPeriodChosen(false),
	fLoaded(false)
{
	fPeriodMenu = new BPopUpMenu("period");
	const char* periods[] = {
		B_TRANSLATE("Last 30 days"),
		B_TRANSLATE("Last 3 months"),
		B_TRANSLATE("Last 12 months"),
		B_TRANSLATE("All time")
	};
	for (int32 i = 0; i < 4; i++) {
		BMessage* message = new BMessage(kMsgPeriod);
		message->AddInt32("period", i);
		fPeriodMenu->AddItem(new BMenuItem(periods[i], message));
	}
	fPeriodMenu->ItemAt(fPeriod)->SetMarked(true);
	BMenuField* periodField = new BMenuField("period",
		B_TRANSLATE("Period:"), fPeriodMenu);

	fCurrencyMenu = new BPopUpMenu("currency");
	fCurrencyField = new BMenuField("currency", B_TRANSLATE("Currency:"),
		fCurrencyMenu);

	BView* inFigure = Figure(B_TRANSLATE("Money in"), fInView);
	BView* outFigure = Figure(B_TRANSLATE("Money out"), fOutView);
	BView* feesFigure = Figure(B_TRANSLATE("Fees"), fFeesView);
	fCountView = new BStringView("count", "");
	fCountView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);

	fInOutChart = new InOutChartView("inOut");
	fInOutChart->SetSeriesNames(B_TRANSLATE("Money in"),
		B_TRANSLATE("Money out"));
	fInOutChart->SetEmptyText(B_TRANSLATE("Loading…"));

	fCategoryChart = new CategoryChartView("categories");
	fNoSpendingView = new BStringView("noSpending",
		B_TRANSLATE("No money went out in this period."));
	fNoSpendingView->SetHighUIColor(B_PANEL_TEXT_COLOR, B_LIGHTEN_1_TINT);
	fFeesNote = CreateWrappedText(B_TRANSLATE("The fees on money coming in "
		"are taken before it arrives: they count in the fees above, not in "
		"the money out."), kTextWidth, true);

	BGroupView* overTime = new BGroupView(B_VERTICAL, B_USE_SMALL_SPACING);
	overTime->SetName(B_TRANSLATE("Over time"));
	BLayoutBuilder::Group<>(overTime)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("Money in and out")))
		.Add(fInOutChart);

	fInTypesChart = new DonutChartView("inTypes");
	fInTypesChart->SetEmptyText(B_TRANSLATE("No money came in."));
	fOutTypesChart = new DonutChartView("outTypes");
	fOutTypesChart->SetEmptyText(B_TRANSLATE("No money went out."));
	BGroupView* types = new BGroupView(B_VERTICAL, B_USE_SMALL_SPACING);
	types->SetName(B_TRANSLATE("By type"));
	BLayoutBuilder::Group<>(types)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("Money in and out by type")))
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.Add(fInTypesChart)
			.Add(fOutTypesChart)
		.End();

	BGroupView* destinations = new BGroupView(B_VERTICAL,
		B_USE_SMALL_SPACING);
	destinations->SetName(B_TRANSLATE("Where it went"));
	BLayoutBuilder::Group<>(destinations)
		.SetInsets(B_USE_DEFAULT_SPACING)
		.Add(Heading(B_TRANSLATE("Where the money went")))
		.Add(fCategoryChart)
		.Add(fNoSpendingView)
		.Add(fFeesNote)
		.AddGlue();

	fTable = new BColumnListView(B_TRANSLATE("Table"), B_NAVIGABLE,
		B_FANCY_BORDER, true);
	float em = be_plain_font->Size();
	fTable->AddColumn(new BStringColumn(B_TRANSLATE("Period"), em * 10,
		em * 6, em * 30, B_TRUNCATE_END), kPeriodColumn);
	fTable->AddColumn(new BStringColumn(B_TRANSLATE("Money in"), em * 8.5f,
		em * 5, em * 20, B_TRUNCATE_END, B_ALIGN_RIGHT), kInColumn);
	fTable->AddColumn(new BStringColumn(B_TRANSLATE("Money out"), em * 8.5f,
		em * 5, em * 20, B_TRUNCATE_END, B_ALIGN_RIGHT), kOutColumn);
	fTable->AddColumn(new BStringColumn(B_TRANSLATE("Fees"), em * 8,
		em * 5, em * 20, B_TRUNCATE_END, B_ALIGN_RIGHT), kFeesColumn);
	fTable->SetSortingEnabled(false);

	BTabView* tabs = new BTabView("tabs", B_WIDTH_FROM_LABEL);
	tabs->AddTab(overTime);
	tabs->AddTab(types);
	tabs->AddTab(destinations);
	tabs->AddTab(fTable);
	tabs->SetBorder(B_NO_BORDER);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.AddGroup(B_HORIZONTAL)
			.Add(periodField)
			.Add(fCurrencyField)
			.AddGlue()
		.End()
		.AddGroup(B_HORIZONTAL, B_USE_BIG_SPACING)
			.Add(inFigure)
			.Add(outFigure)
			.Add(feesFigure)
			.AddGlue()
		.End()
		.Add(fCountView)
		.Add(tabs);

	fCurrencyField->Hide();
	fNoSpendingView->Hide();
	fFeesNote->Hide();
	fCategoryChart->Hide();

	ResizeToPreferred();
	CenterOnScreen();
}


void
SpendingWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgSpendingUpdated:
			_SetTransactions(message);
			break;

		case kMsgPeriod:
			fPeriod = message->GetInt32("period", kPeriodMonths);
			fPeriodChosen = true;
			_Update();
			break;

		case kMsgCurrency:
			fCurrency = message->GetString("currency", "");
			if (!fPeriodChosen)
				_ChooseDefaultPeriod();
			_Update();
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
SpendingWindow::_SetTransactions(const BMessage* message)
{
	if (message->GetBool("error", false)) {
		if (!fLoaded) {
			fInOutChart->SetEmptyText(
				B_TRANSLATE("The transactions could not be loaded."));
		}
		// otherwise the last figures stay
		return;
	}

	JsonValue result;
	std::vector<TransactionSummary> transactions;
	if (!JsonValue::Parse(message->GetString("result", "{}"), result)
		|| !ParseTransactions(result, transactions)) {
		return;
	}
	fTransactions = transactions;

	// the currencies of the balances, then those only in the history
	std::vector<std::string> currencies;
	const char* currency;
	for (int32 i = 0; message->FindString("currency", i, &currency) == B_OK;
			i++) {
		if (std::find(currencies.begin(), currencies.end(), currency)
				== currencies.end())
			currencies.push_back(currency);
	}
	for (size_t i = 0; i < fTransactions.size(); i++) {
		const std::string& name = fTransactions[i].amountEffective.Currency();
		if (!name.empty() && FirstSpendingTime(fTransactions, name) != 0
			&& std::find(currencies.begin(), currencies.end(), name)
				== currencies.end())
			currencies.push_back(name);
	}
	fCurrencies = currencies;

	if (std::find(fCurrencies.begin(), fCurrencies.end(), fCurrency)
			== fCurrencies.end()) {
		// the first one money moved in
		fCurrency = fCurrencies.empty() ? "" : fCurrencies[0];
		for (size_t i = 0; i < fCurrencies.size(); i++) {
			if (FirstSpendingTime(fTransactions, fCurrencies[i]) != 0) {
				fCurrency = fCurrencies[i];
				break;
			}
		}
	}
	_UpdateCurrencies();

	if (!fLoaded && !fPeriodChosen)
		_ChooseDefaultPeriod();
	fLoaded = true;
	fInOutChart->SetEmptyText(B_TRANSLATE("No money moved in this period."));
	_Update();
}


void
SpendingWindow::_UpdateCurrencies()
{
	while (fCurrencyMenu->CountItems() > 0)
		delete fCurrencyMenu->RemoveItem((int32)0);
	for (size_t i = 0; i < fCurrencies.size(); i++) {
		BMessage* message = new BMessage(kMsgCurrency);
		message->AddString("currency", fCurrencies[i].c_str());
		BMenuItem* item = new BMenuItem(fCurrencies[i].c_str(), message);
		item->SetMarked(fCurrencies[i] == fCurrency);
		fCurrencyMenu->AddItem(item);
	}
	bool several = fCurrencies.size() > 1;
	if (several && fCurrencyField->IsHidden(fCurrencyField))
		fCurrencyField->Show();
	else if (!several && !fCurrencyField->IsHidden(fCurrencyField))
		fCurrencyField->Hide();
}


void
SpendingWindow::_ChooseDefaultPeriod()
{
	// the shortest period that holds the whole history
	int64 first = FirstSpendingTime(fTransactions, fCurrency);
	int64 now = time(NULL);
	if (first == 0 || now - first < 30 * 86400)
		fPeriod = kPeriodDays;
	else if (now - first < 13 * 7 * 86400)
		fPeriod = kPeriodWeeks;
	else
		fPeriod = kPeriodMonths;
	BMenuItem* item = fPeriodMenu->ItemAt(fPeriod);
	if (item != NULL)
		item->SetMarked(true);
}


void
SpendingWindow::_PeriodBounds(int64& _start, int64& _end,
	SpendingInterval& _interval)
{
	int64 now = time(NULL);
	switch (fPeriod) {
		case kPeriodDays:
			_interval = kSpendingDay;
			_start = SpendingIntervalStart(now - 29 * 86400LL, _interval);
			break;
		case kPeriodWeeks:
			_interval = kSpendingWeek;
			_start = SpendingIntervalStart(now - 12 * 7 * 86400LL, _interval);
			break;
		case kPeriodAll:
		{
			int64 first = FirstSpendingTime(fTransactions, fCurrency);
			if (first == 0 || first > now)
				first = now;
			_interval = now - first > 3 * 366 * 86400LL ? kSpendingYear
				: kSpendingMonth;
			_start = SpendingIntervalStart(first, _interval);
			break;
		}
		case kPeriodMonths:
		default:
		{
			_interval = kSpendingMonth;
			int64 start = SpendingIntervalStart(now, _interval);
			for (int32 i = 0; i < 11; i++)
				start = SpendingIntervalStart(start - 1, _interval);
			_start = start;
			break;
		}
	}
	_end = NextSpendingInterval(SpendingIntervalStart(now, _interval),
		_interval);
}


void
SpendingWindow::_Update()
{
	if (!fLoaded)
		return;

	int64 start;
	int64 end;
	SpendingInterval interval;
	_PeriodBounds(start, end, interval);

	SpendingReport report;
	if (fCurrency.empty() || !BuildSpendingReport(fTransactions, fCurrency,
			start, end, interval, kMaxMerchants, report)) {
		report = SpendingReport();
		report.currency = fCurrency;
	}

	if (fCurrency.empty()) {
		fInView->SetText("–");
		fOutView->SetText("–");
		fFeesView->SetText("–");
	} else {
		fInView->SetText(FormatAmount(report.in));
		fOutView->SetText(FormatAmount(report.out));
		fFeesView->SetText(FormatAmount(report.fees));
	}
	BString count;
	BStringFormat countFormat(B_TRANSLATE("{0, plural, "
		"=0{No transaction in this period} "
		"one{One transaction in this period} "
		"other{# transactions in this period}}"));
	countFormat.Format(count, report.count);
	fCountView->SetText(count);

	// the columns, labelled where the month or the year changes
	std::vector<InOutPoint> points;
	BDateFormat dateFormat;
	int previousMonth = -1;
	int previousYear = -1;
	for (size_t i = 0; i < report.buckets.size(); i++) {
		const SpendingBucket& bucket = report.buckets[i];
		time_t seconds = (time_t)bucket.start;
		struct tm tm;
		localtime_r(&seconds, &tm);

		InOutPoint point;
		switch (interval) {
			case kSpendingDay:
			case kSpendingWeek:
			{
				point.label << tm.tm_mday;
				if (tm.tm_mon != previousMonth)
					point.context = MonthName(tm, B_LONG_DATE_FORMAT);
				BString date;
				dateFormat.Format(date, seconds, B_LONG_DATE_FORMAT);
				if (interval == kSpendingDay)
					point.title = date;
				else {
					point.title = B_TRANSLATE("Week of %date%");
					point.title.ReplaceFirst("%date%", date);
				}
				break;
			}
			case kSpendingMonth:
				point.label = MonthName(tm, B_LONG_DATE_FORMAT);
				if (tm.tm_year != previousYear)
					point.context << tm.tm_year + 1900;
				point.title = MonthName(tm, B_FULL_DATE_FORMAT);
				point.title << " " << tm.tm_year + 1900;
				break;
			case kSpendingYear:
				point.label << tm.tm_year + 1900;
				point.title = point.label;
				break;
		}
		previousMonth = tm.tm_mon;
		previousYear = tm.tm_year;

		point.in = AmountValue(bucket.in);
		point.out = AmountValue(bucket.out);
		point.inText = FormatAmount(bucket.in);
		point.outText = FormatAmount(bucket.out);
		points.push_back(point);
	}
	fInOutChart->SetData(report.in.IsZero() && report.out.IsZero()
		? std::vector<InOutPoint>() : points, fCurrency.c_str());

	std::vector<CategoryRow> rows;
	Amount outFees = Amount::Zero(fCurrency);
	for (size_t i = 0; i < report.categories.size(); i++) {
		const SpendingCategory& category = report.categories[i];
		if (category.kind == kSpendingFees)
			outFees = category.amount;
		CategoryRow row;
		row.name = _CategoryName(category);
		row.value = AmountValue(category.amount);
		row.valueText = FormatAmount(category.amount);
		row.details = _CategoryDetails(category, report);
		rows.push_back(row);
	}
	fCategoryChart->SetData(rows);
	bool spent = !rows.empty();
	if (spent && fCategoryChart->IsHidden(fCategoryChart))
		fCategoryChart->Show();
	else if (!spent && !fCategoryChart->IsHidden(fCategoryChart))
		fCategoryChart->Hide();
	if (!spent && fNoSpendingView->IsHidden(fNoSpendingView))
		fNoSpendingView->Show();
	else if (spent && !fNoSpendingView->IsHidden(fNoSpendingView))
		fNoSpendingView->Hide();
	// the fees tile counts more than the fees bar
	bool feesDiffer = !fCurrency.empty()
		&& Amount::Compare(report.fees, outFees) != 0;
	if (feesDiffer && fFeesNote->IsHidden(fFeesNote))
		fFeesNote->Show();
	else if (!feesDiffer && !fFeesNote->IsHidden(fFeesNote))
		fFeesNote->Hide();

	_FillTypes(fInTypesChart, report.inTypes, B_TRANSLATE("Money in"),
		report.in);
	_FillTypes(fOutTypesChart, report.outTypes, B_TRANSLATE("Money out"),
		report.out);
	_FillTable(report);
}


void
SpendingWindow::_FillTypes(DonutChartView* chart,
	const std::vector<SpendingCategory>& types, const char* title,
	const Amount& total)
{
	std::vector<DonutSlice> slices;
	for (size_t i = 0; i < types.size(); i++) {
		const SpendingCategory& type = types[i];
		DonutSlice slice;
		slice.name = _CategoryName(type);
		slice.value = AmountValue(type.amount);
		slice.valueText = FormatAmount(type.amount);
		slice.legendText = FormatAmountNumber(type.amount);
		if (type.kind == kSpendingPayments) {
			BStringFormat format(B_TRANSLATE("{0, plural, one{# payment} "
				"other{# payments}}"));
			format.Format(slice.details, type.count);
		} else if (type.count > 0) {
			BStringFormat format(B_TRANSLATE("{0, plural, one{# transaction} "
				"other{# transactions}}"));
			format.Format(slice.details, type.count);
		}
		// each kind keeps its color, whatever else is there
		switch (type.kind) {
			case kSpendingPayments:
			case kSpendingWithdrawn:
				slice.color = 0;
				break;
			case kSpendingPeople:
			case kSpendingReceived:
				slice.color = 1;
				break;
			case kSpendingBank:
			case kSpendingRefunds:
				slice.color = 2;
				break;
			case kSpendingFees:
			case kSpendingRecouped:
				slice.color = 3;
				break;
			default:
				slice.color = 4;
				break;
		}
		slices.push_back(slice);
	}
	chart->SetData(slices, title, fCurrency.empty() ? "–"
		: FormatAmount(total).String());
}


void
SpendingWindow::_FillTable(const SpendingReport& report)
{
	fTable->Clear();
	for (size_t i = 0; i < report.buckets.size(); i++) {
		const SpendingBucket& bucket = report.buckets[i];
		time_t seconds = (time_t)bucket.start;
		struct tm tm;
		localtime_r(&seconds, &tm);
		BString period;
		switch (report.interval) {
			case kSpendingDay:
			case kSpendingWeek:
			{
				BDateFormat format;
				format.Format(period, seconds, B_MEDIUM_DATE_FORMAT);
				if (report.interval == kSpendingWeek) {
					BString week(B_TRANSLATE("Week of %date%"));
					week.ReplaceFirst("%date%", period);
					period = week;
				}
				break;
			}
			case kSpendingMonth:
				period = MonthName(tm, B_FULL_DATE_FORMAT);
				period << " " << tm.tm_year + 1900;
				break;
			case kSpendingYear:
				period << tm.tm_year + 1900;
				break;
		}

		BRow* row = new BRow();
		row->SetField(new BStringField(period), kPeriodColumn);
		row->SetField(new BStringField(FormatAmount(bucket.in)), kInColumn);
		row->SetField(new BStringField(FormatAmount(bucket.out)), kOutColumn);
		row->SetField(new BStringField(FormatAmount(bucket.fees)),
			kFeesColumn);
		fTable->AddRow(row);
	}
}


BString
SpendingWindow::_CategoryName(const SpendingCategory& category)
{
	switch (category.kind) {
		case kSpendingMerchant:
			return BString(category.name.c_str());
		case kSpendingOtherMerchants:
			return B_TRANSLATE("Other shops");
		case kSpendingPeople:
			return B_TRANSLATE("Sent to people");
		case kSpendingBank:
			return B_TRANSLATE("Transfers to bank accounts");
		case kSpendingFees:
			return B_TRANSLATE("Fees");
		case kSpendingLost:
			return B_TRANSLATE("Coins that expired");
		case kSpendingPayments:
			return B_TRANSLATE("Payments");
		case kSpendingWithdrawn:
			return B_TRANSLATE("Withdrawals");
		case kSpendingReceived:
			return B_TRANSLATE("Money received");
		case kSpendingRefunds:
			return B_TRANSLATE("Refunds");
		case kSpendingRecouped:
			return B_TRANSLATE("Coins paid back");
	}
	return BString();
}


BString
SpendingWindow::_CategoryDetails(const SpendingCategory& category,
	const SpendingReport& report)
{
	BString details;
	if (category.kind == kSpendingMerchant
		|| category.kind == kSpendingOtherMerchants) {
		BStringFormat format(B_TRANSLATE("{0, plural, one{# payment} "
			"other{# payments}}"));
		format.Format(details, category.count);
	} else if (category.count > 0) {
		BStringFormat format(B_TRANSLATE("{0, plural, one{# transaction} "
			"other{# transactions}}"));
		format.Format(details, category.count);
	}

	double out = AmountValue(report.out);
	if (out > 0) {
		double share = AmountValue(category.amount) / out * 100;
		BString percent;
		if (share < 1)
			percent = B_TRANSLATE("less than 1% of the money out");
		else {
			percent = B_TRANSLATE("%percent%% of the money out");
			BString number;
			number << (int32)lround(share);
			percent.ReplaceFirst("%percent%", number);
		}
		if (!details.IsEmpty())
			details << " · ";
		details << percent;
	}
	return details;
}

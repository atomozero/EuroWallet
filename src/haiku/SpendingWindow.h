/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SPENDING_WINDOW_H
#define SPENDING_WINDOW_H


#include <Window.h>

#include <string>
#include <vector>

#include "Spending.h"
#include "WalletModels.h"


class BColumnListView;
class BMenuField;
class BPopUpMenu;
class BStringView;
class CategoryChartView;
class DonutChartView;
class InOutChartView;


// Statistics: how much money came in and went out over a period, and
// where it went, for one currency. The application fills it with
// kMsgSpendingUpdated, the whole history each time.
class SpendingWindow : public BWindow {
public:
								SpendingWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_SetTransactions(const BMessage* message);
			void				_UpdateCurrencies();
			void				_ChooseDefaultPeriod();
			void				_Update();
			void				_PeriodBounds(int64& _start, int64& _end,
									SpendingInterval& _interval);
			void				_FillTable(const SpendingReport& report);
			void				_FillTypes(DonutChartView* chart,
									const std::vector<SpendingCategory>& types,
									const char* title, const Amount& total);
			BString				_CategoryName(
									const SpendingCategory& category);
			BString				_CategoryDetails(
									const SpendingCategory& category,
									const SpendingReport& report);

private:
			std::vector<TransactionSummary> fTransactions;
			std::vector<std::string> fCurrencies;
			std::string			fCurrency;
			int32				fPeriod;
			bool				fPeriodChosen;
			bool				fLoaded;

			BPopUpMenu*			fPeriodMenu;
			BPopUpMenu*			fCurrencyMenu;
			BMenuField*			fCurrencyField;
			BStringView*		fInView;
			BStringView*		fOutView;
			BStringView*		fFeesView;
			BStringView*		fCountView;
			InOutChartView*		fInOutChart;
			CategoryChartView*	fCategoryChart;
			DonutChartView*		fInTypesChart;
			DonutChartView*		fOutTypesChart;
			BStringView*		fNoSpendingView;
			BView*				fFeesNote;
			BColumnListView*	fTable;
};


#endif	// SPENDING_WINDOW_H

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef DETAILS_VIEW_H
#define DETAILS_VIEW_H


#include <View.h>


class BGridLayout;


// Two columns of "label  value" rows, as in a bank statement: labels in a
// muted color on the left, values on the right; the total row is bold.
class DetailsView : public BView {
public:
								DetailsView(const char* name);

			void				AddRow(const char* label, const char* value);
			void				AddSeparator();
			void				AddTotalRow(const char* label,
									const char* value);

private:
			void				_AddRow(const char* label, const char* value,
									bool total);

private:
			BGridLayout*		fLayout;
			int32				fRows;
};


#endif	// DETAILS_VIEW_H

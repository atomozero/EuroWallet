/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "QrCodeView.h"

#include <math.h>

#include <algorithm>
#include <stdexcept>

#include "qrcodegen.hpp"


static const int32 kQuietZone = 4;
	// modules of white around the code, as the standard asks
static const rgb_color kDark = { 0, 0, 0, 255 };
static const rgb_color kLight = { 255, 255, 255, 255 };


QrCodeView::QrCodeView(const char* name, const char* text)
	:
	BView(name, B_WILL_DRAW),
	fSize(0),
	fModuleSize(1)
{
	try {
		qrcodegen::QrCode code = qrcodegen::QrCode::encodeText(text,
			qrcodegen::QrCode::Ecc::MEDIUM);
		fSize = code.getSize();
		fModules.resize(fSize * fSize);
		for (int32 y = 0; y < fSize; y++) {
			for (int32 x = 0; x < fSize; x++)
				fModules[y * fSize + x] = code.getModule(x, y);
		}
	} catch (const std::exception&) {
		// too long for a QR code: the view stays empty
		fSize = 0;
	}

	// big enough for a phone camera at arm's length, scaled with the font
	fModuleSize = std::max(3.0f, roundf(be_plain_font->Size() / 3));
	SetViewColor(B_TRANSPARENT_COLOR);
}


void
QrCodeView::Draw(BRect updateRect)
{
	BRect bounds = Bounds();
	SetHighColor(kLight);
	FillRect(bounds);
	if (fSize == 0)
		return;

	float extent = _Extent();
	BPoint origin(floorf((bounds.Width() + 1 - extent) / 2)
			+ kQuietZone * fModuleSize,
		floorf((bounds.Height() + 1 - extent) / 2) + kQuietZone * fModuleSize);
	SetHighColor(kDark);
	for (int32 y = 0; y < fSize; y++) {
		for (int32 x = 0; x < fSize; x++) {
			if (!fModules[y * fSize + x])
				continue;
			BRect module(origin.x + x * fModuleSize,
				origin.y + y * fModuleSize,
				origin.x + (x + 1) * fModuleSize - 1,
				origin.y + (y + 1) * fModuleSize - 1);
			FillRect(module);
		}
	}
}


BSize
QrCodeView::MinSize()
{
	float extent = _Extent();
	return BSize(extent - 1, extent - 1);
}


BSize
QrCodeView::MaxSize()
{
	return MinSize();
}


BSize
QrCodeView::PreferredSize()
{
	return MinSize();
}


float
QrCodeView::_Extent() const
{
	if (fSize == 0)
		return 0;
	return (fSize + 2 * kQuietZone) * fModuleSize;
}

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef QR_CODE_VIEW_H
#define QR_CODE_VIEW_H


#include <View.h>

#include <vector>


// Draws text as a QR code, so that a phone wallet can scan a Taler link
// off the screen. Always dark on white, with the quiet zone around it
// that scanners need, whatever the system colors are.
class QrCodeView : public BView {
public:
								QrCodeView(const char* name, const char* text);

			bool				IsValid() const { return fSize > 0; }

	virtual	void				Draw(BRect updateRect);
	virtual	BSize				MinSize();
	virtual	BSize				MaxSize();
	virtual	BSize				PreferredSize();

private:
			float				_Extent() const;

private:
			int32				fSize;
				// modules per side, 0 if the text did not fit
			std::vector<bool>	fModules;
			float				fModuleSize;
};


#endif	// QR_CODE_VIEW_H

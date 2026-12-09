/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef CONNECTION_VIEW_H
#define CONNECTION_VIEW_H


#include <String.h>
#include <View.h>


enum connection_state {
	kConnecting = 0,
	kConnected,
	kDisconnected
};


// A colored dot and a short text telling whether the figures shown come
// from a live wallet service.
class ConnectionView : public BView {
public:
								ConnectionView(const char* name);

			void				SetState(connection_state state,
									const char* text);
			connection_state	State() const { return fState; }

	virtual	void				Draw(BRect updateRect);
	virtual	BSize				MinSize();
	virtual	BSize				PreferredSize();

private:
			float				_DotSize() const;

private:
			connection_state	fState;
			BString				fText;
};


#endif	// CONNECTION_VIEW_H

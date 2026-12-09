/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WRAPPED_TEXT_H
#define WRAPPED_TEXT_H


class BView;


// A paragraph as one string view per line, wrapped at widthEms times the
// plain font size. Unlike a BTextView it reports its real height to the
// layout before the window is shown. small: smaller, muted text for notes.
BView* CreateWrappedText(const char* text, float widthEms, bool small);


#endif	// WRAPPED_TEXT_H

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef TEXT_CLIPBOARD_H
#define TEXT_CLIPBOARD_H


#include <SupportDefs.h>


// Replaces the system clipboard with plain text.
status_t CopyTextToClipboard(const char* text);


#endif	// TEXT_CLIPBOARD_H

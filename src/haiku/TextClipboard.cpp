/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "TextClipboard.h"

#include <string.h>

#include <AutoLocker.h>
#include <Clipboard.h>
#include <Message.h>


status_t
CopyTextToClipboard(const char* text)
{
	AutoLocker<BClipboard> locker(be_clipboard);
	if (!locker.IsLocked())
		return B_ERROR;

	be_clipboard->Clear();
	BMessage* clip = be_clipboard->Data();
	status_t status = clip->AddData("text/plain", B_MIME_TYPE, text,
		strlen(text));
	if (status == B_OK)
		status = be_clipboard->Commit();
	return status;
}

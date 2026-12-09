/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef RESULT_FORWARDER_H
#define RESULT_FORWARDER_H


#include <Message.h>
#include <Messenger.h>

#include "WalletClient.h"


// WalletClient calls its handlers on the transport thread. These helpers
// turn every callback into a BMessage posted to a looper, so all wallet
// state is handled on the looper thread and never touches views directly.
//
// The posted kMsgWalletResult message is a copy of "context" plus:
//	"ok"		bool
//	"result"	string, JSON of the result (when ok)
//	"code"		int64, Taler error code or kTransportErrorCode
//	"hint"		string, error description
WalletClient::ResultHandler ForwardResult(const BMessenger& target,
	const BMessage& context);

WalletClient::NotificationHandler ForwardNotifications(const BMessenger& target);
WalletClient::ClosedHandler ForwardClosed(const BMessenger& target);


#endif	// RESULT_FORWARDER_H

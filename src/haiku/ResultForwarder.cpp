/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "ResultForwarder.h"

#include "WalletMessages.h"


// Bounded, so that a stuck looper can never block the transport thread
// (and with it WalletClient::Disconnect()) forever.
static const bigtime_t kDeliveryTimeout = 5000000;


static void
Deliver(const BMessenger& target, BMessage& message)
{
	target.SendMessage(&message, static_cast<BHandler*>(NULL), kDeliveryTimeout);
}


WalletClient::ResultHandler
ForwardResult(const BMessenger& target, const BMessage& context)
{
	return [target, context](const WalletResult& result) {
		BMessage message(context);
		message.what = kMsgWalletResult;
		message.AddBool("ok", result.ok);
		if (result.ok)
			message.AddString("result", result.result.Serialize().c_str());
		else {
			message.AddInt64("code", result.errorCode);
			message.AddString("hint", result.errorHint.c_str());
		}
		Deliver(target, message);
	};
}


WalletClient::NotificationHandler
ForwardNotifications(const BMessenger& target)
{
	return [target](const JsonValue& payload) {
		BMessage message(kMsgWalletNotification);
		message.AddString("type", payload.Get("type").AsString().c_str());
		Deliver(target, message);
	};
}


WalletClient::ClosedHandler
ForwardClosed(const BMessenger& target)
{
	return [target](const std::string& reason) {
		BMessage message(kMsgWalletClosed);
		message.AddString("reason", reason.c_str());
		Deliver(target, message);
	};
}

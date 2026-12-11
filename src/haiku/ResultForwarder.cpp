/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "ResultForwarder.h"

#include "Notifications.h"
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
			// a failed import that kept the wallet's old contents
			if (result.error.Get("sourceDatabaseRetained").AsBool(false))
				message.AddBool("sourceDatabaseRetained", true);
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
		message.AddInt32("refresh", NotificationRefresh(payload));
		FinishedTransaction finished;
		if (ParseFinishedTransaction(payload, finished)) {
			message.AddString("finishedId", finished.transactionId.c_str());
			message.AddString("finishedType", finished.type.c_str());
			message.AddString("finishedState", finished.state.c_str());
		}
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

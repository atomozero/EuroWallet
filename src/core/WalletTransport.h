/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WALLET_TRANSPORT_H
#define WALLET_TRANSPORT_H


#include <string>


// A transport moves JSON envelopes between the application and one
// wallet-core instance. Implementations:
//	- SocketTransport: "taler-wallet-cli advanced serve" over a Unix socket.
//	- EmbeddedTransport: libtalerwalletcore (quickjs-tart) in-process, built
//	  only with EW_WITH_EMBEDDED.
// A future digital euro backend would be another implementation.
//
// Threading: sink callbacks run on a transport-owned thread, never on the
// caller's thread. User interface code must forward them (BMessenger).
class TransportSink {
public:
	virtual						~TransportSink() {}

	virtual	void				TransportMessage(const std::string& json) = 0;
			// The connection ended on its own (the other side closed it, an
			// error); not called after Stop().
	virtual	void				TransportClosed(const std::string& reason) = 0;
};


class WalletTransport {
public:
	virtual						~WalletTransport() {}

			// Returns false and fills _error if no connection is possible.
	virtual	bool				Start(TransportSink* sink, std::string& _error) = 0;
			// Queues one JSON request envelope; thread-safe.
	virtual	bool				Send(const std::string& json) = 0;
			// After it returns no sink callback runs any more. Must not be
			// called from inside a sink callback.
	virtual	void				Stop() = 0;
};


#endif	// WALLET_TRANSPORT_H

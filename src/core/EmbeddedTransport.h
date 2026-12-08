/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef EMBEDDED_TRANSPORT_H
#define EMBEDDED_TRANSPORT_H


#ifdef EW_WITH_EMBEDDED

#include <pthread.h>

#include "WalletTransport.h"


struct TALER_WALLET_Instance;


// Runs wallet-core in-process through libtalerwalletcore (quickjs-tart).
// License: libtalerwalletcore is AGPL-3.0-or-later, so a binary that links
// it must be distributed under compatible terms.
class EmbeddedTransport : public WalletTransport {
public:
								EmbeddedTransport();
	virtual						~EmbeddedTransport();

	virtual	bool				Start(TransportSink* sink, std::string& _error);
	virtual	bool				Send(const std::string& json);
	virtual	void				Stop();

private:
	static	void				_MessageHook(void* cookie, const char* message);

private:
			TALER_WALLET_Instance* fInstance;
			TransportSink*		fSink;

			pthread_mutex_t		fLock;
			pthread_cond_t		fCondition;
			bool				fStopping;
			bool				fShutdownAcknowledged;
};

#endif	// EW_WITH_EMBEDDED


#endif	// EMBEDDED_TRANSPORT_H

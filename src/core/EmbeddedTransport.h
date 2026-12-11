/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef EMBEDDED_TRANSPORT_H
#define EMBEDDED_TRANSPORT_H


#ifdef EW_WITH_EMBEDDED

#include <pthread.h>

#include <string>
#include <utility>
#include <vector>

#include "WalletTransport.h"


struct TALER_WALLET_Instance;


// Runs wallet-core in-process through libtalerwalletcore (quickjs-tart),
// keeping the coins in the SQLite database at databasePath: the default
// one of taler-wallet-cli is ~/.talerwalletdb.sqlite3. No other
// wallet-core may use that database at the same time.
// This source file is MIT like the rest of SkeiWallet. libtalerwalletcore
// is AGPL-3.0-or-later and is not part of this repository: a binary built
// with EW_WITH_EMBEDDED links it and must be distributed under the AGPL.
class EmbeddedTransport : public WalletTransport {
public:
								EmbeddedTransport(
									const std::string& databasePath);
	virtual						~EmbeddedTransport();

	virtual	bool				Start(TransportSink* sink, std::string& _error);
	virtual	bool				Send(const std::string& json);
	virtual	void				Stop();

private:
	static	void				_MessageHook(void* cookie, const char* message);

private:
			std::string			fDatabasePath;
			TALER_WALLET_Instance* fInstance;
			TransportSink*		fSink;

			pthread_mutex_t		fLock;
			pthread_cond_t		fCondition;
			bool				fStopping;
			bool				fShutdownAcknowledged;

			// wallet-core answers nothing before "init": if it fails, the
			// requests sent meanwhile are failed here instead
			enum {
				kInitWaiting,
				kInitDone,
				kInitFailed
			}					fInitState;
			std::vector<std::pair<std::string, std::string> >
								fWaiting;	// id, operation
};

#endif	// EW_WITH_EMBEDDED


#endif	// EMBEDDED_TRANSPORT_H

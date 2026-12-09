/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SOCKET_TRANSPORT_H
#define SOCKET_TRANSPORT_H


#include <pthread.h>

#include <string>
#include <vector>

#include "WalletTransport.h"


class SocketTransport : public WalletTransport {
public:
								SocketTransport(const std::string& socketPath);
	virtual						~SocketTransport();

	virtual	bool				Start(TransportSink* sink, std::string& _error);
	virtual	bool				Send(const std::string& json);
	virtual	void				Stop();

			// "$HOME/.wallet-core.sock", the taler-wallet-cli default.
	static	std::string			DefaultSocketPath();

private:
	static	void*				_ReaderThread(void* cookie);
			void				_ReaderLoop();
			bool				_WriteAll(const std::string& data);

private:
			std::string			fPath;
			int					fSocket;
			TransportSink*		fSink;
			pthread_t			fReader;
			bool				fReaderRunning;

			// guards the fields below and all writes to fSocket
			pthread_mutex_t		fLock;
			bool				fHelloDone;
			bool				fClosed;
			std::vector<std::string> fPendingBeforeHello;
};


#endif	// SOCKET_TRANSPORT_H

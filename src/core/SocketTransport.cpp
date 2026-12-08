/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "SocketTransport.h"

// POSIX API headers
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include "PosixLocker.h"
#include "WalletSocketCodec.h"


#ifndef MSG_NOSIGNAL
#	define MSG_NOSIGNAL 0
#endif


static const size_t kReadBufferSize = 16384;


SocketTransport::SocketTransport(const std::string& socketPath)
	:
	fPath(socketPath),
	fSocket(-1),
	fSink(NULL),
	fReaderRunning(false),
	fHelloDone(false),
	fClosed(false)
{
	pthread_mutex_init(&fLock, NULL);
}


SocketTransport::~SocketTransport()
{
	Stop();
	pthread_mutex_destroy(&fLock);
}


/*static*/ std::string
SocketTransport::DefaultSocketPath()
{
	const char* home = getenv("HOME");
	if (home == NULL)
		home = ".";
	return std::string(home) + "/.wallet-core.sock";
}


bool
SocketTransport::Start(TransportSink* sink, std::string& _error)
{
	sockaddr_un address;
	memset(&address, 0, sizeof(address));
	address.sun_family = AF_UNIX;
	if (fPath.size() >= sizeof(address.sun_path)) {
		_error = "socket path too long";
		return false;
	}
	strncpy(address.sun_path, fPath.c_str(), sizeof(address.sun_path) - 1);

	int socketFD = socket(AF_UNIX, SOCK_STREAM, 0);
	if (socketFD < 0) {
		_error = std::string("socket(): ") + strerror(errno);
		return false;
	}
	if (connect(socketFD, reinterpret_cast<sockaddr*>(&address),
			sizeof(address)) != 0) {
		_error = "connect(" + fPath + "): " + strerror(errno);
		close(socketFD);
		return false;
	}

	fSocket = socketFD;
	fSink = sink;
	if (pthread_create(&fReader, NULL, &_ReaderThread, this) != 0) {
		_error = "could not create the reader thread";
		close(fSocket);
		fSocket = -1;
		return false;
	}
	fReaderRunning = true;
	return true;
}


bool
SocketTransport::_WriteAll(const std::string& data)
{
	// the caller holds fLock
	size_t written = 0;
	while (written < data.size()) {
		ssize_t bytes = send(fSocket, data.data() + written,
			data.size() - written, MSG_NOSIGNAL);
		if (bytes < 0) {
			if (errno == EINTR)
				continue;
			return false;
		}
		written += static_cast<size_t>(bytes);
	}
	return true;
}


bool
SocketTransport::Send(const std::string& json)
{
	PosixLocker locker(&fLock);
	if (fClosed || fSocket < 0)
		return false;

	// requests made before the handshake are flushed once it is done
	if (!fHelloDone) {
		fPendingBeforeHello.push_back(json);
		return true;
	}
	return _WriteAll(WalletSocketCodec::EncodeRequest(json));
}


/*static*/ void*
SocketTransport::_ReaderThread(void* cookie)
{
	static_cast<SocketTransport*>(cookie)->_ReaderLoop();
	return NULL;
}


void
SocketTransport::_ReaderLoop()
{
	WalletSocketCodec codec;
	std::vector<WalletSocketCodec::Event> events;
	char buffer[kReadBufferSize];
	std::string reason = "connection closed by wallet-core";
	bool failed = false;

	while (!failed) {
		ssize_t bytes = recv(fSocket, buffer, sizeof(buffer), 0);
		if (bytes < 0 && errno == EINTR)
			continue;
		if (bytes < 0) {
			reason = std::string("recv(): ") + strerror(errno);
			break;
		}
		if (bytes == 0)
			break;

		events.clear();
		codec.Feed(buffer, static_cast<size_t>(bytes), events);

		for (size_t i = 0; i < events.size() && !failed; i++) {
			const WalletSocketCodec::Event& event = events[i];
			switch (event.type) {
				case WalletSocketCodec::kServerHello:
				{
					PosixLocker locker(&fLock);
					bool ok = _WriteAll(WalletSocketCodec::ClientHello());
					for (size_t j = 0; ok && j < fPendingBeforeHello.size(); j++) {
						ok = _WriteAll(
							WalletSocketCodec::EncodeRequest(fPendingBeforeHello[j]));
					}
					fPendingBeforeHello.clear();
					fHelloDone = true;
					if (!ok) {
						reason = "write failed during the handshake";
						failed = true;
					}
					break;
				}
				case WalletSocketCodec::kMessage:
					fSink->TransportMessage(event.payload);
					break;
				case WalletSocketCodec::kProtocolError:
					reason = "protocol error: " + event.payload;
					failed = true;
					break;
			}
		}
	}

	// Stop() sets fClosed first: a deliberate close is not reported, the
	// owner knows about it (and WalletClient::Disconnect() fails what is
	// pending).
	bool deliberate;
	{
		PosixLocker locker(&fLock);
		deliberate = fClosed;
		fClosed = true;
	}
	if (!deliberate)
		fSink->TransportClosed(reason);
}


void
SocketTransport::Stop()
{
	{
		PosixLocker locker(&fLock);
		if (fSocket < 0)
			return;
		fClosed = true;
		// wakes up the blocking recv() in the reader thread
		shutdown(fSocket, SHUT_RDWR);
	}

	if (fReaderRunning) {
		pthread_join(fReader, NULL);
		fReaderRunning = false;
	}
	close(fSocket);
	fSocket = -1;
}

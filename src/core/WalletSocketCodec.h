/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WALLET_SOCKET_CODEC_H
#define WALLET_SOCKET_CODEC_H


#include <string>
#include <vector>


// Framing of the wallet-core API on the Unix-domain socket served by
// "taler-wallet-cli advanced serve" (docs.taler.net, wallet-core API):
//
//	server> %hello-from-server
//	client> %hello-from-client
//	client> %request
//	client> {"operation":"getBalances","id":"req-1","args":{}}
//	client> %end
//	server> %message
//	server> {"type":"response", ...}	(may span several lines)
//	server> %end
//
// A protocol error arrives as "%error: <text>" and the server then closes
// the connection. The codec does no I/O, so it can be unit tested.
class WalletSocketCodec {
public:
	enum EventType {
		kServerHello,
			// answer with ClientHello()
		kMessage,
			// payload holds one complete JSON message
		kProtocolError
			// the connection is unusable
	};

	struct Event {
		EventType			type;
		std::string			payload;
	};

								WalletSocketCodec();

			void				Feed(const char* data, size_t length,
									std::vector<Event>& events);

	static	std::string			ClientHello();
	static	std::string			EncodeRequest(const std::string& json);

private:
			void				_HandleLine(const std::string& line,
									std::vector<Event>& events);
			void				_Fail(const std::string& reason,
									std::vector<Event>& events);

private:
			std::string			fLineBuffer;
			std::string			fMessage;
			bool				fInMessage;
			bool				fFailed;
};


#endif	// WALLET_SOCKET_CODEC_H

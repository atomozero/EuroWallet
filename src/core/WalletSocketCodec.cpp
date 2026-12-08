/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WalletSocketCodec.h"


static const size_t kMaxMessageSize = 64 * 1024 * 1024;


WalletSocketCodec::WalletSocketCodec()
	:
	fInMessage(false),
	fFailed(false)
{
}


/*static*/ std::string
WalletSocketCodec::ClientHello()
{
	return "%hello-from-client\n";
}


/*static*/ std::string
WalletSocketCodec::EncodeRequest(const std::string& json)
{
	// JsonValue::Serialize() never emits raw newlines, so the payload can
	// never contain a line that reads "%end".
	return "%request\n" + json + "\n%end\n";
}


void
WalletSocketCodec::Feed(const char* data, size_t length,
	std::vector<Event>& events)
{
	for (size_t i = 0; i < length && !fFailed; i++) {
		char character = data[i];
		if (character != '\n') {
			fLineBuffer += character;
			if (fLineBuffer.size() > kMaxMessageSize)
				_Fail("line too long", events);
			continue;
		}

		if (!fLineBuffer.empty() && fLineBuffer[fLineBuffer.size() - 1] == '\r')
			fLineBuffer.erase(fLineBuffer.size() - 1);

		std::string line;
		line.swap(fLineBuffer);
		_HandleLine(line, events);
	}
}


void
WalletSocketCodec::_HandleLine(const std::string& line,
	std::vector<Event>& events)
{
	if (fInMessage) {
		if (line == "%end") {
			Event event;
			event.type = kMessage;
			event.payload.swap(fMessage);
			events.push_back(event);
			fInMessage = false;
			return;
		}
		if (fMessage.size() + line.size() > kMaxMessageSize) {
			_Fail("message too large", events);
			return;
		}
		if (!fMessage.empty())
			fMessage += '\n';
		fMessage += line;
		return;
	}

	if (line.empty())
		return;

	if (line == "%hello-from-server") {
		Event event;
		event.type = kServerHello;
		events.push_back(event);
	} else if (line == "%message") {
		fInMessage = true;
		fMessage.clear();
	} else if (line.compare(0, 6, "%error") == 0)
		_Fail(line, events);
	else
		_Fail("unexpected line: " + line, events);
}


void
WalletSocketCodec::_Fail(const std::string& reason, std::vector<Event>& events)
{
	fFailed = true;
	Event event;
	event.type = kProtocolError;
	event.payload = reason;
	events.push_back(event);
}

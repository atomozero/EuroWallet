/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#ifdef EW_WITH_EMBEDDED

#include "EmbeddedTransport.h"

#include <stdio.h>
#include <time.h>

#include "JsonValue.h"
#include "PosixLocker.h"

extern "C" {
#include "taler_wallet_core_lib.h"
}


static const char* kInitRequestId = "ew-transport-init";
static const char* kShutdownRequestId = "ew-transport-shutdown";
static const time_t kShutdownTimeout = 10;


static void
LogHook(void* /*cookie*/, enum TALER_WALLET_LogLevel level, const char* tag,
	const char* message)
{
	if (level < TALER_WALLET_LOG_WARN)
		return;
	fprintf(stderr, "[wallet-core %s] %s\n", tag != NULL ? tag : "",
		message != NULL ? message : "");
}


EmbeddedTransport::EmbeddedTransport(const std::string& databasePath)
	:
	fDatabasePath(databasePath),
	fInstance(NULL),
	fSink(NULL),
	fStopping(false),
	fShutdownAcknowledged(false),
	fInitState(kInitWaiting)
{
	pthread_mutex_init(&fLock, NULL);
	pthread_cond_init(&fCondition, NULL);
}


EmbeddedTransport::~EmbeddedTransport()
{
	Stop();
	pthread_cond_destroy(&fCondition);
	pthread_mutex_destroy(&fLock);
}


/*static*/ void
EmbeddedTransport::_MessageHook(void* cookie, const char* message)
{
	// runs on the wallet-core thread
	EmbeddedTransport* transport = static_cast<EmbeddedTransport*>(cookie);
	std::string text(message != NULL ? message : "");

	JsonValue parsed;
	if (JsonValue::Parse(text, parsed)) {
		std::string id = parsed.Get("id").AsString();
		if (id == kShutdownRequestId) {
			PosixLocker locker(&transport->fLock);
			transport->fShutdownAcknowledged = true;
			pthread_cond_broadcast(&transport->fCondition);
			return;
		}
		if (id == kInitRequestId) {
			// the client sends its own initWallet afterwards
			std::vector<std::pair<std::string, std::string> > waiting;
			bool failed = parsed.Get("type").AsString() != "response";
			{
				PosixLocker locker(&transport->fLock);
				transport->fInitState = failed ? kInitFailed : kInitDone;
				waiting.swap(transport->fWaiting);
				if (transport->fStopping)
					return;
			}
			if (!failed)
				return;

			// For example a database that is not a wallet, or one that
			// another wallet-core holds: the requests waiting for init
			// would never be answered.
			fprintf(stderr, "[EmbeddedTransport] init failed: %s\n",
				text.c_str());
			JsonValue error = parsed.Get("error");
			if (!error.IsObject()) {
				error = JsonValue::MakeObject();
				error.Set("hint", JsonValue::MakeString(
					"the embedded wallet-core could not open its database"));
			}
			for (size_t i = 0; i < waiting.size(); i++) {
				JsonValue answer = JsonValue::MakeObject();
				answer.Set("type", JsonValue::MakeString("error"));
				answer.Set("id", JsonValue::MakeString(waiting[i].first));
				answer.Set("operation",
					JsonValue::MakeString(waiting[i].second));
				answer.Set("error", error);
				transport->fSink->TransportMessage(answer.Serialize());
			}
			return;
		}
	}

	{
		PosixLocker locker(&transport->fLock);
		if (transport->fStopping)
			return;
	}
	transport->fSink->TransportMessage(text);
}


bool
EmbeddedTransport::Start(TransportSink* sink, std::string& _error)
{
	fSink = sink;
	fInstance = TALER_WALLET_create();
	if (fInstance == NULL) {
		_error = "TALER_WALLET_create() failed";
		return false;
	}

	TALER_WALLET_set_message_handler(fInstance, &_MessageHook, this);
	TALER_WALLET_set_log_handler(fInstance, &LogHook, this);
	TALER_set_curl_http_client(fInstance);

	if (TALER_WALLET_run(fInstance) != 0) {
		_error = "TALER_WALLET_run() failed";
		TALER_WALLET_destroy(fInstance);
		fInstance = NULL;
		return false;
	}

	// The embedded wallet-core answers nothing before "init", which names
	// the database; requests sent meanwhile wait for it.
	JsonValue arguments = JsonValue::MakeObject();
	arguments.Set("persistentStoragePath", JsonValue::MakeString(fDatabasePath));
	// warnings and errors only; the log hook prints them
	arguments.Set("logLevel", JsonValue::MakeString("warn"));
	JsonValue request = JsonValue::MakeObject();
	request.Set("id", JsonValue::MakeString(kInitRequestId));
	request.Set("operation", JsonValue::MakeString("init"));
	request.Set("args", arguments);
	if (TALER_WALLET_send_request(fInstance, request.Serialize().c_str())
			!= 0) {
		_error = "the embedded wallet-core did not accept init";
		TALER_WALLET_destroy(fInstance);
		fInstance = NULL;
		return false;
	}
	return true;
}


bool
EmbeddedTransport::Send(const std::string& json)
{
	if (fInstance == NULL)
		return false;

	{
		PosixLocker locker(&fLock);
		if (fInitState == kInitFailed)
			return false;
		if (fInitState == kInitWaiting) {
			JsonValue request;
			if (JsonValue::Parse(json, request)) {
				fWaiting.push_back(std::make_pair(
					request.Get("id").AsString(),
					request.Get("operation").AsString()));
			}
		}
	}
	return TALER_WALLET_send_request(fInstance, json.c_str()) == 0;
}


void
EmbeddedTransport::Stop()
{
	if (fInstance == NULL)
		return;

	{
		PosixLocker locker(&fLock);
		fStopping = true;
	}

	// taler_wallet_core_lib.h asks for a graceful shutdown: send "shutdown"
	// and wait for its response before destroying the instance.
	std::string request = std::string("{\"id\":\"") + kShutdownRequestId
		+ "\",\"operation\":\"shutdown\",\"args\":{}}";
	TALER_WALLET_send_request(fInstance, request.c_str());

	{
		timespec deadline;
		clock_gettime(CLOCK_REALTIME, &deadline);
		deadline.tv_sec += kShutdownTimeout;

		PosixLocker locker(&fLock);
		while (!fShutdownAcknowledged) {
			if (pthread_cond_timedwait(&fCondition, &fLock, &deadline) != 0)
				break;
		}
	}

	// destroy() stops the JS event loop and joins the wallet thread. Calling
	// TALER_WALLET_join() first could block forever, because the loop does
	// not necessarily end by itself after "shutdown".
	TALER_WALLET_destroy(fInstance);
	fInstance = NULL;
	// a deliberate stop is not reported (see WalletTransport::Stop())
}

#endif	// EW_WITH_EMBEDDED

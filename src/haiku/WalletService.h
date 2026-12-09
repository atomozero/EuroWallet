/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WALLET_SERVICE_H
#define WALLET_SERVICE_H


#include <OS.h>
#include <String.h>


// The GNU Taler wallet service (taler-wallet-cli advanced serve), which
// keeps the coins. SkeiWallet starts it when nothing answers on the
// socket, so that the user never has to open a Terminal.
class WalletService {
public:
								WalletService();

			// Looks for taler-wallet-cli in PATH and the usual
			// non-packaged directories.
			bool				Find();
			bool				IsInstalled() const
									{ return !fExecutable.IsEmpty(); }
			const BString&		Executable() const { return fExecutable; }

			// Starts the service, detached, listening on socketPath. Its
			// output goes to LogPath().
			status_t			Start(const char* socketPath);
			// The service SkeiWallet started is still running.
			bool				IsRunning() const;

			const BString&		LogPath() const { return fLogPath; }

private:
			BString				fExecutable;
			BString				fLogPath;
			team_id				fTeam;
};


#endif	// WALLET_SERVICE_H

/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SETTINGS_H
#define SETTINGS_H


#include <Message.h>
#include <String.h>


// What the user chose in the Settings window, kept in
// ~/config/settings/SkeiWallet/settings.
struct AppSettings {
								AppSettings();

			bool				autoBackup;
				// back up the wallet after money moves
			BString				backupFolder;
			int32				backupKeep;
				// how many automatic backups stay in the folder
			bool				notifications;
				// desktop notifications for money in and failures

			status_t			Load();
			status_t			Save() const;

			void				Archive(BMessage& message) const;
			void				Unarchive(const BMessage& message);

	static	BString				DefaultBackupFolder();
};


static const int32 kMinBackupKeep = 1;
static const int32 kMaxBackupKeep = 100;


#endif	// SETTINGS_H

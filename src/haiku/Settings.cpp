/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "Settings.h"

#include <Directory.h>
#include <File.h>
#include <FindDirectory.h>
#include <Path.h>


static const char* kSettingsName = "settings";


static status_t
SettingsPath(BPath& path)
{
	status_t status = find_directory(B_USER_SETTINGS_DIRECTORY, &path);
	if (status == B_OK)
		status = path.Append("SkeiWallet");
	if (status == B_OK)
		status = create_directory(path.Path(), 0755);
	if (status == B_OK)
		status = path.Append(kSettingsName);
	return status;
}


AppSettings::AppSettings()
	:
	autoBackup(true),
	backupFolder(DefaultBackupFolder()),
	backupKeep(10),
	notifications(true)
{
}


/*static*/ BString
AppSettings::DefaultBackupFolder()
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) != B_OK)
		return "/boot/home/config/settings/SkeiWallet/Backups";
	path.Append("SkeiWallet/Backups");
	return path.Path();
}


void
AppSettings::Archive(BMessage& message) const
{
	message.MakeEmpty();
	message.AddBool("autoBackup", autoBackup);
	message.AddString("backupFolder", backupFolder);
	message.AddInt32("backupKeep", backupKeep);
	message.AddBool("notifications", notifications);
}


void
AppSettings::Unarchive(const BMessage& message)
{
	autoBackup = message.GetBool("autoBackup", autoBackup);
	backupFolder = message.GetString("backupFolder", backupFolder.String());
	if (backupFolder.IsEmpty())
		backupFolder = DefaultBackupFolder();
	backupKeep = message.GetInt32("backupKeep", backupKeep);
	if (backupKeep < kMinBackupKeep)
		backupKeep = kMinBackupKeep;
	if (backupKeep > kMaxBackupKeep)
		backupKeep = kMaxBackupKeep;
	notifications = message.GetBool("notifications", notifications);
}


status_t
AppSettings::Load()
{
	BPath path;
	status_t status = SettingsPath(path);
	if (status != B_OK)
		return status;
	BFile file(path.Path(), B_READ_ONLY);
	status = file.InitCheck();
	if (status != B_OK)
		return status;
	BMessage message;
	status = message.Unflatten(&file);
	if (status == B_OK)
		Unarchive(message);
	return status;
}


status_t
AppSettings::Save() const
{
	BPath path;
	status_t status = SettingsPath(path);
	if (status != B_OK)
		return status;
	BFile file(path.Path(), B_WRITE_ONLY | B_CREATE_FILE | B_ERASE_FILE);
	status = file.InitCheck();
	if (status != B_OK)
		return status;
	BMessage message;
	Archive(message);
	return message.Flatten(&file);
}

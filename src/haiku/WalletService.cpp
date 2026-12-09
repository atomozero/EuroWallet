/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WalletService.h"

#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include <Directory.h>
#include <FindDirectory.h>
#include <Path.h>
#include <image.h>


static const char* const kExecutableName = "taler-wallet-cli";


static bool
IsExecutable(const BString& path)
{
	struct stat info;
	return stat(path.String(), &info) == 0 && S_ISREG(info.st_mode)
		&& access(path.String(), X_OK) == 0;
}


// Single quotes for /bin/sh, with embedded quotes escaped.
static BString
ShellQuoted(const char* text)
{
	BString quoted(text);
	quoted.ReplaceAll("'", "'\\''");
	quoted.Prepend("'");
	quoted.Append("'");
	return quoted;
}


WalletService::WalletService()
	:
	fTeam(-1)
{
	BPath path;
	if (find_directory(B_USER_SETTINGS_DIRECTORY, &path) == B_OK
		&& path.Append("SkeiWallet") == B_OK) {
		create_directory(path.Path(), 0755);
		path.Append("wallet-service.log");
		fLogPath = path.Path();
	} else
		fLogPath = "/tmp/SkeiWallet-wallet-service.log";
}


bool
WalletService::Find()
{
	fExecutable = "";

	// Applications started from Tracker or Deskbar may not get the PATH of
	// a Terminal, so the usual places for hand-installed tools come too.
	BString searchPath(getenv("PATH"));
	static const directory_which kDirectories[] = {
		B_USER_NONPACKAGED_BIN_DIRECTORY,
		B_SYSTEM_NONPACKAGED_BIN_DIRECTORY,
		B_USER_BIN_DIRECTORY,
		B_SYSTEM_BIN_DIRECTORY
	};
	for (size_t i = 0; i < sizeof(kDirectories) / sizeof(kDirectories[0]);
			i++) {
		BPath path;
		if (find_directory(kDirectories[i], &path) == B_OK)
			searchPath << ":" << path.Path();
	}

	int32 start = 0;
	while (start <= searchPath.Length()) {
		int32 end = searchPath.FindFirst(':', start);
		if (end < 0)
			end = searchPath.Length();
		BString directory;
		searchPath.CopyInto(directory, start, end - start);
		start = end + 1;
		// Haiku puts "." in PATH: the current directory says nothing
		// about where the service is installed
		if (directory.IsEmpty() || directory[0] != '/')
			continue;

		BString candidate(directory);
		candidate << "/" << kExecutableName;
		if (IsExecutable(candidate)) {
			fExecutable = candidate;
			return true;
		}
	}
	return false;
}


status_t
WalletService::Start(const char* socketPath)
{
	if (!IsInstalled() && !Find())
		return B_ENTRY_NOT_FOUND;

	// A socket file left behind by a crashed service would make it fail.
	unlink(socketPath);

	// nohup: the service must outlive SkeiWallet, which only talks to it.
	BString command("exec nohup ");
	command << ShellQuoted(fExecutable.String())
		<< " advanced serve --no-init --unix-path="
		<< ShellQuoted(socketPath)
		<< " > " << ShellQuoted(fLogPath.String()) << " 2>&1";

	const char* arguments[] = { "/bin/sh", "-c", command.String(), NULL };
	extern char** environ;
	fTeam = load_image(3, arguments, const_cast<const char**>(environ));
	if (fTeam < 0)
		return fTeam;
	return resume_thread(fTeam);
}


bool
WalletService::IsRunning() const
{
	if (fTeam < 0)
		return false;
	team_info info;
	return get_team_info(fTeam, &info) == B_OK;
}

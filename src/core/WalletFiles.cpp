/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "WalletFiles.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>


static const char kSqliteHeader[] = "SQLite format 3";
	// 16 bytes with the final NUL
static const char kAutoPrefix[] = "SkeiWallet-auto-";
static const char* const kJournalSuffixes[] = { "", "-journal", "-wal",
	"-shm" };


static bool
Exists(const std::string& path)
{
	struct stat info;
	return lstat(path.c_str(), &info) == 0;
}


static std::string
ErrorText(const char* what, const std::string& path)
{
	std::string text(what);
	text += " ";
	text += path;
	text += ": ";
	text += strerror(errno);
	return text;
}


bool
IsSqliteFile(const std::string& path)
{
	int file = open(path.c_str(), O_RDONLY);
	if (file < 0)
		return false;
	char header[sizeof(kSqliteHeader)];
	ssize_t length = read(file, header, sizeof(header));
	close(file);
	return length == (ssize_t)sizeof(header)
		&& memcmp(header, kSqliteHeader, sizeof(header)) == 0;
}


bool
IsWalletDatabase(const std::string& path)
{
	if (!IsSqliteFile(path))
		return false;
	int file = open(path.c_str(), O_RDONLY);
	if (file < 0)
		return false;
	// the schema is on the first page; pages are at most 64 KiB
	std::string start(65536, '\0');
	ssize_t length = read(file, &start[0], start.size());
	close(file);
	if (length <= 0)
		return false;
	start.resize(length);
	return start.find("CREATE TABLE object_stores") != std::string::npos
		&& start.find("CREATE TABLE object_data") != std::string::npos;
}


// Copies from to a new file to, flushed to disk; removes to on failure.
static bool
CopyFile(const std::string& from, const std::string& to, std::string& _error)
{
	int source = open(from.c_str(), O_RDONLY);
	if (source < 0) {
		_error = ErrorText("cannot open", from);
		return false;
	}
	int target = open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
	if (target < 0) {
		_error = ErrorText("cannot create", to);
		close(source);
		return false;
	}

	bool ok = true;
	char buffer[65536];
	while (ok) {
		ssize_t length = read(source, buffer, sizeof(buffer));
		if (length == 0)
			break;
		if (length < 0) {
			if (errno == EINTR)
				continue;
			_error = ErrorText("cannot read", from);
			ok = false;
			break;
		}
		ssize_t written = 0;
		while (written < length) {
			ssize_t chunk = write(target, buffer + written, length - written);
			if (chunk < 0) {
				if (errno == EINTR)
					continue;
				_error = ErrorText("cannot write", to);
				ok = false;
				break;
			}
			written += chunk;
		}
	}
	if (ok && fsync(target) != 0) {
		_error = ErrorText("cannot write", to);
		ok = false;
	}
	close(source);
	if (close(target) != 0 && ok) {
		_error = ErrorText("cannot write", to);
		ok = false;
	}
	if (!ok)
		unlink(to.c_str());
	return ok;
}


// Moves back what was moved, newest first; keeps going on errors.
static bool
MoveBack(const std::vector<std::pair<std::string, std::string> >& moved,
	std::string& _error)
{
	bool ok = true;
	for (size_t i = moved.size(); i-- > 0;) {
		if (rename(moved[i].second.c_str(), moved[i].first.c_str()) != 0) {
			if (ok)
				_error = ErrorText("cannot put back", moved[i].first);
			ok = false;
		}
	}
	return ok;
}


bool
ReplaceDatabase(const std::string& database, const std::string& replacement,
	const std::string& suffix, DatabaseSwap& _swap, std::string& _error)
{
	if (!IsSqliteFile(replacement)) {
		_error = "not a wallet database: " + replacement;
		return false;
	}

	// a free name for each file, checked before anything moves
	std::vector<std::pair<std::string, std::string> > plan;
	for (size_t i = 0; i < sizeof(kJournalSuffixes)
			/ sizeof(kJournalSuffixes[0]); i++) {
		std::string from = database + kJournalSuffixes[i];
		if (!Exists(from))
			continue;
		std::string to = database + suffix + kJournalSuffixes[i];
		if (Exists(to)) {
			_error = "already exists: " + to;
			return false;
		}
		plan.push_back(std::make_pair(from, to));
	}

	// the copy is made next to the database first, so that a full disk
	// leaves the database where it is
	std::string copy = database + suffix + ".restoring";
	if (!CopyFile(replacement, copy, _error))
		return false;

	DatabaseSwap swap;
	swap.database = database;
	for (size_t i = 0; i < plan.size(); i++) {
		if (rename(plan[i].first.c_str(), plan[i].second.c_str()) != 0) {
			_error = ErrorText("cannot set aside", plan[i].first);
			std::string ignored;
			MoveBack(swap.moved, ignored);
			unlink(copy.c_str());
			return false;
		}
		swap.moved.push_back(plan[i]);
	}
	if (rename(copy.c_str(), database.c_str()) != 0) {
		_error = ErrorText("cannot put in place", database);
		std::string ignored;
		MoveBack(swap.moved, ignored);
		unlink(copy.c_str());
		return false;
	}

	_swap = swap;
	return true;
}


bool
UndoReplaceDatabase(const DatabaseSwap& swap, std::string& _error)
{
	// whatever wallet-core made of the backup is kept too
	bool ok = true;
	for (size_t i = 0; i < sizeof(kJournalSuffixes)
			/ sizeof(kJournalSuffixes[0]); i++) {
		std::string from = swap.database + kJournalSuffixes[i];
		if (!Exists(from))
			continue;
		std::string to = from + ".failed";
		for (int n = 2; Exists(to); n++) {
			char number[24];
			snprintf(number, sizeof(number), ".failed%d", n);
			to = from + number;
		}
		if (rename(from.c_str(), to.c_str()) != 0) {
			_error = ErrorText("cannot set aside", from);
			ok = false;
		}
	}
	if (!ok)
		return false;
	return MoveBack(swap.moved, _error);
}


std::string
AutoBackupStem(time_t time)
{
	struct tm local;
	localtime_r(&time, &local);
	char stamp[32];
	strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
	return std::string(kAutoPrefix) + stamp;
}


bool
IsAutoBackupName(const std::string& name)
{
	// prefix, 8 digits, "-", 6 digits, then an extension
	size_t prefix = sizeof(kAutoPrefix) - 1;
	if (name.compare(0, prefix, kAutoPrefix) != 0
		|| name.size() < prefix + 15 + 2)
		return false;
	for (size_t i = 0; i < 15; i++) {
		char c = name[prefix + i];
		if (i == 8 ? c != '-' : (c < '0' || c > '9'))
			return false;
	}
	return name[prefix + 15] == '.';
}


std::vector<std::string>
ListAutoBackups(const std::string& directory)
{
	std::vector<std::string> names;
	DIR* dir = opendir(directory.c_str());
	if (dir == NULL)
		return names;
	while (struct dirent* entry = readdir(dir)) {
		if (IsAutoBackupName(entry->d_name))
			names.push_back(entry->d_name);
	}
	closedir(dir);
	std::sort(names.begin(), names.end());
	return names;
}


int
PruneAutoBackups(const std::string& directory, size_t keep)
{
	std::vector<std::string> names = ListAutoBackups(directory);
	int removed = 0;
	for (size_t i = 0; i + keep < names.size(); i++) {
		if (unlink((directory + "/" + names[i]).c_str()) == 0)
			removed++;
	}
	return removed;
}

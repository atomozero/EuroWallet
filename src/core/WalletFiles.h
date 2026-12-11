/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WALLET_FILES_H
#define WALLET_FILES_H


#include <time.h>

#include <string>
#include <utility>
#include <vector>


// Files of the wallet database: putting a backup in place of the database
// while wallet-core is stopped, and the automatic backups. POSIX only, so
// that the tests run anywhere.


// Whether path is an SQLite database (by its header), as exportDbToFile
// writes and wallet-core opens.
bool IsSqliteFile(const std::string& path);

// Whether path is an SQLite database with wallet-core's tables: those of
// its IndexedDB emulation, named in the schema at the start of the file.
// wallet-core would open any other SQLite database as a new, empty wallet.
bool IsWalletDatabase(const std::string& path);


// What ReplaceDatabase moved, to undo it.
struct DatabaseSwap {
			std::string			database;
			std::vector<std::pair<std::string, std::string> > moved;
				// (from, to): the database and its journal files, set
				// aside under their own name plus a suffix
};


// Sets the database and its -journal, -wal and -shm files aside (renamed
// with suffix, never deleted), then copies replacement to the database.
// wallet-core must not be running. On failure nothing is left changed.
bool ReplaceDatabase(const std::string& database,
	const std::string& replacement, const std::string& suffix,
	DatabaseSwap& _swap, std::string& _error);

// Puts back what ReplaceDatabase set aside; the copy of the backup is set
// aside in turn (suffix ".failed"), not deleted.
bool UndoReplaceDatabase(const DatabaseSwap& swap, std::string& _error);


// "SkeiWallet-auto-20261211-153000": the stem of an automatic backup made
// at time, in local time. exportDbToFile adds the extension.
std::string AutoBackupStem(time_t time);

// Whether name is a file AutoBackupStem made (with any extension).
bool IsAutoBackupName(const std::string& name);

// The automatic backups in directory, oldest first (their names sort by
// time).
std::vector<std::string> ListAutoBackups(const std::string& directory);

// Removes the oldest automatic backups in directory so that keep remain.
// Only names IsAutoBackupName accepts are touched. Returns how many were
// removed.
int PruneAutoBackups(const std::string& directory, size_t keep);


#endif	// WALLET_FILES_H

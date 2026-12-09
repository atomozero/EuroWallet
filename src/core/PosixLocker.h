/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef POSIX_LOCKER_H
#define POSIX_LOCKER_H


#include <pthread.h>


// Scoped lock for a pthread mutex, in the spirit of Haiku's AutoLocker.
// The portable core cannot use BLocker because it is unit tested on
// non-Haiku systems too.
class PosixLocker {
public:
								PosixLocker(pthread_mutex_t* mutex)
									:
									fMutex(mutex)
								{
									pthread_mutex_lock(fMutex);
								}

								~PosixLocker()
								{
									pthread_mutex_unlock(fMutex);
								}

private:
								PosixLocker(const PosixLocker&);
			PosixLocker&		operator=(const PosixLocker&);

private:
			pthread_mutex_t*	fMutex;
};


#endif	// POSIX_LOCKER_H

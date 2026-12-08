/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, EuroWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef CORE_DEFS_H
#define CORE_DEFS_H


// The portable core builds on Haiku/RenkuOS and, for unit tests only, on
// other POSIX systems. On Haiku the real SupportDefs.h is used.
#ifdef __HAIKU__
#	include <SupportDefs.h>
#else
#	include <stdint.h>

typedef int32_t int32;
typedef uint32_t uint32;
typedef int64_t int64;
typedef uint64_t uint64;
#endif


#endif	// CORE_DEFS_H

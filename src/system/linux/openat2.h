// SPDX-License-Identifier: BSD-2-Clause
// Copyright CM4all GmbH
// author: Max Kellermann <max.kellermann@ionos.com>

#pragma once

#include "system/linux/Features.h" // for HAVE_NATIVE_OPENAT2

#include <fcntl.h>

/* glibc >= 2.39 provides openat2() as an inline function in
   <bits/fcntl-linux-fortify.h>, included via <fcntl.h>.
   If the C library does not provide an openat2() wrapper, we roll
   our own.  The glibc version check is a safety net in case cmake
   fails to detect HAVE_NATIVE_OPENAT2 (e.g. with inline functions). */
#if !defined(HAVE_NATIVE_OPENAT2) && \
    (!defined(__GLIBC__) || __GLIBC__ < 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ < 39))

#include <linux/openat2.h> // for RESOLVE_*
#include <sys/syscall.h>
#include <unistd.h>

static inline int
openat2(int dirfd, const char *pathname,
        const struct open_how *how, size_t size)
{
	return syscall(__NR_openat2, dirfd, pathname, how, size);
}

#endif // !HAVE_NATIVE_OPENAT2

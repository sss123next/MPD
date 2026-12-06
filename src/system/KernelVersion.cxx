// SPDX-License-Identifier: BSD-2-Clause
// Copyright CM4all GmbH
// author: Max Kellermann <max.kellermann@ionos.com>

#include "KernelVersion.hxx"

#include "util/CNumberParser.hxx"

#include <sys/utsname.h>

[[gnu::const]]
static KernelVersionCode
GetKernelVersionCode() noexcept
{
	struct utsname u;
	if (uname(&u) != 0)
		return {};

	/* the kernel release is "major.minor.patch" followed by an
	   arbitrary suffix (e.g. "-1-arch"); missing fields are padded
	   with zero */
	const char *p = u.release;
	char *endptr;

	const unsigned major = ParseUnsigned(p, &endptr);
	if (endptr == p)
		/* not a version number at all */
		return {};
	p = endptr;

	unsigned minor = 0, patch = 0;
	if (*p++ == '.') {
		minor = ParseUnsigned(p, &endptr);
		if (endptr == p)
			return {major};
		p = endptr;

		if (*p++ == '.')
			patch = ParseUnsigned(p, &endptr);
	}

	return {major, minor, patch};
}

bool
IsKernelVersionOrNewer(KernelVersionCode v) noexcept
{
	static const auto kernel_version_code = GetKernelVersionCode();
	return kernel_version_code >= v;
}

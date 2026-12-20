// SPDX-License-Identifier: BSD-2-Clause
// Copyright CM4all GmbH
// author: Max Kellermann <max.kellermann@ionos.com>

#include "PrintException.hxx"
#include "UTF8.hxx"

#include <fmt/core.h>

void
PrintException(const std::exception &e) noexcept
{
	PrintLineUTF8(stderr, e.what());
	try {
		std::rethrow_if_nested(e);
	} catch (const std::exception &nested) {
		PrintException(nested);
	} catch (const char *s) {
		PrintLineUTF8(stderr, s);
	} catch (...) {
		PrintLineUTF8(stderr, "Unrecognized nested exception");
	}
}

void
PrintException(const std::exception_ptr &ep) noexcept
{
	try {
		std::rethrow_exception(ep);
	} catch (const std::exception &e) {
		PrintException(e);
	} catch (const char *s) {
		PrintLineUTF8(stderr, s);
	} catch (...) {
		PrintLineUTF8(stderr, "Unrecognized exception");
	}
}

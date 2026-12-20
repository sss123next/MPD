// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "FixString.hxx"
#include "util/AllocatedArray.hxx"
#include "util/CharUtil.hxx"
#include "util/StringVerify.hxx"
#include "util/UTF8.hxx"

#include <stdlib.h>

[[gnu::pure]]
static const char *
find_non_printable(std::string_view p) noexcept
{
	for (const char &ch : p)
		if (IsNonPrintableASCII(ch))
			return &ch;

	return nullptr;
}

/**
 * Clears all non-printable characters, convert them to space.
 * Returns nullptr if nothing needs to be cleared.
 */
static AllocatedArray<char>
clear_non_printable(std::string_view src)
{
	const char *first = find_non_printable(src);
	if (first == nullptr)
		return nullptr;

	AllocatedArray<char> dest{src};

	for (size_t i = first - src.data(); i < src.size(); ++i)
		if (IsNonPrintableASCII(dest[i]))
			dest[i] = ' ';

	return dest;
}

[[gnu::pure]]
static bool
IsSafe(std::string_view s) noexcept
{
	return CheckChars(s, [](char ch){
		return IsASCII(ch) && IsPrintableASCII(ch);
	});
}

AllocatedArray<char>
FixStringUTF8(std::string_view p) noexcept
{
	if (IsSafe(p))
		/* optimistic optimization for the common case */
		return nullptr;

	auto utf8 = RepairInvalidUTF8(p);
	if (utf8 != nullptr)
		p = {utf8.data(), utf8.size()};

	auto cleared = clear_non_printable(p);
	if (cleared == nullptr)
		cleared = std::move(utf8);

	return cleared;
}

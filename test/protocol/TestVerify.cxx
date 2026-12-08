// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for the string verification of src/protocol/Verify.cxx.
 *
 * These predicates decide whether a command argument is accepted at all,
 * so the boundary cases are asserted together with the difference between
 * the two VerifyStringUTF8() overloads: the const char * one stops at the
 * first NUL byte and therefore cannot see one, the string_view one must
 * and does reject it.
 */

#include "protocol/Verify.hxx"
#include "fs/Path.hxx"

#include <doctest/doctest.h>

#include <string_view>

using namespace std::string_view_literals;

TEST_CASE("[protocol] VerifyStringUTF8")
{
	CHECK(VerifyStringUTF8(""));
	CHECK(VerifyStringUTF8("x"sv));
	CHECK(VerifyStringUTF8("Old Man Noise"sv));
	CHECK(VerifyStringUTF8("\xc3\xa9"sv));         /* e-acute */
	CHECK(VerifyStringUTF8("\xd0\x9c\xd0\xbf"sv)); /* Cyrillic */
	CHECK(VerifyStringUTF8("\xe2\x82\xac"sv));     /* euro sign */
	CHECK(VerifyStringUTF8("\xf0\x9f\x8e\xb5"sv)); /* musical symbol */

	/* a tab is representable in the protocol, a newline is not */
	CHECK(VerifyStringUTF8("a\tb"sv));
	CHECK_FALSE(VerifyStringUTF8("a\nb"sv));
	CHECK_FALSE(VerifyStringUTF8("\n"sv));

	/* the MPD protocol is UTF-8 only */
	CHECK_FALSE(VerifyStringUTF8("\xff"sv));
	CHECK_FALSE(VerifyStringUTF8("\x80"sv));
	CHECK_FALSE(VerifyStringUTF8("caf\xc3"sv));    /* cut short */
	CHECK_FALSE(VerifyStringUTF8("\xc0\xaf"sv));   /* overlong */
	CHECK_FALSE(VerifyStringUTF8("\xed\xa0\x80"sv)); /* surrogate */
	CHECK_FALSE(VerifyStringUTF8("a\x80" "b"sv));

	/* control characters other than a newline are not rejected here -
	   FixStringUTF8() is what clears them */
	CHECK(VerifyStringUTF8("a\x01" "b"sv));
	CHECK(VerifyStringUTF8("a\x7f" "b"sv));
}

TEST_CASE("[protocol] VerifyStringUTF8 over the two overloads")
{
	static constexpr char with_nul[] = {'a', '\0', 'b'};

	/* the C string overload cannot see past the NUL: what it verifies is
	   "a", which is valid */
	CHECK(VerifyStringUTF8(with_nul));

	/* the length-aware overload must reject the embedded NUL */
	CHECK(VerifyStringUTF8(std::string_view{with_nul, 1}));
	CHECK_FALSE(VerifyStringUTF8(std::string_view{with_nul, 3}));

	/* and the same for a NUL which is not the whole string */
	CHECK_FALSE(VerifyStringUTF8(std::string_view{"ab\0", 3}));
}

TEST_CASE("[protocol] VerifyFilenameUTF8")
{
	CHECK(VerifyFilenameUTF8("x"sv));
	CHECK(VerifyFilenameUTF8("01 - Intro.flac"sv));
	CHECK(VerifyFilenameUTF8("\xd0\x9c\xd1\x83\xca\x81\xcb\x9b\xc3\xb0.flac"sv));

	/* empty, the two special names and anything with a separator is not a
	   bare file name */
	CHECK_FALSE(VerifyFilenameUTF8(""sv));
	CHECK_FALSE(VerifyFilenameUTF8("."sv));
	CHECK_FALSE(VerifyFilenameUTF8(".."sv));
	CHECK_FALSE(VerifyFilenameUTF8("a/b"sv));
	CHECK_FALSE(VerifyFilenameUTF8("/etc/passwd"sv));
	CHECK_FALSE(VerifyFilenameUTF8("dir/"sv));

	/* a backslash is an ordinary character for the UTF-8 traits */
	CHECK(VerifyFilenameUTF8("a\\b"sv));

	/* the string rules apply on top of the file name rules */
	CHECK_FALSE(VerifyFilenameUTF8("a\nb"sv));
	CHECK_FALSE(VerifyFilenameUTF8("a\xff" "b"sv));
	CHECK_FALSE(VerifyFilenameUTF8(std::string_view{"a\0b", 3}));
}

TEST_CASE("[protocol] VerifyPathUTF8 and VerifyUriUTF8")
{
	/* unlike a bare file name, a path may be empty of separators and may
	   contain them, but it may not be empty at all */
	CHECK(VerifyPathUTF8("/"sv));
	CHECK(VerifyPathUTF8("a"sv));
	CHECK(VerifyPathUTF8("a/b"sv));
	CHECK(VerifyPathUTF8("a/b/c.flac"sv));
	CHECK_FALSE(VerifyPathUTF8(""sv));
	CHECK_FALSE(VerifyPathUTF8("a\nb"sv));
	CHECK_FALSE(VerifyPathUTF8("\xff"sv));

	CHECK(VerifyUriUTF8("http://example.org/x.ogg"sv));
	CHECK(VerifyUriUTF8("a/b"sv));
	CHECK_FALSE(VerifyUriUTF8(""sv));
	CHECK_FALSE(VerifyUriUTF8("a\nb"sv));
	CHECK_FALSE(VerifyUriUTF8("\x80"sv));

	/* documented gap: the "relative" variant does not check for
	   relative-ness, see the TODO in src/protocol/Verify.cxx - an
	   absolute path is accepted by it today */
	CHECK(VerifyRelativePathUTF8("/etc/passwd"sv));
	CHECK(VerifyRelativePathUTF8("a/b"sv));
	CHECK_FALSE(VerifyRelativePathUTF8(""sv));
}

TEST_CASE("[protocol] VerifySeenFilename")
{
	/* this variant takes a path in filesystem encoding and asks only for
	   the one thing which cannot be represented on the wire */
	CHECK(VerifySeenFilename(Path::FromFS("x")));
	CHECK(VerifySeenFilename(Path::FromFS("01 - Intro.flac")));
	CHECK(VerifySeenFilename(Path::FromFS("")));
	CHECK(VerifySeenFilename(Path::FromFS(".")));
	CHECK(VerifySeenFilename(Path::FromFS("a b")));

	CHECK_FALSE(VerifySeenFilename(Path::FromFS("a\nb")));
	CHECK_FALSE(VerifySeenFilename(Path::FromFS("\n")));
}

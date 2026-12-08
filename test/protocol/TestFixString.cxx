// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for FixStringUTF8() of src/protocol/FixString.cxx.
 *
 * This is the last line of defence before a string reaches the wire: it
 * returns an AllocatedArray with the repair, or nothing at all when the
 * input is already safe.  Which inputs are considered safe is asserted
 * here byte by byte, because the predicate is narrower than it looks:
 * IsPrintableASCII() is "(signed char)ch >= 0x20", so every byte above
 * 0x7f counts as not printable and takes the slow path, while 0x7f (DEL)
 * counts as printable and passes through untouched.
 */

#include "protocol/FixString.hxx"
#include "util/AllocatedArray.hxx"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

namespace {

/** The repaired bytes, or "<unchanged>" when nothing was repaired. */
static std::string
Show(const AllocatedArray<char> &result)
{
	if (result.empty())
		return "<unchanged>";

	std::string s;
	for (char ch : std::string_view{result.data(), result.size()}) {
		if ((unsigned char)ch >= 0x20 && (unsigned char)ch < 0x7f)
			s += ch;
		else
			s += "\\x" + [&]{
				static constexpr char digits[] = "0123456789abcdef";
				std::string h{digits[((unsigned)ch >> 4) & 0xf],
				               digits[(unsigned)ch & 0xf]};
				return h;
			}();
	}
	return s;
}

/** Asserts that the input needs no repair. */
static void
CheckUnchanged(std::string_view in)
{
	const auto result = FixStringUTF8(in);
	INFO("input=" << Show(result) << " in=" << in);
	CHECK(result == nullptr);
	CHECK(result.empty());
}

/** Asserts the repaired bytes and that the length never changes. */
static void
CheckFixed(std::string_view in, std::string_view expected)
{
	const auto result = FixStringUTF8(in);
	INFO("in=" << in);
	CHECK_FALSE(result.empty());
	CHECK(result.size() == in.size());
	CHECK(std::string_view{result.data(), result.size()} == expected);
}

} // namespace

TEST_CASE("[protocol] FixStringUTF8 leaves safe strings alone")
{
	CheckUnchanged("");
	CheckUnchanged("x");
	CheckUnchanged("Old Man Noise");
	/* the range boundary: 0x20 is a space, 0x21 is '!' */
	CheckUnchanged(" !~");

	/* Valid UTF-8 above 0x7f is not printable-ASCII, so it does take the
	   slow path - and comes back unrepaired, which is the whole point. */
	CheckUnchanged("\xc3\xa9");            /* e-acute */
	CheckUnchanged("caf\xc3\xa9");         /* cafe-acute */
	CheckUnchanged("\xd0\x9c\xd0\xbf");    /* two Cyrillic letters */
	CheckUnchanged("\xe2\x82\xac");        /* euro sign */
	CheckUnchanged("\xf0\x9f\x8e\xb5");    /* musical symbol */

	/* 0x7f is DEL: IsPrintableASCII() says "(signed char)ch >= 0x20", so
	   it passes and reaches the wire as it is */
	CheckUnchanged("a\x7f" "b");
}

TEST_CASE("[protocol] FixStringUTF8 repairs invalid UTF-8")
{
	/* a byte which cannot start (or continue) anything */
	CheckFixed("\xff", "?");
	CheckFixed("a\xfes", "a?s");           /* 0xfe: invalid lead byte */

	/* a continuation byte alone */
	CheckFixed("\x80", "?");
	CheckFixed("a\x80" "b", "a?b");

	/* a two-byte sequence cut off by the end of the string */
	CheckFixed("caf\xc3", "caf?");
	CheckFixed("\xc3", "?");

	/* a sequence cut off by the end of the string although all of its
	   continuations are valid - the length check runs before the
	   continuation check precisely because that check would read the
	   missing bytes, which do not exist here */
	CheckFixed("\xf0\x9f\x98", "???");
	CheckFixed("\xf0\x9f", "??");

	/* several invalid bytes all become a question mark each */
	CheckFixed("\xff\xfe\xfd", "???");

	/* an overlong encoding of "/" - well-formed continuation, still
	   rejected because it is not the shortest form */
	CheckFixed("\xc0\xaf", "??");

	/* a UTF-16 surrogate, which UTF-8 must not encode */
	CheckFixed("\xed\xa0\x80", "???");

	/* valid and invalid mixed: only the broken bytes are patched */
	CheckFixed("\xc3\xa9\xff", "\xc3\xa9" "?");
	CheckFixed("\xff\xe2\x82\xac", "?\xe2\x82\xac");
}

TEST_CASE("[protocol] FixStringUTF8 clears non-printable ASCII")
{
	/* every byte below 0x20 becomes a space, from the first one on */
	CheckFixed("a\tb", "a b");
	CheckFixed("\n", " ");
	CheckFixed("\x01\x02", "  ");
	CheckFixed("a\r\nb", "a  b");
	CheckFixed("\t", " ");

	/* a NUL byte is non-printable too, and the length is preserved */
	CheckFixed(std::string_view{"a\0b", 3}, "a b");

	/* repair and clearing compose: the invalid byte first, then the
	   control character */
	CheckFixed("a\xff\tb", "a? b");
	CheckFixed("\t\xff", " ?");
	CheckFixed("\xff\t", "? ");
}

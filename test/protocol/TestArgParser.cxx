// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "protocol/ArgParser.hxx"
#include "protocol/Ack.hxx"
#include "protocol/RangeArg.hxx"
#include "Chrono.hxx"

#include <doctest/doctest.h>

/*
 * The meson reference (test/protocol/meson.build before 174a842fc) compiled
 * src/protocol/ArgParser.cxx into this executable; the protocol library does
 * not own that file (see src/protocol/CMakeLists.txt), so the source is
 * listed in test/CMakeLists.txt instead.
 */

TEST_CASE("[protocol] ArgParser: U32")
{
	CHECK(ParseCommandArgU32("0") == 0U);
	CHECK(ParseCommandArgU32("42") == 42U);
	CHECK(ParseCommandArgU32("4294967295") == 4294967295U);

	CHECK_THROWS_AS(ParseCommandArgU32(""), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgU32("abc"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgU32("1x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgU32("1.5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgU32("-1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgU32("+1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgU32(" 1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgU32("4294967296"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgU32("99999999999999999999"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: int")
{
	CHECK(ParseCommandArgInt("0") == 0);
	CHECK(ParseCommandArgInt("42") == 42);
	CHECK(ParseCommandArgInt("-42") == -42);
	CHECK(ParseCommandArgInt("+42") == 42);
	CHECK(ParseCommandArgInt("2147483647") == 2147483647);
	/* -2147483648 does not fit into an int as a literal, so it is written
	   as the smallest value one below the positive extreme */
	CHECK(ParseCommandArgInt("-2147483648") == -2147483647 - 1);

	CHECK_THROWS_AS(ParseCommandArgInt(""), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("abc"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("1x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("1.5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("+-5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("++5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("+"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt(" 1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("2147483648"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("-2147483649"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("99999999999999999999"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: int with a range")
{
	CHECK(ParseCommandArgInt("-100", -100, 100) == -100);
	CHECK(ParseCommandArgInt("100", -100, 100) == 100);
	CHECK(ParseCommandArgInt("+5", -100, 100) == 5);

	CHECK_THROWS_AS(ParseCommandArgInt("-101", -100, 100), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgInt("101", -100, 100), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: range")
{
	RangeArg range = ParseCommandArgRange("1");
	CHECK(range.start == 1U);
	CHECK(range.end == 2U);

	range = ParseCommandArgRange("1:5");
	CHECK(range.start == 1U);
	CHECK(range.end == 5U);

	range = ParseCommandArgRange("1:");
	CHECK(range.start == 1U);
	CHECK(range.end >= 999999U);

	CHECK_THROWS_AS(ParseCommandArgRange("-2"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: range edge cases")
{
	CHECK(ParseCommandArgRange("0") == RangeArg::Single(0));
	CHECK(ParseCommandArgRange("0:0") == (RangeArg{0, 0}));
	CHECK(ParseCommandArgRange("3:3") == (RangeArg{3, 3}));
	CHECK(ParseCommandArgRange("0:") == RangeArg::All());
	CHECK(ParseCommandArgRange("2147483647")
	      == RangeArg::Single(2147483647));
	CHECK(ParseCommandArgRange("0:2147483647") == (RangeArg{0, 2147483647}));

	/* compatibility with older MPD versions */
	CHECK(ParseCommandArgRange("-1").IsAll());

	CHECK_THROWS_AS(ParseCommandArgRange(""), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("1x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange(":5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange(":"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("1:x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("1:5x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("1:2:3"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("5:3"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("-1:5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("1:-1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("1:-5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("+1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("1:+5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange(" 1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("2147483648"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("0:2147483648"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgRange("99999999999999999999"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: unsigned")
{
	CHECK(ParseCommandArgUnsigned("0") == 0U);
	CHECK(ParseCommandArgUnsigned("42") == 42U);
	CHECK(ParseCommandArgUnsigned("4294967295") == 4294967295U);

	CHECK_THROWS_AS(ParseCommandArgUnsigned(""), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned("abc"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned("1x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned("1.5"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned("-1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned("+1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned(" 1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned("4294967296"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned("99999999999999999999"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: unsigned with a maximum")
{
	CHECK(ParseCommandArgUnsigned("0", 100) == 0U);
	CHECK(ParseCommandArgUnsigned("100", 100) == 100U);

	CHECK_THROWS_AS(ParseCommandArgUnsigned("101", 100), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgUnsigned("-1", 100), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: bool")
{
	CHECK_FALSE(ParseCommandArgBool("0"));
	CHECK(ParseCommandArgBool("1"));

	CHECK_THROWS_AS(ParseCommandArgBool(""), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgBool("2"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgBool("-1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgBool("1x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgBool("true"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgBool("yes"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgBool("+1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgBool("99999999999999999999"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: float")
{
	/*
	 * gtest compared these with EXPECT_FLOAT_EQ() (a 4 ULP margin).  All
	 * of the values below are exactly representable in binary, and
	 * ParseFloat() goes through strtod() which is correctly rounded, so
	 * the comparison is exact and needs no margin.
	 */
	CHECK(ParseCommandArgFloat("0") == 0.0f);
	CHECK(ParseCommandArgFloat("1.5") == 1.5f);
	CHECK(ParseCommandArgFloat("-2.5") == -2.5f);
	CHECK(ParseCommandArgFloat("+2.5") == 2.5f);
	CHECK(ParseCommandArgFloat("1e3") == 1000.0f);

	CHECK_THROWS_AS(ParseCommandArgFloat(""), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("abc"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("1.5x"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("1e39"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("-1e39"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: float syntax")
{
	CHECK(ParseCommandArgFloat(".5") == 0.5f);
	CHECK(ParseCommandArgFloat("-.5") == -0.5f);

	/* mpd accepts digits only: an infinity or a NaN written out would be
	   accepted by strtof() and must be rejected here */
	CHECK_THROWS_AS(ParseCommandArgFloat("inf"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("-inf"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("+INF"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("infinity"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("nan"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("-NaN"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("nan(1)"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat(" 1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("-"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgFloat("."), ProtocolError);

	/* "seekcur" with a relative time */
	CHECK_THROWS_AS(ParseCommandArgSignedSongTime("+inf"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgSignedSongTime("-nan"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: song time")
{
	CHECK(ParseCommandArgSongTime("0").ToMS() == 0U);
	CHECK(ParseCommandArgSongTime("1.5").ToMS() == 1500U);
	CHECK(ParseCommandArgSongTime("60").ToMS() == 60000U);

	CHECK_THROWS_AS(ParseCommandArgSongTime("-1"), ProtocolError);
	CHECK_THROWS_AS(ParseCommandArgSongTime("x"), ProtocolError);
}

TEST_CASE("[protocol] ArgParser: signed song time")
{
	CHECK(ParseCommandArgSignedSongTime("0").ToMS() == 0);
	CHECK(ParseCommandArgSignedSongTime("1.5").ToMS() == 1500);
	CHECK(ParseCommandArgSignedSongTime("-1.5").ToMS() == -1500);
	CHECK(ParseCommandArgSignedSongTime("+2").ToMS() == 2000);

	CHECK_THROWS_AS(ParseCommandArgSignedSongTime("x"), ProtocolError);
}

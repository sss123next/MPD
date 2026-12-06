/*
 * Unit tests for src/util/StringStrip.hxx
 */

#include "util/StringStrip.hxx"

#include <doctest/doctest.h>

using std::string_view_literals::operator""sv;

TEST_CASE("StringStrip: StripLeft")
{
	CHECK(StripLeft(""sv) == ""sv);
	CHECK(StripLeft(" "sv) == ""sv);
	CHECK(StripLeft("\t"sv) == ""sv);
	CHECK(StripLeft("\0"sv) == ""sv);
	CHECK(StripLeft(" a "sv) == "a "sv);
	CHECK(StripLeft("\0a\0"sv) == "a\0"sv);
}

TEST_CASE("StringStrip: StripRight")
{
	CHECK(StripRight(""sv) == ""sv);
	CHECK(StripRight(" "sv) == ""sv);
	CHECK(StripRight("\t"sv) == ""sv);
	CHECK(StripRight("\0"sv) == ""sv);
	CHECK(StripRight(" a "sv) == " a"sv);
	CHECK(StripRight("\0a\0"sv) == "\0a"sv);
}

TEST_CASE("StringStrip: Strip")
{
	CHECK(Strip(""sv) == ""sv);
	CHECK(Strip(" "sv) == ""sv);
	CHECK(Strip("\t"sv) == ""sv);
	CHECK(Strip("\0"sv) == ""sv);
	CHECK(Strip(" a "sv) == "a"sv);
	CHECK(Strip("\0a\0"sv) == "a"sv);
}

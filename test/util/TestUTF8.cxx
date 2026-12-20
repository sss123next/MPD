// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/UTF8.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <string_view>

using std::string_view_literals::operator""sv;

TEST_CASE("UTF8: StripIncomplete keeps complete text")
{
	CHECK(StripIncompleteUTF8(""sv) == ""sv);
	CHECK(StripIncompleteUTF8("abc"sv) == "abc"sv);

	/* complete 2, 3 and 4 byte sequences */
	CHECK(StripIncompleteUTF8("a\xc3\xa4"sv) == "a\xc3\xa4"sv);
	CHECK(StripIncompleteUTF8("a\xe2\x82\xac"sv) == "a\xe2\x82\xac"sv);
	CHECK(StripIncompleteUTF8("a\xf0\x9f\x8e\xb5"sv)
	      == "a\xf0\x9f\x8e\xb5"sv);

	/* only a complete sequence */
	CHECK(StripIncompleteUTF8("\xc3\xa4"sv) == "\xc3\xa4"sv);
}

TEST_CASE("UTF8: StripIncomplete drops a leading byte")
{
	/* only the leading byte of a sequence */
	CHECK(StripIncompleteUTF8("a\xc3"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("a\xe2"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("a\xf0"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("\xc3"sv) == ""sv);
}

TEST_CASE("UTF8: StripIncomplete drops trailing continuations")
{
	/* leading byte with some, but not all continuations */
	CHECK(StripIncompleteUTF8("a\xe2\x82"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("a\xf0\x9f"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("a\xf0\x9f\x8e"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("\xe2\x82"sv) == ""sv);

	/* preceded by a complete multi-byte sequence */
	CHECK(StripIncompleteUTF8("\xc3\xa4\xe2\x82"sv) == "\xc3\xa4"sv);
	CHECK(StripIncompleteUTF8("\xf0\x9f\x8e\xb5\xf0\x9f\x8e"sv)
	      == "\xf0\x9f\x8e\xb5"sv);
}

TEST_CASE("UTF8: StripIncomplete over every prefix length")
{
	/* "a", "ä", "€", "🎵", "b" */
	constexpr std::string_view s = "a\xc3\xa4\xe2\x82\xac\xf0\x9f\x8e\xb5" "b"sv;
	constexpr std::size_t boundaries[] = {0, 1, 3, 6, 10, 11};

	for (std::size_t length = 0; length <= s.size(); ++length) {
		/* the expected result is the longest prefix ending at
		   a character boundary */
		std::size_t expected = 0;
		for (std::size_t b : boundaries)
			if (b <= length)
				expected = b;

		const auto prefix = s.substr(0, length);
		const auto result = StripIncompleteUTF8(prefix);
		INFO("prefix length=" << length << " expected=" << expected);

		/* the result must point into the input, not a copy -- an
		   address comparison on purpose, and doctest compares two
		   const char * by address anyway */
		CHECK(result.data() == prefix.data());
		CHECK(result.size() == expected);
	}
}

TEST_CASE("UTF8: StripIncomplete with illegal bytes")
{
	/* continuations without a leading byte */
	CHECK(StripIncompleteUTF8("\x80"sv) == ""sv);
	CHECK(StripIncompleteUTF8("\x80\x80\x80"sv) == ""sv);
	CHECK(StripIncompleteUTF8("a\x80"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("a\x80\x80"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("\xc3\xa4" "a\x80"sv) == "\xc3\xa4" "a"sv);

	/* more continuations than any sequence can have */
	CHECK(StripIncompleteUTF8("a\xe2\x80\x80\x80\x80\x80\x80"sv) == "a"sv);

	/* too many continuations */
	CHECK(StripIncompleteUTF8("a\xc3\xa4\x80"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("a\xe2\x82\xac\x80"sv) == "a"sv);

	/* illegal leading bytes */
	CHECK(StripIncompleteUTF8("\xff"sv) == ""sv);
	CHECK(StripIncompleteUTF8("a\xff"sv) == "a"sv);
	CHECK(StripIncompleteUTF8("a\xfe\x80"sv) == "a"sv);

	/* illegal sequences before the end are left as they are */
	CHECK(StripIncompleteUTF8("\x80\xc3"sv) == "\x80"sv);
	CHECK(StripIncompleteUTF8("\xff\xe2\x82"sv) == "\xff"sv);
	CHECK(StripIncompleteUTF8("\xff\xc3\xa4"sv) == "\xff\xc3\xa4"sv);
}

/* valid sequences, including the boundaries of each length and of
   the excluded ranges */
static constexpr std::string_view valid_utf8[] = {
	"a"sv,
	"\x7f"sv,
	"\xc2\x80"sv, // U+0080
	"\xdf\xbf"sv, // U+07FF
	"\xe0\xa0\x80"sv, // U+0800
	"\xed\x9f\xbf"sv, // U+D7FF
	"\xee\x80\x80"sv, // U+E000
	"\xef\xbf\xbf"sv, // U+FFFF
	"\xf0\x90\x80\x80"sv, // U+10000
	"\xf4\x8f\xbf\xbf"sv, // U+10FFFF
};

static constexpr std::string_view invalid_utf8[] = {
	/* continuation without a leading byte */
	"\x80"sv,
	"\xbf"sv,

	/* overlong */
	"\xc0\x80"sv,
	"\xc0\xaf"sv,
	"\xc1\xbf"sv,
	"\xe0\x80\x8a"sv,
	"\xe0\x9f\xbf"sv,
	"\xf0\x80\x80\x8a"sv,
	"\xf0\x8f\xbf\xbf"sv,

	/* UTF-16 surrogates */
	"\xed\xa0\x80"sv,
	"\xed\xbf\xbf"sv,

	/* above U+10FFFF */
	"\xf4\x90\x80\x80"sv,
	"\xf5\x80\x80\x80"sv,
	"\xf7\xbf\xbf\xbf"sv,

	/* obsolete 5 and 6 byte forms */
	"\xf8\x88\x80\x80\x80"sv,
	"\xfc\x84\x80\x80\x80\x80"sv,

	/* illegal bytes */
	"\xfe"sv,
	"\xff"sv,

	/* truncated */
	"\xc3"sv,
	"\xe2\x82"sv,
	"\xf0\x9f\x8e"sv,
};

TEST_CASE("UTF8: validate valid sequences")
{
	for (const auto s : valid_utf8) {
		const std::string z{s};
		INFO("sequence \"" << z << "\"");
		CHECK(ValidateUTF8(s));
		CHECK(ValidateUTF8(z.c_str()));
		CHECK(SequenceLengthUTF8(s.front()) == s.size());
		CHECK(SequenceLengthUTF8(z.c_str()) == s.size());

		/* embedded in other characters */
		const std::string e = "a" + z + "b";
		CHECK(ValidateUTF8(std::string_view{e}));
		CHECK(ValidateUTF8(e.c_str()));
	}
}

TEST_CASE("UTF8: validate invalid sequences")
{
	for (const auto s : invalid_utf8) {
		const std::string z{s};
		INFO("sequence \"" << z << "\"");
		CHECK_FALSE(ValidateUTF8(s));
		CHECK_FALSE(ValidateUTF8(z.c_str()));
		CHECK(SequenceLengthUTF8(z.c_str()) == 0U);

		/* embedded in other characters */
		const std::string e = "a" + z + "b";
		CHECK_FALSE(ValidateUTF8(std::string_view{e}));
		CHECK_FALSE(ValidateUTF8(e.c_str()));
	}
}

TEST_CASE("UTF8: sequence length of illegal leading bytes")
{
	CHECK(SequenceLengthUTF8('\x80') == 0U);
	CHECK(SequenceLengthUTF8('\xc0') == 0U);
	CHECK(SequenceLengthUTF8('\xc1') == 0U);
	CHECK(SequenceLengthUTF8('\xf5') == 0U);
	CHECK(SequenceLengthUTF8('\xf8') == 0U);
	CHECK(SequenceLengthUTF8('\xfc') == 0U);
	CHECK(SequenceLengthUTF8('\xff') == 0U);
}

/* --- RepairInvalidUTF8() --- */

namespace {

/**
 * Asserts that a repair happened, that the length is preserved and that
 * the result validates -- which is the whole point, because libfmt's
 * Windows console writer throws on anything else.
 */
static void
CheckRepaired(std::string_view in, std::string_view expected)
{
	const auto repaired = RepairInvalidUTF8(in);
	INFO("input length=" << in.size());
	REQUIRE(repaired != nullptr);
	REQUIRE(repaired.size() == in.size());

	const std::string_view out{repaired.data(), repaired.size()};
	CHECK(out == expected);
	CHECK(ValidateUTF8(out));
}

} // namespace

TEST_CASE("UTF8: repair leaves valid input alone")
{
	CHECK(RepairInvalidUTF8(""sv) == nullptr);
	CHECK(RepairInvalidUTF8("plain ASCII"sv) == nullptr);

	for (const auto s : valid_utf8) {
		INFO("sequence length=" << s.size());
		CHECK(RepairInvalidUTF8(s) == nullptr);
	}
}

TEST_CASE("UTF8: repair patches invalid bytes")
{
	CheckRepaired("\xff"sv, "?"sv);
	CheckRepaired("a\x80" "b"sv, "a?b"sv);
	CheckRepaired("caf\xc3"sv, "caf?"sv);
	CheckRepaired("\xf0\x9f\x98"sv, "???"sv);
	CheckRepaired("\xf0\x9f"sv, "??"sv);
	CheckRepaired("\xff\xfe\xfd"sv, "???"sv);

	/* overlong and surrogate forms */
	CheckRepaired("\xc0\xaf"sv, "??"sv);
	CheckRepaired("\xed\xa0\x80"sv, "???"sv);

	/* valid bytes around an invalid one are kept as they are */
	CheckRepaired("\xc3\xa9\xff"sv, "\xc3\xa9" "?"sv);
	CheckRepaired("\xff\xe2\x82\xac"sv, "?" "\xe2\x82\xac"sv);

	/* a text in CP1251: only the pairs which happen to decode as UTF-8
	   survive, everything else becomes a question mark */
	CheckRepaired("\xd0\x9c \xcf\xe0"sv, "\xd0\x9c ??"sv);
}

/* --- Additional boundary helpers --- */

static void
CheckValid(std::string_view in)
{
	const auto result = RepairInvalidUTF8(in);
	INFO("input length=" << in.size() << " bytes");
	CHECK(result == nullptr);
}

TEST_CASE("UTF8: repair invalid catalogue bytes all become question marks")
{
	static constexpr struct {
		std::string_view input;
	} catalogue[] = {
		/* lone continuations */
		{ "\x80"sv },
		{ "\xbf"sv },
		{ "\x80\x81\x82"sv },
		/* overlong 2-byte leads with valid continuations */
		{ "\xc0\x80"sv },
		{ "\xc1\xbf"sv },
		/* overlong 3-byte leads */
		{ "\xe0\x80\x8a"sv },
		{ "\xe0\x9f\xbf"sv },
		/* overlong 4-byte leads */
		{ "\xf0\x80\x80\x8a"sv },
		{ "\xf0\x8f\xbf\xbf"sv },
		/* UTF-16 surrogates (forbidden in UTF-8) */
		{ "\xed\xbf\xbf"sv },
		/* code points above U+10FFFF */
		{ "\xf4\x90\x80\x80"sv },
		{ "\xf5\x80\x80\x80"sv },
		{ "\xf7\xbf\xbf\xbf"sv },
		/* obsolete 5- and 6-byte sequences */
		{ "\xf8\x88\x80\x80\x80"sv },
		{ "\xfc\x84\x80\x80\x80\x80"sv },
		/* lone illegal byte 0xFE */
		{ "\xfe"sv },
	};

	for (const auto &e : catalogue) {
		const auto repaired = RepairInvalidUTF8(e.input);
		const std::size_t n = e.input.size();
		INFO("input length=" << n);
		REQUIRE(repaired != nullptr);
		REQUIRE(repaired.size() == n);

		const std::string_view out{repaired.data(), repaired.size()};
		for (std::size_t i = 0; i < n; ++i)
			CHECK(out[i] == '?');
		CHECK(ValidateUTF8(out));
	}
}

TEST_CASE("UTF8: repair isolated truncated sequences at each length")
{
	/* 2-byte lead alone */
	CheckRepaired("\xc3"sv,           "?"sv);
	/* 3-byte lead alone */
	CheckRepaired("\xe2"sv,           "?"sv);
	/* 4-byte lead alone */
	CheckRepaired("\xf0"sv,           "?"sv);
	/* 3-byte lead with 1 of 2 continuations */
	CheckRepaired("\xe2\x82"sv,       "??"sv);
	/* 4-byte lead with 2 of 3 continuations (the 3rd also patched) */
	CheckRepaired("\xf0\x9f\x8e"sv,   "???"sv);
}

TEST_CASE("UTF8: repair mixed invalid-valid clusters")
{
	/* a single bad byte at every position */
	CheckRepaired("\xfe" "abc"sv,         "?abc"sv);
	CheckRepaired("a\xfe" "bc"sv,         "a?bc"sv);
	CheckRepaired("ab\xfe" "c"sv,         "ab?c"sv);
	CheckRepaired("abc\xfe"sv,            "abc?"sv);

	/* truncated leader at every position */
	CheckRepaired("\xc3" "abc"sv,         "?abc"sv);
	CheckRepaired("a\xc3" "bc"sv,         "a?bc"sv);
	CheckRepaired("ab\xc3" "c"sv,         "ab?c"sv);
	CheckRepaired("abc\xc3"sv,            "abc?"sv);

	/* cluster of bad bytes surrounded by valid text */
	CheckRepaired("OK \xff\xfe\xfd END"sv,  "OK ??? END"sv);

	/* valid sequence – bad bytes – another valid sequence */
	CheckRepaired("\xc3\xa9\xcf\x80\xfe\xc3\xa9"sv,
		      "\xc3\xa9\xcf\x80?\xc3\xa9"sv);
}

TEST_CASE("UTF8: repair all-invalid strings of lengths 1 through 4")
{
	CheckRepaired("\xfe"sv,              "?"sv);
	CheckRepaired("\xfe\xff"sv,          "??"sv);
	CheckRepaired("\xfe\xff\xfe"sv,      "???"sv);
	CheckRepaired("\xfe\xff\xfe\xff"sv,  "????"sv);
}

TEST_CASE("UTF8: repair fast path for strings with embedded NUL and valid multi-byte")
{
	/* NUL byte is valid UTF-8 (ASCII) → fast path */
	CheckValid(std::string_view{"a\0b", 3});
	CheckValid(std::string_view{"\0\0", 2});

	/* multiple valid multi-byte sequences between ASCII */
	CheckValid("Hello \xc3\xa9\xcf\x80 World!"sv);        /* éπ */
	CheckValid("\xc3\xa9\xe2\x82\xac\xf0\x9f\x8e\xb5"sv); /* é€🎵 */
}

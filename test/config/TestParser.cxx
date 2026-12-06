// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "config/Parser.hxx"
#include "util/ByteSizes.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

#include <limits.h> // for SIZE_MAX

using namespace std::chrono_literals;

namespace {

/**
 * Run a parser on a hostile string and report whether it escaped with
 * something that is not a std::exception.
 */
template<typename F>
static bool
EscapesAsForeignException(const char *value, F &&parse)
{
	try {
		parse(value);
	} catch (const std::exception &) {
		/* this is the documented failure mode of every parser
		   in this file */
	} catch (...) {
		return true;
	}

	return false;
}

} // anonymous namespace

TEST_CASE("ConfigParser: Bool")
{
	CHECK(ParseBool("yes"));
	CHECK(ParseBool("true"));
	CHECK(ParseBool("1"));
	CHECK(ParseBool("YES"));
	CHECK(ParseBool("True"));

	CHECK_FALSE(ParseBool("no"));
	CHECK_FALSE(ParseBool("false"));
	CHECK_FALSE(ParseBool("0"));
	CHECK_FALSE(ParseBool("NO"));
	CHECK_FALSE(ParseBool("False"));

	CHECK_THROWS_AS(ParseBool(""), std::runtime_error);
	CHECK_THROWS_AS(ParseBool("2"), std::runtime_error);
	CHECK_THROWS_AS(ParseBool("y"), std::runtime_error);
	CHECK_THROWS_AS(ParseBool("on"), std::runtime_error);
	CHECK_THROWS_AS(ParseBool("yes "), std::runtime_error);
}

TEST_CASE("ConfigParser: Unsigned")
{
	CHECK(ParseUnsigned("0") == 0U);
	CHECK(ParseUnsigned("1") == 1U);
	CHECK(ParseUnsigned("4294967295") == 4294967295U);

	CHECK_THROWS_AS(ParseUnsigned(""), std::runtime_error);
	CHECK_THROWS_AS(ParseUnsigned("-1"), std::runtime_error);
	CHECK_THROWS_AS(ParseUnsigned("abc"), std::runtime_error);
	CHECK_THROWS_AS(ParseUnsigned("1x"), std::invalid_argument);
	CHECK_THROWS_AS(ParseUnsigned("1.5"), std::invalid_argument);
	CHECK_THROWS_AS(ParseUnsigned("99999999999999999999"),
			std::runtime_error);
}

TEST_CASE("ConfigParser: Positive")
{
	CHECK(ParsePositive("1") == 1U);
	CHECK(ParsePositive("42") == 42U);
	CHECK(ParsePositive("4294967295") == 4294967295U);

	CHECK_THROWS_AS(ParsePositive("0"), std::runtime_error);
	CHECK_THROWS_AS(ParsePositive("-1"), std::system_error);
	CHECK_THROWS_AS(ParsePositive(""), std::runtime_error);
	CHECK_THROWS_AS(ParsePositive("abc"), std::runtime_error);
	CHECK_THROWS_AS(ParsePositive("1x"), std::invalid_argument);
	CHECK_THROWS_AS(ParsePositive("99999999999999999999"),
			std::system_error);
}

/* The expected values of the two Double cases are all exactly
   representable, so doctest's plain == is enough; doctest 2.5.3 has no
   CHECK_DOUBLE_EQ (nor CHECK_NEAR) to port EXPECT_DOUBLE_EQ onto. */
TEST_CASE("ConfigParser: Double")
{
	CHECK(ParseDouble("0") == 0.0);
	CHECK(ParseDouble("1.5") == 1.5);
	CHECK(ParseDouble("-2.25") == -2.25);
	CHECK(ParseDouble("1e3") == 1000.0);

	CHECK_THROWS_AS(ParseDouble(""), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("abc"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("1.5x"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("1.5 "), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("1e999"), std::system_error);
	CHECK_THROWS_AS(ParseDouble("-1e999"), std::system_error);
}

TEST_CASE("ConfigParser: Double syntax")
{
	CHECK(ParseDouble("+1.5") == 1.5);
	CHECK(ParseDouble(".5") == 0.5);
	CHECK(ParseDouble("-.5") == -0.5);

	CHECK_THROWS_AS(ParseDouble("inf"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("-inf"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("+INF"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("infinity"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("nan"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("-NaN"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("nan(1)"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble(" 1"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("-"), std::runtime_error);
	CHECK_THROWS_AS(ParseDouble("."), std::runtime_error);
}

TEST_CASE("ConfigParser: Size")
{
	CHECK(ParseSize("0") == 0U);
	CHECK(ParseSize("42") == 42U);

	CHECK(ParseSize("1k") == KIBI);
	CHECK(ParseSize("1K") == KIBI);
	CHECK(ParseSize("2KB") == 2 * KIBI);
	CHECK(ParseSize("3M") == 3 * MEBI);
	CHECK(ParseSize("3MB") == 3 * MEBI);
	CHECK(ParseSize("1G") == GIBI);
	CHECK(ParseSize("1GB") == GIBI);
	CHECK(ParseSize("4 M") == 4 * MEBI);

	CHECK_THROWS_AS(ParseSize(""), std::runtime_error);
	CHECK_THROWS_AS(ParseSize("abc"), std::runtime_error);
	CHECK_THROWS_AS(ParseSize("1x"), std::runtime_error);
	CHECK_THROWS_AS(ParseSize("1m"), std::runtime_error);
	CHECK_THROWS_AS(ParseSize("1g"), std::runtime_error);
	CHECK_THROWS_AS(ParseSize("1b"), std::runtime_error);
	CHECK_THROWS_AS(ParseSize("1MiB"), std::runtime_error);
	CHECK_THROWS_AS(ParseSize("1KBx"), std::runtime_error);
	CHECK_THROWS_AS(ParseSize("1BB"), std::runtime_error);

	/* Added by this port: only an upper-case 'B' is swallowed as
	   "byte", so the upper-case suffix unit is optional while the
	   lower-case one is not - "1KB" parses and "1kb" does not. */
	CHECK_THROWS_AS(ParseSize("1kb"), std::runtime_error);
}

TEST_CASE("ConfigParser: Size default factor")
{
	/* the default factor applies only if there is no suffix */
	CHECK(ParseSize("2", KIBI) == 2 * KIBI);
	CHECK(ParseSize("2K", MEBI) == 2 * KIBI);
	CHECK(ParseSize("2M", KIBI) == 2 * MEBI);
}

TEST_CASE("ConfigParser: Size overflow")
{
	const auto too_large = std::to_string(SIZE_MAX) + "0";
	CHECK_THROWS_AS(ParseSize(too_large.c_str()), std::runtime_error);

	const auto max_k = std::to_string(SIZE_MAX / KIBI);
	CHECK(ParseSize((max_k + "K").c_str()) == SIZE_MAX / KIBI * KIBI);

	const auto too_large_k = std::to_string(SIZE_MAX / KIBI + 1) + "K";
	CHECK_THROWS_AS(ParseSize(too_large_k.c_str()), std::runtime_error);

	const auto too_large_m = std::to_string(SIZE_MAX / MEBI + 1) + "M";
	CHECK_THROWS_AS(ParseSize(too_large_m.c_str()), std::runtime_error);

	const auto too_large_g = std::to_string(SIZE_MAX / GIBI + 1) + "G";
	CHECK_THROWS_AS(ParseSize(too_large_g.c_str()), std::runtime_error);

	CHECK(ParseSize(max_k.c_str(), KIBI) == SIZE_MAX / KIBI * KIBI);

	const auto too_large_default = std::to_string(SIZE_MAX / KIBI + 1);
	CHECK_THROWS_AS(ParseSize(too_large_default.c_str(), KIBI),
			std::runtime_error);
}

TEST_CASE("ConfigParser: Duration")
{
	CHECK(ParseDuration("0") == std::chrono::steady_clock::duration::zero());
	CHECK(ParseDuration("1") == 1s);
	CHECK(ParseDuration("60") == 1min);

	CHECK_THROWS_AS(ParseDuration(""), std::runtime_error);
	CHECK_THROWS_AS(ParseDuration("abc"), std::runtime_error);
	CHECK_THROWS_AS(ParseDuration("1.5"), std::invalid_argument);
	CHECK_THROWS_AS(ParseDuration("1s"), std::invalid_argument);

	/* Added by this port: unlike every other numeric setting, the
	   seconds here are parsed as a signed integer, so a negative
	   duration is accepted. */
	CHECK(ParseDuration("-1") == -1s);
}

TEST_CASE("ConfigParser: Duration overflow")
{
	using std::chrono::duration_cast;
	using std::chrono::seconds;
	using Duration = std::chrono::steady_clock::duration;

	const auto max_s = duration_cast<seconds>(Duration::max()).count();
	CHECK(ParseDuration(std::to_string(max_s).c_str()) == seconds{max_s});

	const auto min_s = duration_cast<seconds>(Duration::min()).count();
	CHECK(ParseDuration(std::to_string(min_s).c_str()) == seconds{min_s});

	CHECK_THROWS_AS(ParseDuration(std::to_string(max_s + 1).c_str()),
			std::system_error);
	CHECK_THROWS_AS(ParseDuration(std::to_string(min_s - 1).c_str()),
			std::system_error);
	CHECK_THROWS_AS(ParseDuration("9223372036854775807"),
			std::system_error);
	CHECK_THROWS_AS(ParseDuration("-9223372036854775808"),
			std::system_error);
}

/* Added by this port: the suite only held hand-picked strings, so a
   parser escaping with something outside std::exception (or not
   returning at all) would have been found only by a crash in the
   field.  Deterministic: the seed is fixed, so a failure is
   reproducible line for line. */
TEST_CASE("ConfigParser: hostile input never escapes as a foreign exception")
{
	static constexpr std::string_view alphabet
		= "0123456789.-+xkKMGBb eE\t\"'";

	std::uint32_t r = 20261206U;
	for (unsigned n = 0; n < 5000; ++n) {
		std::string value;
		const unsigned length = r % 9U;
		for (unsigned i = 0; i < length; ++i) {
			r ^= r << 13;
			r ^= r >> 17;
			r ^= r << 5;
			value.push_back(alphabet[(r >> 7) % alphabet.size()]);
		}

		r ^= r << 13;
		r ^= r >> 17;
		r ^= r << 5;

		INFO("value=\"" << value << "\"");
		const char *const s = value.c_str();

		CHECK_FALSE(EscapesAsForeignException(s,
			[](const char *v){ return ParseBool(v); }));
		CHECK_FALSE(EscapesAsForeignException(s,
			[](const char *v){ return ParseUnsigned(v); }));
		CHECK_FALSE(EscapesAsForeignException(s,
			[](const char *v){ return ParsePositive(v); }));
		CHECK_FALSE(EscapesAsForeignException(s,
			[](const char *v){ return ParseDouble(v); }));
		CHECK_FALSE(EscapesAsForeignException(s,
			[](const char *v){ return ParseSize(v); }));
		CHECK_FALSE(EscapesAsForeignException(s,
			[](const char *v){ return ParseDuration(v); }));
	}
}

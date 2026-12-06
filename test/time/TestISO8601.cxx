// SPDX-License-Identifier: BSD-2-Clause
// Copyright CM4all GmbH
// author: Max Kellermann <max.kellermann@ionos.com>

#include "time/ISO8601.hxx"
#include "time/Convert.hxx"

/* ISO8601.hxx only forward-declares StringBuffer, but the return value
   of FormatISO8601() is used by value here */
#include "util/StringBuffer.hxx"

#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <ctime>
#include <stdexcept>
#include <string_view>
#include <utility>

static constexpr struct {
	const char *s;
	time_t t;
	std::chrono::system_clock::duration d;
} parse_tests[] = {
	/* full ISO8601 */
	{ "1970-01-01T00:00:00Z", 0, std::chrono::seconds(1) },
	{ "1970-01-01T00:00:01Z", 1, std::chrono::seconds(1) },
	{ "2019-02-04T16:46:41Z", 1549298801, std::chrono::seconds(1) },
	{ "2018-12-31T23:59:59Z", 1546300799, std::chrono::seconds(1) },
	{ "2019-01-01T00:00:00Z", 1546300800, std::chrono::seconds(1) },

	/* full month */
	{ "1970-01", 0, std::chrono::hours(24 * 31) },
	{ "2019-02", 1548979200, std::chrono::hours(24 * 28) },
	{ "2019-01", 1546300800, std::chrono::hours(24 * 31) },

	/* only date */
	{ "1970-01-01", 0, std::chrono::hours(24) },
	{ "2019-02-04", 1549238400, std::chrono::hours(24) },
	{ "2018-12-31", 1546214400, std::chrono::hours(24) },
	{ "2019-01-01", 1546300800, std::chrono::hours(24) },

	/* date with time zone */
	{ "2019-02-04Z", 1549238400, std::chrono::hours(24) },

	/* without time zone */
	{ "2019-02-04T16:46:41", 1549298801, std::chrono::seconds(1) },

	/* without seconds */
	{ "2019-02-04T16:46", 1549298760, std::chrono::minutes(1) },
	{ "2019-02-04T16:46Z", 1549298760, std::chrono::minutes(1) },

	/* without minutes */
	{ "2019-02-04T16", 1549296000, std::chrono::hours(1) },
	{ "2019-02-04T16Z", 1549296000, std::chrono::hours(1) },

	/* with time zone */
	{ "2019-02-04T16:46:41+02", 1549291601, std::chrono::seconds(1) },
	{ "2019-02-04T16:46:41+0200", 1549291601, std::chrono::seconds(1) },
	{ "2019-02-04T16:46:41+02:00", 1549291601, std::chrono::seconds(1) },
	{ "2019-02-04T16:46:41-0200", 1549306001, std::chrono::seconds(1) },

	/* without field separators */
	{ "19700101T000000Z", 0, std::chrono::seconds(1) },
	{ "19700101T000001Z", 1, std::chrono::seconds(1) },
	{ "20190204T164641Z", 1549298801, std::chrono::seconds(1) },
	{ "19700101", 0, std::chrono::hours(24) },
	{ "20190204", 1549238400, std::chrono::hours(24) },
	{ "20190204T1646", 1549298760, std::chrono::minutes(1) },
	{ "20190204T16", 1549296000, std::chrono::hours(1) },

	/* Added by this port: the month length comes from
	   EndOfMonth(), so a leap February is the interesting row. */
	{ "2020-02", 1580515200, std::chrono::hours(24 * 29) },
	{ "2020-01", 1577836800, std::chrono::hours(24 * 31) },

	/* Added: the largest offset the parser accepts is +13:59; both
	   boundaries of the accepted range, hours and minutes, are
	   checked against the +-13 / 60 limits in ParseTimeZoneOffset. */
	{ "2019-02-04T16:46:41+13", 1549252001, std::chrono::seconds(1) },
	{ "2019-02-04T16:46:41+13:59", 1549248461, std::chrono::seconds(1) },

	/* Added: before the epoch - timegm() must produce a negative
	   time_t and the month path must not underflow. */
	{ "1900-01-01", -2208988800, std::chrono::hours(24) },
	{ "1900-01", -2208988800, std::chrono::hours(24 * 31) },
};

/* The stamps FormatISO8601() is checked against; also the round trip
   input. */
static constexpr std::array format_tests{
	std::pair{time_t{0}, "1970-01-01T00:00:00Z"},
	std::pair{time_t{1}, "1970-01-01T00:00:01Z"},
	std::pair{time_t{-1}, "1969-12-31T23:59:59Z"},
	std::pair{time_t{1549298801}, "2019-02-04T16:46:41Z"},
	std::pair{time_t{1546300799}, "2018-12-31T23:59:59Z"},
};

TEST_CASE("ISO8601: parse")
{
#ifdef _WIN32
	/* ParseISO8601() throws "not implemented on Windows"; the meson
	   suite carried a GTEST_SKIP() for the same reason, and doctest
	   2.5.3 has no SKIP(), so the case announces itself and
	   returns. */
	MESSAGE("ParseISO8601() is not implemented on Windows - skipped");
	return;
#else
	for (const auto &i : parse_tests) {
		INFO("input=\"" << i.s << "\"");

		const auto result = ParseISO8601(i.s);
		CHECK(std::chrono::system_clock::to_time_t(result.first) == i.t);
		CHECK(result.second == i.d);
	}
#endif
}

/* Added by this port: the table above only holds accepted input. */
TEST_CASE("ISO8601: rejects malformed input")
{
#ifdef _WIN32
	MESSAGE("ParseISO8601() is not implemented on Windows - skipped");
	return;
#else
	CHECK_THROWS_AS(ParseISO8601(""), std::invalid_argument);
	CHECK_THROWS_AS(ParseISO8601("not a date"), std::invalid_argument);
	CHECK_THROWS_AS(ParseISO8601("T16:46:41Z"), std::invalid_argument);

	/* time of day: a field separator with nothing behind it */
	CHECK_THROWS_AS(ParseISO8601("2019-02-04T"), std::invalid_argument);
	CHECK_THROWS_AS(ParseISO8601("2019-02-04T16:"), std::invalid_argument);

	/* trailing garbage, including garbage after a "Z" */
	CHECK_THROWS_AS(ParseISO8601("2019-02-04junk"),
			std::invalid_argument);
	CHECK_THROWS_AS(ParseISO8601("2019-02-04T16:46:41Zx"),
			std::invalid_argument);

	/* the offset must be 2 or 4 digits, optionally with a colon */
	CHECK_THROWS_AS(ParseISO8601("2019-02-04T16:46:41+2"),
			std::invalid_argument);
	CHECK_THROWS_AS(ParseISO8601("2019-02-04T16:46:41+026"),
			std::invalid_argument);
	CHECK_THROWS_AS(ParseISO8601("2019-02-04T16:46:41+02:6"),
			std::invalid_argument);

	/* and stay within 13 hours / below 60 minutes */
	CHECK_THROWS_AS(ParseISO8601("2019-02-04T16:46:41+14"),
			std::invalid_argument);
	CHECK_THROWS_AS(ParseISO8601("2019-02-04T16:46:41+02:60"),
			std::invalid_argument);
#endif
}

TEST_CASE("ISO8601: format")
{
	for (const auto &[t, expected] : format_tests) {
		INFO("time_t=" << t);

		/* the time_point overload is GmTime() plus the tm
		   overload, so check both spellings */
		const auto from_tp =
			FormatISO8601(std::chrono::system_clock::from_time_t(t));
		CHECK(std::string_view{from_tp.c_str()} == expected);

		auto tm = GmTime(std::chrono::system_clock::from_time_t(t));
		const auto from_tm = FormatISO8601(tm);
		CHECK(std::string_view{from_tm.c_str()} == expected);
	}
}

/* Added by this port: nothing in the meson suite ever called
   FormatISO8601(), so the producer and the parser were never compared. */
TEST_CASE("ISO8601: parsing a formatted stamp is the identity")
{
#ifdef _WIN32
	MESSAGE("ParseISO8601() is not implemented on Windows - skipped");
	return;
#else
	for (const auto &[t, expected] : format_tests) {
		INFO("time_t=" << t);

		const auto formatted =
			FormatISO8601(std::chrono::system_clock::from_time_t(t));
		const auto [parsed, precision] = ParseISO8601(formatted.c_str());

		CHECK(std::chrono::system_clock::to_time_t(parsed) == t);
		CHECK(precision == std::chrono::seconds(1));
	}
#endif
}

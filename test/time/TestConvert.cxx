// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "time/Convert.hxx"

#include <doctest/doctest.h>

#include <chrono>
#include <ctime>

/* struct timeval for ToSteadyClockDuration() */
#include <sys/time.h>

#include <array>

static constexpr time_t times[] = {
	1234567890,
	1580566807,
	1585750807,
	1590934807,
};

TEST_CASE("Time: LocalTime round trip")
{
	/* convert back and forth using local time zone */

	for (const auto t : times) {
		const auto tp = std::chrono::system_clock::from_time_t(t);
		auto tm = LocalTime(tp);
		CHECK(MakeTime(tm) == tp);
	}
}

TEST_CASE("Time: GmTime round trip")
{
	/* convert back and forth using UTC */

	for (const auto t : times) {
		const auto tp = std::chrono::system_clock::from_time_t(t);
		auto tm = GmTime(tp);
		CHECK(std::chrono::system_clock::to_time_t(TimeGm(tm)) == t);
	}
}

/**
 * The round trips above cannot see a broken weekday or day-of-year
 * field: timegm() ignores both, so an inverted value would survive
 * them unnoticed.  Check the fields of one known stamp explicitly.
 */
TEST_CASE("Time: GmTime fills every field")
{
	/* 2019-02-04T16:46:41Z, a Monday, the 35th day of the year */
	const auto tp = std::chrono::system_clock::from_time_t(1549298801);
	const auto tm = GmTime(tp);

	CHECK(tm.tm_sec == 41);
	CHECK(tm.tm_min == 46);
	CHECK(tm.tm_hour == 16);
	CHECK(tm.tm_mday == 4);
	CHECK(tm.tm_mon == 1);
	CHECK(tm.tm_year == 119);
	CHECK(tm.tm_wday == 1);
	CHECK(tm.tm_yday == 34);
	/* UTC never observes daylight saving time */
	CHECK(tm.tm_isdst == 0);
}

TEST_CASE("Time: ToSteadyClockDuration")
{
	struct Case {
		time_t sec;
		suseconds_t usec;
		std::chrono::microseconds expected;
	};

	static constexpr std::array cases{
		Case{0, 0, std::chrono::microseconds{0}},
		Case{0, 1, std::chrono::microseconds{1}},
		Case{0, 999999, std::chrono::microseconds{999999}},
		Case{1, 500000, std::chrono::microseconds{1500000}},
		Case{3600, 0, std::chrono::microseconds{3600000000}},
	};

	for (const auto &i : cases) {
		struct timeval tv;
		tv.tv_sec = i.sec;
		tv.tv_usec = i.usec;

		INFO("tv_sec=" << i.sec << " tv_usec=" << i.usec);
		/* compared across periods: chrono picks the common type,
		   so no duration_cast and no truncation here */
		CHECK(ToSteadyClockDuration(tv) == i.expected);
	}
}

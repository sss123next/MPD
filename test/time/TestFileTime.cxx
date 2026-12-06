// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

/* Windows-only by construction: it needs <tchar.h> and
   WIN32_FILE_ATTRIBUTE_DATA, so test/CMakeLists.txt adds this file to
   the test-time target only when IS_WINDOWS, exactly like the meson
   reference did.  It is therefore NOT compiled by the Linux build that
   this port was verified with. */

#include "time/FileTime.hxx"

#include <doctest/doctest.h>

#include <chrono>
#include <ctime>

#include <sys/stat.h>
#include <tchar.h>

TEST_CASE("Time: FileTimeToChrono")
{
	WIN32_FILE_ATTRIBUTE_DATA data;

	/* REQUIRE, not CHECK: the following lines dereference "data" */
	REQUIRE(GetFileAttributesEx(_T("."), GetFileExInfoStandard, &data));

	const auto tp = FileTimeToChrono(data.ftLastWriteTime);

	struct stat st;
	REQUIRE(stat(".", &st) == 0);

	/* doctest 2.5.3 has no CHECK_NEAR (nor EXPECT_NEAR), so the
	   original EXPECT_NEAR(a, b, 1) becomes an explicit two-sided
	   difference */
	const auto delta =
		std::chrono::system_clock::to_time_t(tp) - st.st_mtime;
	CHECK(delta >= -1);
	CHECK(delta <= 1);

	const auto ft2 = ChronoToFileTime(
		std::chrono::system_clock::from_time_t(st.st_mtime));
	const auto tp2 = FileTimeToChrono(ft2);

	const auto delta2 =
		std::chrono::system_clock::to_time_t(tp2) - st.st_mtime;
	CHECK(delta2 >= -1);
	CHECK(delta2 <= 1);
}

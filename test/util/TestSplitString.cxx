/*
 * Unit tests for src/util/SplitString.hxx
 */

#include "util/SplitString.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <iterator>

/* The bound check is a REQUIRE rather than the original EXPECT_LT: the
   assertion is followed by output[i], and letting the loop run past the
   end of the table after a failure would be undefined behaviour instead
   of a failed test. */

TEST_CASE("SplitString: basic")
{
	constexpr char input[] = "foo.bar";
	const char *const output[] = { "foo", "bar" };
	size_t i = 0;
	for (auto p : SplitString(input, '.')) {
		INFO("index " << i << " part " << p);
		REQUIRE(i < std::size(output));
		CHECK(p == output[i]);
		++i;
	}

	CHECK(std::size(output) == i);
}

TEST_CASE("SplitString: strips surrounding whitespace")
{
	constexpr char input[] = " foo\t.\r\nbar\r\n2";
	const char *const output[] = { "foo", "bar\r\n2" };
	size_t i = 0;
	for (auto p : SplitString(input, '.')) {
		INFO("index " << i << " part " << p);
		REQUIRE(i < std::size(output));
		CHECK(p == output[i]);
		++i;
	}

	CHECK(std::size(output) == i);
}

TEST_CASE("SplitString: strip disabled")
{
	constexpr char input[] = " foo\t.\r\nbar\r\n2";
	const char *const output[] = { " foo\t", "\r\nbar\r\n2" };
	size_t i = 0;
	for (auto p : SplitString(input, '.', false)) {
		INFO("index " << i << " part " << p);
		REQUIRE(i < std::size(output));
		CHECK(p == output[i]);
		++i;
	}

	CHECK(std::size(output) == i);
}

TEST_CASE("SplitString: empty input")
{
	CHECK(SplitString("", '.').empty());
}

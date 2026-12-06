// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/TerminatedArray.hxx"

#include <doctest/doctest.h>

#include <iterator>
#include <string_view>

TEST_CASE("TerminatedArray: pointer array")
{
	const char *const raw_array[] = {"foo", "bar", nullptr};

	TerminatedArray<const char *const, nullptr> array{raw_array};

	/* The elements happen to be strings, so the comparison has to be
	   spelled out as strings: doctest compares two const char * by
	   address unless DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING is set.
	   The iterator comparisons below are pointer comparisons on
	   purpose -- they assert iterator identity. */
	CHECK(std::string_view{*array.begin()} == "foo");
	CHECK(std::string_view{*std::next(array.begin())} == "bar");
	CHECK(std::prev(std::next(array.begin())) == array.begin());
	CHECK(array.begin() != array.end());
	CHECK(std::next(array.begin()) != array.end());
	CHECK(std::next(array.begin(), 2) == array.end());
}

TEST_CASE("TerminatedArray: C string")
{
	const char raw_array[] = "abc";

	TerminatedArray<const char, '\0'> array{raw_array};
	CHECK(*array.begin() == 'a');
	CHECK(*std::next(array.begin()) == 'b');
	CHECK(*std::next(array.begin(), 2) == 'c');

	/* the iterators are const char *, and here the assertion is about
	   the position, not the character behind it -- so the address
	   comparison which doctest performs by default is the wanted one */
	CHECK(std::prev(std::next(array.begin())) == array.begin());
	CHECK(array.begin() != array.end());
	CHECK(std::next(array.begin()) != array.end());
	CHECK(std::next(array.begin(), 2) != array.end());
	CHECK(std::next(array.begin(), 3) == array.end());
}

// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/TemplateString.hxx"

#include <doctest/doctest.h>

#include <string_view>

TEST_CASE("TemplateString: from char")
{
	using namespace TemplateString;
	static constexpr auto result = FromChar('?');
	static_assert(result.size == 1);
	/* the buffer converts to const char *, which doctest would compare
	   by address; ask for a view explicitly to compare the text */
	CHECK(std::string_view{result} == "?");
}

TEST_CASE("TemplateString: from literal")
{
	using namespace TemplateString;
	static constexpr auto result = FromLiteral("foobar");
	static_assert(result.size == 6);
	CHECK(std::string_view{result} == "foobar");
}

TEST_CASE("TemplateString: concat")
{
	using namespace TemplateString;
	static constexpr auto foo = Concat('f', 'o', 'o');
	static_assert(foo.size == 3);
	CHECK(std::string_view{foo} == "foo");

	static constexpr auto bar = Concat('b', 'a', 'r');
	static constexpr auto foobar = Concat(foo, bar);
	static_assert(foobar.size == 6);
	CHECK(std::string_view{foobar} == "foobar");
}

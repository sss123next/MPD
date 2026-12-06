// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "io/BufferedReader.hxx"
#include "io/ConcatReader.hxx"
#include "io/Reader.hxx"
#include "util/ByteSizes.hxx"
#include "util/SpanCast.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string_view>

using std::string_view_literals::operator""sv;

namespace {

/**
 * doctest compares a #const char* by address unless
 * DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING is defined, so the text of a line
 * is compared as #std::string_view.
 */
constexpr std::string_view
ToStringView(const char *p) noexcept
{
	return p != nullptr ? std::string_view{p} : "<null>"sv;
}

/**
 * A #Reader which produces the specified number of bytes.
 */
class FillReader final : public Reader {
	std::size_t remaining;

	const std::byte value;

public:
	[[nodiscard]]
	explicit FillReader(std::size_t count, std::byte _value) noexcept
		:remaining(count), value(_value) {}

	std::size_t Read(std::span<std::byte> dest) override {
		if (dest.size() > remaining) {
			dest = dest.first(remaining);
			remaining = 0;
		} else
			remaining -= dest.size();

		std::fill(dest.begin(), dest.end(), value);
		return dest.size();
	}
};

/**
 * A #Reader which copies from the specified buffer.
 */
class CopyReader final : public Reader {
	std::span<const std::byte> src;

public:
	[[nodiscard]]
	explicit CopyReader(std::span<const std::byte> _src) noexcept
		:src(_src) {}

	std::size_t Read(std::span<std::byte> dest) override {
		const std::size_t n = std::min(src.size(), dest.size());
		std::copy_n(src.begin(), n, dest.begin());
		src = src.subspan(n);
		return n;
	}
};

} // namespace

TEST_CASE("[io] BufferedReader: a line longer than the buffer")
{
	FillReader fill{1_MiB, std::byte{'x'}};
	CopyReader copy{AsBytes("\n"sv)};
	ConcatReader reader{fill, copy};
	BufferedReader buffered{reader};

	/* this must not be mistaken for the end of the file */
	CHECK_THROWS_AS(buffered.ReadLine(), std::runtime_error);
}

TEST_CASE("[io] BufferedReader: short lines")
{
	FillReader fill{7, std::byte{'x'}};
	CopyReader copy{AsBytes("\nyyy\nzz"sv)};
	ConcatReader reader{fill, copy};
	BufferedReader buffered{reader};

	/* the first line ends exactly where the two readers are glued
	   together */
	const char *line = buffered.ReadLine();
	REQUIRE(line != nullptr);
	CHECK(ToStringView(line) == "xxxxxxx");

	line = buffered.ReadLine();
	REQUIRE(line != nullptr);
	CHECK(ToStringView(line) == "yyy");

	line = buffered.ReadLine();
	REQUIRE(line != nullptr);
	CHECK(ToStringView(line) == "zz");

	/* the last piece had no newline: it is a line of its own, and only
	   after it comes the end of file */
	CHECK(buffered.ReadLine() == nullptr);
}

TEST_CASE("[io] BufferedReader: the line counter")
{
	/*
	 * New: the meson reference (test/io/meson.build before 174a842fc) had
	 * no case for GetLineNumber(), which is what lets a client say "line
	 * 7" in an error message -- including the line that ends at end of
	 * file without a newline, the one the class handles separately.
	 */
	CopyReader copy{AsBytes("one\ntwo\nthree"sv)};
	BufferedReader buffered{copy};

	CHECK(buffered.GetLineNumber() == 0U);

	const char *line = buffered.ReadLine();
	REQUIRE(line != nullptr);
	CHECK(ToStringView(line) == "one");
	CHECK(buffered.GetLineNumber() == 1U);

	/* the pointer refers into the internal buffer, so read the next line
	   only after the previous one has been compared */
	line = buffered.ReadLine();
	REQUIRE(line != nullptr);
	CHECK(ToStringView(line) == "two");
	CHECK(buffered.GetLineNumber() == 2U);

	line = buffered.ReadLine();
	REQUIRE(line != nullptr);
	CHECK(ToStringView(line) == "three");
	CHECK(buffered.GetLineNumber() == 3U);

	CHECK(buffered.ReadLine() == nullptr);
	CHECK(buffered.GetLineNumber() == 3U);
}

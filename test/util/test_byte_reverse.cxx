// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "util/ByteReverse.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

/* All four cases compare text, so both operands are turned into views:
   doctest compares two const char * by address, which would make these
   assertions vacuous.  The destination arrays are static, hence the byte
   past the last reversed group is zero and the strlen-based view ends
   where the caller's string does. */

TEST_CASE("ByteReverse: group of two")
{
	alignas(uint16_t) static const char src[] = "123456";
	static const char result[] = "214365";
	alignas(uint16_t) static uint8_t dest[std::size(src)];

	reverse_bytes(dest, (const uint8_t *)src,
		      (const uint8_t *)(src + std::size(src) - 1), 2);
	CHECK(std::string_view{result} == std::string_view{(const char *)dest});
}

TEST_CASE("ByteReverse: group of three")
{
	static const char src[] = "123456";
	static const char result[] = "321654";
	static uint8_t dest[std::size(src)];

	reverse_bytes(dest, (const uint8_t *)src,
		      (const uint8_t *)(src + std::size(src) - 1), 3);
	CHECK(std::string_view{result} == std::string_view{(const char *)dest});
}

TEST_CASE("ByteReverse: group of four")
{
	alignas(uint32_t) static const char src[] = "12345678";
	static const char result[] = "43218765";
	alignas(uint32_t) static uint8_t dest[std::size(src)];

	reverse_bytes(dest, (const uint8_t *)src,
		      (const uint8_t *)(src + std::size(src) - 1), 4);
	CHECK(std::string_view{result} == std::string_view{(const char *)dest});
}

TEST_CASE("ByteReverse: group of five")
{
	static const char src[] = "1234567890";
	static const char result[] = "5432109876";
	static uint8_t dest[std::size(src)];

	reverse_bytes(dest, (const uint8_t *)src,
		      (const uint8_t *)(src + std::size(src) - 1), 5);
	CHECK(std::string_view{result} == std::string_view{(const char *)dest});
}

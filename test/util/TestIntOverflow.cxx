// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/IntOverflow.hxx"

#include <doctest/doctest.h>

#include <cstdint>

#include <limits.h> // for UINT_MAX

TEST_CASE("IntOverflow: Add")
{
	unsigned result;

	CHECK_FALSE(AddOverflow(0U, 0U, result));
	CHECK(result == 0U);

	CHECK_FALSE(AddOverflow(0U, 1U, result));
	CHECK(result == 1U);

	CHECK_FALSE(AddOverflow(1U, 0U, result));
	CHECK(result == 1U);

	CHECK_FALSE(AddOverflow(1U, 2U, result));
	CHECK(result == 3U);

	CHECK_FALSE(AddOverflow(UINT_MAX, 0U, result));
	CHECK(result == UINT_MAX);

	CHECK_FALSE(AddOverflow(UINT_MAX - 1U, 1U, result));
	CHECK(result == UINT_MAX);

	CHECK_FALSE(AddOverflow(UINT_MAX - 1024U, 1024U, result));
	CHECK(result == UINT_MAX);

	CHECK(AddOverflow(UINT_MAX - 1000U, 1024U, result));
	CHECK(result == 23U);

	CHECK_FALSE(AddOverflow(UINT_MAX / 2U, UINT_MAX / 2U, result));
	CHECK(result == UINT_MAX / 2U * 2U);

	CHECK_FALSE(AddOverflow(UINT_MAX / 2U, UINT_MAX / 2U + 1, result));
	CHECK(result == UINT_MAX / 2U * 2U + 1);

	CHECK(AddOverflow(UINT_MAX, 1U, result));
	CHECK(result == 0U);

	CHECK(AddOverflow(UINT_MAX, 2U, result));
	CHECK(result == 1U);

	CHECK(AddOverflow(UINT_MAX, UINT_MAX, result));
	CHECK(result == UINT_MAX - 1U);

	CHECK(AddOverflow(UINT_MAX / 2U, UINT_MAX, result));
	CHECK(result == UINT_MAX / 2U - 1U);

	CHECK(AddOverflow(UINT_MAX, UINT_MAX / 2U, result));
	CHECK(result == UINT_MAX / 2U - 1U);
}

TEST_CASE("IntOverflow: Multiply")
{
	unsigned result;

	CHECK_FALSE(MultiplyOverflow(0U, 0U, result));
	CHECK(result == 0U);

	CHECK_FALSE(MultiplyOverflow(0U, UINT_MAX, result));
	CHECK(result == 0U);

	CHECK_FALSE(MultiplyOverflow(UINT_MAX, 0U, result));
	CHECK(result == 0U);

	CHECK_FALSE(MultiplyOverflow(1U, UINT_MAX, result));
	CHECK(result == UINT_MAX);

	CHECK_FALSE(MultiplyOverflow(UINT_MAX, 1U, result));
	CHECK(result == UINT_MAX);

	CHECK_FALSE(MultiplyOverflow(3U, 7U, result));
	CHECK(result == 21U);

	CHECK_FALSE(MultiplyOverflow(UINT_MAX / 2U, 2U, result));
	CHECK(result == UINT_MAX - 1U);

	CHECK(MultiplyOverflow(UINT_MAX / 2U + 1U, 2U, result));
	CHECK(result == 0U);

	CHECK(MultiplyOverflow(UINT_MAX, 2U, result));
	CHECK(result == UINT_MAX - 1U);

	CHECK(MultiplyOverflow(UINT_MAX, UINT_MAX, result));
	CHECK(result == 1U);

	/* 0xffff * 0x10001 == 0xffffffff */
	CHECK_FALSE(MultiplyOverflow(0xffffU, 0x10001U, result));
	CHECK(result == 0xffffffffU);

	/* 0x10000 * 0x10000 == 2^32 */
	CHECK(MultiplyOverflow(0x10000U, 0x10000U, result));
	CHECK(result == 0U);

	/* types smaller than int are promoted in a naive
	   multiplication */
	uint16_t result16;

	CHECK_FALSE(MultiplyOverflow<uint16_t>(0xff, 0x101, result16));
	CHECK(result16 == 0xffff);

	CHECK(MultiplyOverflow<uint16_t>(0xffff, 0xffff, result16));
	CHECK(result16 == 1);
}

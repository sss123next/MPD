// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for HugeArray of src/memory/HugeArray.hxx.
 *
 * Two properties of the page allocation it wraps are easy to get wrong
 * and are asserted here: size() counts the elements of the rounded-up
 * allocation rather than the number which was asked for, and the move
 * assignment is a swap rather than a release, so the moved-from object
 * ends up owning the buffer which the target used to hold.
 *
 * Deliberately NOT asserted, because it does not compile: the null
 * comparisons and the move constructor.  HugeArray.hxx compares its
 * std::span member with nullptr in operator== and operator!=, and the move
 * constructor does std::exchange(other.buffer, nullptr).  std::span has no
 * comparison with nullptr, no comparison with another span, and no
 * assignment from nullptr, so all four members are a compile error the
 * moment anything instantiates them - measured with gcc 16.2.0 in
 * -std=c++23 on isolated repros of each, and again through this test file
 * before they were removed from it.  MPD never instantiates them, which is
 * why the production build stays green.  The empty state is therefore
 * observed through size() and the span conversion, which do work.
 */

#include "memory/HugeArray.hxx"
#include "system/PageSize.hxx"

#include <doctest/doctest.h>

#include <cstdint>
#include <new>
#include <span>

namespace {

using size_type = std::size_t;

static const size_type page_size = sysconf(_SC_PAGESIZE);

/**
 * HugeArray has no data(), and its comparison with nullptr does not
 * compile, so the address of the buffer is taken through the span
 * conversion which the class does provide.
 */
static const uint32_t *
DataOf(const HugeArray<uint32_t> &array)
{
	return static_cast<std::span<const uint32_t>>(array).data();
}

} // namespace

TEST_CASE("[memory] HugeArray is empty until allocated")
{
	HugeArray<uint32_t> array;
	CHECK(DataOf(array) == nullptr);
	CHECK(array.size() == 0);

	HugeArray<uint32_t> source{1};
	CHECK(DataOf(source) != nullptr);
	CHECK(source.size() == page_size / sizeof(uint32_t));

	/* assigning an empty array over an allocated one moves the buffer out
	   of the source rather than releasing anything: the source ends up
	   with the empty span the target had */
	array = std::move(source);
	CHECK(DataOf(array) != nullptr);
	CHECK(array.size() == page_size / sizeof(uint32_t));
	CHECK(DataOf(source) == nullptr);
	CHECK(source.size() == 0);
}

TEST_CASE("[memory] HugeArray size is the page-rounded allocation")
{
	/* four bytes are asked for, a whole page comes back */
	HugeArray<uint32_t> one{1};
	CHECK(one.size() == page_size / sizeof(uint32_t));

	/* for anything bigger the same rule applies: the element count of the
	   byte length which was rounded up to a page boundary */
	HugeArray<uint32_t> many{2000};
	CHECK(many.size() == AlignToPageSize(2000 * sizeof(uint32_t)) / sizeof(uint32_t));
	CHECK(many.size() >= 2000);

	/* the rounding is in bytes, so the element type decides the count */
	HugeArray<uint16_t> halves{1};
	CHECK(halves.size() == page_size / sizeof(uint16_t));
}

TEST_CASE("[memory] HugeArray of nothing throws")
{
	/* the length reaches HugeAllocate() as zero and the mapping is
	   refused there - see TestHugeAllocator.cxx for why */
	CHECK_THROWS_AS([]{ HugeArray<uint32_t> array{0}; (void)array; }(),
			std::bad_alloc);
}

TEST_CASE("[memory] HugeArray element access")
{
	HugeArray<uint32_t> array{8};
	REQUIRE(array.size() >= 8);

	array.front() = 11;
	array.back() = 22;
	array[3] = 33;

	CHECK(array.front() == 11);
	CHECK(array.back() == 22);
	CHECK(array[3] == 33);
	CHECK(&array.back() == &array[array.size() - 1]);

	/* it is a span: iteration and the implicit conversion both work */
	size_type sum = 0;
	for (const uint32_t value : array)
		sum += value;
	CHECK(sum == 11 + 22 + 33);

	const std::span<const uint32_t> view = array;
	CHECK(view.size() == array.size());
	CHECK(view.data() == DataOf(array));
	CHECK(view.size() == page_size / sizeof(uint32_t));

	array.Populate();
	array.Discard();
	CHECK(array.size() == page_size / sizeof(uint32_t));
	CHECK(DataOf(array) != nullptr);
}

TEST_CASE("[memory] HugeArray move assignment is a swap")
{
	HugeArray<uint32_t> a{1}, b{1};
	uint32_t *const pa = &a.front();
	uint32_t *const pb = &b.front();
	CHECK(pa != pb);

	a = std::move(b);
	CHECK(&a.front() == pb);

	/* the buffer which a held is not released, it is handed over instead,
	   so both allocations survive and each object still owns exactly one
	   - a caller which reuses a and expects it to be empty is wrong */
	CHECK(&b.front() == pa);
	CHECK(a.size() == page_size / sizeof(uint32_t));
	CHECK(b.size() == page_size / sizeof(uint32_t));

	a.SetName("mpd-test");
	a.ForkCow(false);
}

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for the page allocator wrapper of src/memory/HugeAllocator.cxx.
 *
 * The one contract which everything else in this area rests on is that an
 * allocation comes back with its length already rounded up to a whole
 * number of pages: HugeFree() has no bookkeeping of its own and recovers
 * the length from the span it is handed.  The rounding helper is asserted
 * first because its corner case is what makes HugeAllocate(0) throw -
 * RoundUpToPowerOfTwo(0, page) wraps to 0, mmap() rejects length 0, and
 * that is the error path rather than a surprise.
 */

#include "memory/HugeAllocator.hxx"
#include "system/PageSize.hxx"

#include <doctest/doctest.h>

#include <cstdint>
#include <new>

namespace {

static const std::size_t page_size = sysconf(_SC_PAGESIZE);

/** Says which byte value is expected at a given offset. */
using ByteSeq = unsigned char (*)(std::size_t i) noexcept;

static unsigned char
IndexAsByte(std::size_t i) noexcept
{
	return (unsigned char)i;
}

template<unsigned char value>
static unsigned char
ConstantByte(std::size_t) noexcept
{
	return value;
}

/**
 * Compares an allocation byte by byte but reports the result as one
 * number - the offset of the first difference, or the length when all of
 * them match.  An allocation is a page at the very least, and one
 * assertion per byte would bury the report of a real failure.
 */
static std::size_t
FirstMismatch(const std::span<std::byte> &p, ByteSeq seq) noexcept
{
	for (std::size_t i = 0; i < p.size(); ++i)
		if ((unsigned char)p[i] != seq(i))
			return i;
	return p.size();
}

} // namespace

TEST_CASE("[memory] AlignToPageSize rounds up to whole pages")
{
	REQUIRE(page_size > 0);

	/* a partial page is rounded up, a whole page is left alone */
	CHECK(AlignToPageSize(1) == page_size);
	CHECK(AlignToPageSize(page_size) == page_size);
	CHECK(AlignToPageSize(page_size + 1) == 2 * page_size);
	CHECK(AlignToPageSize(2 * page_size) == 2 * page_size);
	CHECK(AlignToPageSize(3 * page_size - 1) == 3 * page_size);

	/* measured quirk of RoundUpToPowerOfTwo((0 - 1) | (page - 1)) + 1:
	   zero does not round up to a page, it wraps to zero - which is why
	   HugeAllocate(0) below does not hand out an empty span */
	CHECK(AlignToPageSize(0) == 0);
}

TEST_CASE("[memory] HugeAllocate rounds the length up to pages")
{
	{
		const auto p = HugeAllocate(1);
		CHECK(p.size() == page_size);
		CHECK(p.data() != nullptr);
		/* the caller is meant to be able to use that overhead */
		p[0] = std::byte{0x5a};
		p[p.size() - 1] = std::byte{0xa5};
		CHECK((int)p[0] == 0x5a);
		CHECK((int)p[p.size() - 1] == 0xa5);
		CHECK((uintptr_t)p.data() % page_size == 0);
		HugeFree(p);
	}

	{
		const auto p = HugeAllocate(page_size + 1);
		CHECK(p.size() == 2 * page_size);
		HugeFree(p);
	}

	{
		const auto p = HugeAllocate(4 * page_size);
		CHECK(p.size() == 4 * page_size);
		HugeFree(p);
	}
}

TEST_CASE("[memory] HugeAllocate of nothing throws")
{
	/* AlignToPageSize(0) is 0, mmap(2) refuses length 0, and the wrapper
	   reports that the documented way */
	CHECK_THROWS_AS(HugeAllocate(0), std::bad_alloc);
}

TEST_CASE("[memory] the advisory calls leave the allocation alone")
{
	const auto p = HugeAllocate(2 * page_size);

	for (std::size_t i = 0; i < p.size(); ++i)
		p[i] = std::byte{(unsigned char)i};

	/* all four are noexcept and all four may be rejected by the kernel;
	   what must hold either way is that the mapping and its contents
	   survive */
	HugeSetName(p, "mpd-test");
	HugeForkCow(p, false);
	HugeForkCow(p, true);
	HugePopulate(p);

	CHECK(p.size() == 2 * page_size);
	CHECK(FirstMismatch(p, IndexAsByte) == p.size());

	HugeFree(p);
}

TEST_CASE("[memory] HugeDiscard keeps the mapping usable")
{
	const auto p = HugeAllocate(2 * page_size);
	for (std::size_t i = 0; i < p.size(); ++i)
		p[i] = std::byte{0x11};

	HugeDiscard(p);

	/* the documentation is explicit that the contents are undefined
	   afterwards, so nothing is asserted about them - what is asserted
	   is that the allocation still exists and can be written again */
	CHECK(p.data() != nullptr);
	CHECK(p.size() == 2 * page_size);
	for (std::size_t i = 0; i < p.size(); ++i)
		p[i] = std::byte{0x22};
	CHECK(FirstMismatch(p, ConstantByte<0x22>) == p.size());

	HugeFree(p);
}

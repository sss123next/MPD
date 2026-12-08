// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for SparseBuffer of src/memory/SparseBuffer.hxx.
 *
 * This is the decoder's read cache: a huge buffer which remembers which
 * ranges already hold data.  Its API has one asymmetry which is easy to
 * misread and is therefore asserted from both sides here: Read() reports
 * the defined data it can give you, starting past the hole, while Write()
 * hands out the hole itself and stops where defined data begins.  A
 * caller which assumes the two agree would read garbage.
 *
 * The offset of a read is not clamped to the buffer and the map does not
 * know the end of the allocation, which is pinned as a measured gap in
 * the last case rather than worked around.
 */

#include "memory/SparseBuffer.hxx"

#include <doctest/doctest.h>

#include <cstdint>
#include <new>

namespace {

using size_type = std::size_t;

/* Small enough to stay inside the page the allocation is rounded up to,
   so every offset used below is really there. */
static const size_type size = 64;

/** Fills the writable span with a pattern which identifies its offset. */
static void
Fill(std::span<uint32_t> w)
{
	for (size_type i = 0; i < w.size(); ++i)
		w[i] = (uint32_t)(i + 1) * 1000;
}

} // namespace

TEST_CASE("[memory] SparseBuffer starts out empty")
{
	SparseBuffer<uint32_t> buffer{size};

	/* the logical size, not the page-rounded capacity underneath */
	CHECK(buffer.size() == size);

	const auto r = buffer.Read(0);
	CHECK(r.undefined_size == size);
	CHECK(r.defined_buffer.empty());
	CHECK_FALSE(r.HasData());

	/* everything is writable, nothing is readable */
	CHECK(buffer.Write(0).size() == size);

	buffer.SetName("mpd-test");
}

TEST_CASE("[memory] SparseBuffer commits what was written")
{
	SparseBuffer<uint32_t> buffer{size};

	const auto w = buffer.Write(0);
	REQUIRE(w.size() == size);
	Fill(w);

	/* written but not committed: still a hole as far as readers care */
	CHECK_FALSE(buffer.Read(0).HasData());

	buffer.Commit(0, 16);

	const auto r = buffer.Read(0);
	CHECK(r.undefined_size == 0);
	CHECK(r.defined_buffer.size() == 16);
	REQUIRE(r.HasData());
	CHECK(r.defined_buffer[0] == 1000);
	CHECK(r.defined_buffer[15] == 16000);

	/* inside the chunk only its rest is available */
	const auto r2 = buffer.Read(8);
	CHECK(r2.undefined_size == 0);
	CHECK(r2.defined_buffer.size() == 8);
	CHECK(r2.defined_buffer[0] == 9000);

	/* past the chunk it is a hole again, and the writable span is the
	   rest of the buffer rather than the whole of it */
	const auto r3 = buffer.Read(16);
	CHECK(r3.undefined_size == size - 16);
	CHECK(r3.defined_buffer.empty());
	CHECK_FALSE(r3.HasData());
	CHECK(buffer.Write(16).size() == size - 16);
}

TEST_CASE("[memory] SparseBuffer read reaches over a hole to the next chunk")
{
	SparseBuffer<uint32_t> buffer{size};

	const auto w = buffer.Write(0);
	REQUIRE(w.size() == size);
	Fill(w);

	buffer.Commit(0, 16);
	buffer.Commit(40, 48);

	/* the answer is the next chunk, not the data at the offset: a hole
	   of 20, then the chunk at 40 - and Read() does not pretend the two
	   are contiguous */
	const auto r = buffer.Read(20);
	CHECK(r.undefined_size == 20);
	CHECK_FALSE(r.HasData());
	REQUIRE(r.defined_buffer.size() == 8);
	CHECK(r.defined_buffer[0] == 41000);
	CHECK(r.defined_buffer[7] == 48000);

	/* Write() answers the other question and stops at the chunk */
	CHECK(buffer.Write(20).size() == 20);

	/* the two chunks are still two chunks */
	const auto r2 = buffer.Read(0);
	CHECK(r2.undefined_size == 0);
	CHECK(r2.defined_buffer.size() == 16);

	/* closing the hole makes it one chunk which runs to the end */
	buffer.Commit(16, 40);
	const auto r3 = buffer.Read(0);
	CHECK(r3.undefined_size == 0);
	CHECK(r3.defined_buffer.size() == 48);
	CHECK(r3.defined_buffer[0] == 1000);
	CHECK(r3.defined_buffer[47] == 48000);
}

TEST_CASE("[memory] SparseBuffer fully committed has nothing left to write")
{
	SparseBuffer<uint32_t> buffer{size};

	const auto w = buffer.Write(0);
	Fill(w);
	buffer.Commit(0, size);

	CHECK(buffer.size() == size);

	const auto r = buffer.Read(0);
	CHECK(r.undefined_size == 0);
	CHECK(r.defined_buffer.size() == size);
	REQUIRE(r.HasData());
	CHECK(r.defined_buffer[0] == 1000);
	CHECK(r.defined_buffer[size - 1] == size * 1000);

	/* the last byte is still reported as one byte of data */
	const auto r2 = buffer.Read(size - 1);
	CHECK(r2.undefined_size == 0);
	CHECK(r2.defined_buffer.size() == 1);

	/* no hole is left anywhere, so there is nothing to write */
	CHECK(buffer.Write(0).empty());
	CHECK(buffer.Write(size - 1).empty());
}

TEST_CASE("[memory] SparseBuffer of nothing throws")
{
	/* the allocation goes first and it refuses a length of zero, so the
	   map never gets to complain about its own precondition */
	CHECK_THROWS_AS([]{ SparseBuffer<uint32_t> buffer{0}; (void)buffer; }(),
			std::bad_alloc);
}

TEST_CASE("[memory] SparseBuffer commits past its own end")
{
	/* Measured gap, pinned on purpose, and the reason it matters is that
	   SparseBuffer::size() hands this number straight back to its
	   callers as the size of the cache. */
	SparseBuffer<uint32_t> buffer{size};

	buffer.Commit(size - 4, size * 2);

	CHECK(buffer.size() == size * 2);

	/* an offset which was never written now reads as defined data */
	const auto r = buffer.Read(size + 8);
	CHECK(r.undefined_size == 0);
	CHECK(r.defined_buffer.size() == size * 2 - (size + 8));
	CHECK(r.HasData());
}

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for SparseMap of src/memory/SparseBuffer.cxx.
 *
 * This is the bookkeeping behind the decoder cache: it knows which byte
 * ranges of a huge buffer already hold data, so a reader can tell "read
 * this much" from "fetch this much more".  The map starts as a single
 * sentinel entry {size, size} which marks the end of the buffer, and that
 * sentinel is what makes the interesting cases interesting - a commit
 * which reaches the end absorbs it, and Check() then answers from a
 * different branch.
 *
 * The preconditions of this class are real assertions and this build has
 * assertions enabled, so an out-of-range Check() or an inverted Commit()
 * aborts the process instead of returning something.  Nothing is asserted
 * about those here on purpose: they are programming errors, not states.
 */

#include "memory/SparseBuffer.hxx"

#include <doctest/doctest.h>

namespace {

using size_type = std::size_t;

/** Check(offset), spelled out so each expectation says both halves. */
static void
CheckHole(const SparseMap &map, size_type offset, size_type undefined_size,
          size_type defined_size)
{
	const auto c = map.Check(offset);
	INFO("offset=" << offset);
	CHECK(c.undefined_size == undefined_size);
	CHECK(c.defined_size == defined_size);
}

} // namespace

TEST_CASE("[memory] SparseMap starts as one hole")
{
	const SparseMap map{100};

	/* size() is the end offset of the last entry, which is the
	   sentinel the constructor planted */
	CHECK(map.size() == 100);

	/* nothing is defined yet: everything from the offset on is a hole
	   and no data follows it */
	CheckHole(map, 0, 100, 0);
	CheckHole(map, 50, 50, 0);
	CheckHole(map, 99, 1, 0);
}

TEST_CASE("[memory] SparseMap::Commit marks one range")
{
	SparseMap map{100};
	map.Commit(10, 20);
	CHECK(map.size() == 100);

	/* at the start of the chunk: the whole chunk can be read */
	CheckHole(map, 10, 0, 10);

	/* inside the chunk: only its rest can be read */
	CheckHole(map, 15, 0, 5);
	CheckHole(map, 19, 0, 1);

	/* before the very first chunk: a hole up to it, then the chunk */
	CheckHole(map, 0, 10, 10);
	CheckHole(map, 5, 5, 10);

	/* between the chunk and the sentinel: a hole, and the sentinel is
	   an empty chunk, so nothing is defined */
	CheckHole(map, 20, 80, 0);
	CheckHole(map, 25, 75, 0);
	CheckHole(map, 99, 1, 0);
}

TEST_CASE("[memory] SparseMap commits merge when they touch")
{
	SparseMap map{100};

	/* adjacent: end of one equals start of the next */
	map.Commit(10, 20);
	map.Commit(20, 30);
	CheckHole(map, 10, 0, 20);
	CheckHole(map, 0, 10, 20);

	/* and adjacent on the other side too */
	map.Commit(5, 10);
	CheckHole(map, 5, 0, 25);
	CheckHole(map, 0, 5, 25);

	/* overlapping is a commit which extends the chunk */
	map.Commit(15, 40);
	CheckHole(map, 5, 0, 35);

	/* a commit fully inside an existing chunk changes nothing */
	map.Commit(20, 22);
	CHECK(map.size() == 100);
	CheckHole(map, 5, 0, 35);
	CheckHole(map, 40, 60, 0);
}

TEST_CASE("[memory] SparseMap::Commit with a start offset it already knows")
{
	/* A commit whose start offset is already a chunk start does not add
	   an entry, it moves the end of that entry - and only when the new
	   end reaches further, so committing less than what is on record
	   must not shrink the chunk. */
	SparseMap map{100};

	map.Commit(10, 30);
	CheckHole(map, 10, 0, 20);

	/* the same start with a shorter end: the chunk stays as it was */
	map.Commit(10, 20);
	CheckHole(map, 10, 0, 20);
	CHECK(map.size() == 100);

	/* the same start with a longer end: the chunk is extended */
	map.Commit(10, 45);
	CheckHole(map, 10, 0, 35);
	CheckHole(map, 45, 55, 0);
}

TEST_CASE("[memory] SparseMap keeps chunks which a hole separates")
{
	SparseMap map{100};
	map.Commit(10, 20);
	map.Commit(30, 40);

	/* the second commit did not swallow the first, and the hole
	   between them is reported as a hole */
	CheckHole(map, 10, 0, 10);
	CheckHole(map, 30, 0, 10);
	CheckHole(map, 25, 5, 10);
	CheckHole(map, 0, 10, 10);

	/* filling the hole joins them into one chunk */
	map.Commit(20, 30);
	CheckHole(map, 10, 0, 30);
	CheckHole(map, 0, 10, 30);
}

TEST_CASE("[memory] SparseMap::Commit out to the end absorbs the sentinel")
{
	SparseMap map{64};
	map.Commit(0, 64);

	/* the sentinel {64, 64} was empty, so the collapse merged it away
	   and the last entry now ends the map */
	CHECK(map.size() == 64);
	CheckHole(map, 0, 0, 64);

	/* from here Check() has no entry at or after the offset left, which
	   is the branch that reports everything up to the last end as
	   defined */
	CheckHole(map, 32, 0, 32);
	CheckHole(map, 63, 0, 1);

	/* growing the chunk from the middle keeps that true */
	map.Commit(32, 48);
	CheckHole(map, 0, 0, 64);
	CheckHole(map, 40, 0, 24);
}

TEST_CASE("[memory] SparseMap has no notion of the buffer end")
{
	/* Measured gap, pinned on purpose: size() is only the end offset of
	   the last entry, so a commit beyond the buffer does not fail, it
	   moves the reported end.  Callers (SparseBuffer) hand this value
	   straight back from size().  A fix which rejects such a commit has
	   to change this expectation deliberately, not by accident. */
	SparseMap map{64};
	map.Commit(60, 128);
	CHECK(map.size() == 128);
	CheckHole(map, 0, 60, 68);
}

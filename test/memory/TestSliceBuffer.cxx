// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for SliceBuffer of src/memory/SliceBuffer.hxx.
 *
 * This is the fixed-size object pool the decoder list and the player
 * control queue are built on.  Three of its behaviours matter to those
 * users and are asserted here: the capacity is the page-rounded
 * allocation rather than the number asked for, exhaustion is reported by
 * returning a null pointer rather than by throwing, and a freed slice is
 * recycled, which is the whole point of pre-allocating.
 *
 * The destructor asserts that every allocated slice was freed and this
 * build has assertions enabled, so each case below frees what it took.
 */

#include "memory/SliceBuffer.hxx"
#include "system/PageSize.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <new>
#include <vector>

namespace {

using size_type = std::size_t;

static const size_type page_size = sysconf(_SC_PAGESIZE);

/**
 * A payload which says when its destructor ran, so that "Free() really
 * destroys the object" can be asserted.  It is deliberately not trivial:
 * the pool must handle a type which needs construction and destruction.
 */
struct Trackable {
	unsigned *destroyed;
	unsigned id;

	Trackable(unsigned id_, unsigned *destroyed_) noexcept
		:destroyed{destroyed_}, id{id_} {}

	~Trackable() noexcept {
		++*destroyed;
	}
};

static_assert(sizeof(Trackable) == 16);

/* The internal Slice union holds either a next pointer or the value, so
   one slice is as wide as the wider of the two; both are 16 bytes here and
   the capacity of the pool is counted in slices of this width. */
static const size_type slice_size = sizeof(Trackable);

} // namespace

TEST_CASE("[memory] SliceBuffer capacity is the page-rounded allocation")
{
	const SliceBuffer<Trackable> buffer{8};

	/* eight slices were asked for, far more than that fit into a page,
	   and the pool offers all of them */
	CHECK(buffer.GetCapacity() >= 8);
	CHECK(buffer.GetCapacity() == AlignToPageSize(8 * slice_size) / slice_size);
	CHECK(buffer.GetCapacity() == page_size / slice_size);

	/* a buffer of one slice is still a whole page wide */
	const SliceBuffer<Trackable> single{1};
	CHECK(single.GetCapacity() == page_size / slice_size);

	CHECK(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
}

TEST_CASE("[memory] SliceBuffer constructs on allocate and destroys on free")
{
	unsigned destroyed = 0;
	SliceBuffer<Trackable> buffer{4};

	Trackable *a = buffer.Allocate(1, &destroyed);
	Trackable *b = buffer.Allocate(2, &destroyed);
	REQUIRE(a != nullptr);
	REQUIRE(b != nullptr);
	CHECK(a != b);

	/* the constructor arguments are forwarded, the slices are adjacent
	   and one slice_size apart */
	CHECK(a->id == 1);
	CHECK(b->id == 2);
	CHECK((const char *)b - (const char *)a == slice_size);

	CHECK_FALSE(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK(destroyed == 0);

	buffer.Free(a);
	CHECK(destroyed == 1);
	buffer.Free(b);
	CHECK(destroyed == 2);

	CHECK(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
}

TEST_CASE("[memory] SliceBuffer recycles the slice it got back last")
{
	unsigned destroyed = 0;
	SliceBuffer<Trackable> buffer{4};

	Trackable *a = buffer.Allocate(1, &destroyed);
	Trackable *b = buffer.Allocate(2, &destroyed);
	REQUIRE(a != nullptr);
	REQUIRE(b != nullptr);
	const void *const pa = a, *const pb = b;

	buffer.Free(a);
	buffer.Free(b);
	CHECK(destroyed == 2);

	/* the free list is a stack: b went in last, so it comes out first,
	   and nothing new is mapped in the meantime */
	Trackable *c = buffer.Allocate(3, &destroyed);
	Trackable *d = buffer.Allocate(4, &destroyed);
	CHECK((const void *)c == pb);
	CHECK((const void *)d == pa);
	CHECK(c->id == 3);
	CHECK(d->id == 4);

	buffer.Free(c);
	buffer.Free(d);
	CHECK(destroyed == 4);
	CHECK(buffer.empty());
}

TEST_CASE("[memory] SliceBuffer reports exhaustion by returning nothing")
{
	unsigned destroyed = 0;
	SliceBuffer<Trackable> buffer{4};
	const unsigned capacity = buffer.GetCapacity();
	REQUIRE(capacity > 0);

	std::vector<Trackable *> slices;
	slices.reserve(capacity);
	for (unsigned i = 0; i < capacity; ++i) {
		Trackable *t = buffer.Allocate(i, &destroyed);
		REQUIRE(t != nullptr);
		slices.push_back(t);
	}

	CHECK(buffer.IsFull());
	CHECK_FALSE(buffer.empty());

	/* out of slices: the caller is told with a null pointer, which is
	   how the decoder pool decides to refuse a decoder */
	CHECK(buffer.Allocate(999, &destroyed) == nullptr);
	CHECK(buffer.IsFull());
	CHECK(destroyed == 0);

	for (Trackable *t : slices)
		buffer.Free(t);
	CHECK(destroyed == capacity);
	CHECK(buffer.empty());
	CHECK_FALSE(buffer.IsFull());

	/* and the pool is usable again */
	Trackable *t = buffer.Allocate(7, &destroyed);
	CHECK(t != nullptr);
	CHECK(t->id == 7);
	buffer.Free(t);
}

TEST_CASE("[memory] SliceBuffer DiscardMemory rewinds the pool")
{
	unsigned destroyed = 0;
	SliceBuffer<Trackable> buffer{4};

	Trackable *a = buffer.Allocate(1, &destroyed);
	REQUIRE(a != nullptr);
	buffer.Free(a);

	buffer.SetName("mpd-test");
	buffer.PopulateMemory();
	CHECK(buffer.GetCapacity() == page_size / slice_size);
	CHECK(buffer.empty());

	/* it insists on being empty, and then forgets every slice */
	buffer.DiscardMemory();
	CHECK(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK(destroyed == 1);

	/* the next allocation is the first slice again, freshly constructed */
	Trackable *b = buffer.Allocate(9, &destroyed);
	REQUIRE(b != nullptr);
	CHECK((const void *)b == (const void *)a);
	CHECK(b->id == 9);
	buffer.Free(b);
	CHECK(destroyed == 2);
}

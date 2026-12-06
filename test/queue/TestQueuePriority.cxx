// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "queue/Queue.hxx"
#include "song/DetachedSong.hxx"
#include "song/LightSong.hxx"
#include "util/UriPool.hxx"

#include <doctest/doctest.h>

#include <iterator>

/*
 * The meson-era original checked its invariants with assert().  Here they
 * are CHECK()s: an assert() vanishes as soon as the build type defines
 * NDEBUG (CMAKE_BUILD_TYPE=Release does, see the -DNDEBUG in
 * CMAKE_CXX_FLAGS_RELEASE), and then the test only ever compared the
 * handful of EXPECT_EQ() lines it also had.
 */

static void
CheckDescendingPriority(const Queue &queue, unsigned start_order)
{
	REQUIRE(start_order < queue.GetLength());

	uint8_t last_priority = 0xff;
	for (unsigned order = start_order; order < queue.GetLength(); ++order) {
		const unsigned position = queue.OrderToPosition(order);
		const uint8_t priority = queue.items[position].priority;
		CHECK(priority <= last_priority);
		last_priority = priority;
	}
}

TEST_CASE("[queue] Queue: priority in random order")
{
	DetachedSong songs[16] = {
		DetachedSong("0.ogg"),
		DetachedSong("1.ogg"),
		DetachedSong("2.ogg"),
		DetachedSong("3.ogg"),
		DetachedSong("4.ogg"),
		DetachedSong("5.ogg"),
		DetachedSong("6.ogg"),
		DetachedSong("7.ogg"),
		DetachedSong("8.ogg"),
		DetachedSong("9.ogg"),
		DetachedSong("a.ogg"),
		DetachedSong("b.ogg"),
		DetachedSong("c.ogg"),
		DetachedSong("d.ogg"),
		DetachedSong("e.ogg"),
		DetachedSong("f.ogg"),
	};

	/* Queue::Append() interns URIs and asserts that a pool is set
	   (src/queue/Queue.cxx), which the meson-era original could not know
	   about: it was written before URI interning existed and has not been
	   compiled since.  Declared before the queue so that it is destroyed
	   after it (~Queue calls uri_pool->Clear()), exactly like
	   Partition::uri_pool (src/Partition.hxx). */
	UriPool uri_pool;

	Queue queue(32);
	queue.SetUriPool(uri_pool);

	for (unsigned i = 0; i < std::size(songs); ++i)
		queue.Append(DetachedSong(songs[i]), 0);

	CHECK_EQ(unsigned(std::size(songs)), queue.GetLength());

	/* priority=10 for 4 items */

	queue.SetPriorityRange(4, 8, 10, -1);

	queue.random = true;
	queue.ShuffleOrder();
	CheckDescendingPriority(queue, 0);

	for (unsigned i = 0; i < 4; ++i)
		CHECK_GE(queue.PositionToOrder(i), 4u);

	for (unsigned i = 4; i < 8; ++i)
		CHECK_LT(queue.PositionToOrder(i), 4u);

	for (unsigned i = 8; i < std::size(songs); ++i)
		CHECK_GE(queue.PositionToOrder(i), 4u);

	/* priority=50 one more item */

	queue.SetPriorityRange(15, 16, 50, -1);
	CheckDescendingPriority(queue, 0);

	CHECK_EQ(0u, queue.PositionToOrder(15));

	for (unsigned i = 0; i < 4; ++i)
		CHECK_GE(queue.PositionToOrder(i), 4u);

	for (unsigned i = 4; i < 8; ++i) {
		CHECK_GE(queue.PositionToOrder(i), 1u);
		CHECK_LT(queue.PositionToOrder(i), 5u);
	}

	for (unsigned i = 8; i < 15; ++i)
		CHECK_GE(queue.PositionToOrder(i), 5u);

	/* priority=20 for one of the 4 priority=10 items */

	queue.SetPriorityRange(3, 4, 20, -1);
	CheckDescendingPriority(queue, 0);

	CHECK_EQ(1u, queue.PositionToOrder(3));
	CHECK_EQ(0u, queue.PositionToOrder(15));

	for (unsigned i = 0; i < 3; ++i)
		CHECK_GE(queue.PositionToOrder(i), 5u);

	for (unsigned i = 4; i < 8; ++i) {
		CHECK_GE(queue.PositionToOrder(i), 2u);
		CHECK_LT(queue.PositionToOrder(i), 6u);
	}

	for (unsigned i = 8; i < 15; ++i)
		CHECK_GE(queue.PositionToOrder(i), 6u);

	/* priority=20 for another one of the 4 priority=10 items;
	   pass "after_order" (with priority=10) and see if it's moved
	   after that one */

	unsigned current_order = 4;
	const unsigned current_position =
		queue.OrderToPosition(current_order);

	unsigned a_order = 3;
	const unsigned a_position = queue.OrderToPosition(a_order);
	CHECK_EQ(10u, unsigned(queue.items[a_position].priority));
	queue.SetPriority(a_position, 20, current_order);

	current_order = queue.PositionToOrder(current_position);
	CHECK_EQ(3u, current_order);

	a_order = queue.PositionToOrder(a_position);
	CHECK_EQ(4u, a_order);

	CheckDescendingPriority(queue, current_order + 1);

	/* priority=70 for one of the last items; must be inserted
	   right after the current song, before the priority=20 one we
	   just created */

	unsigned b_order = 10;
	const unsigned b_position = queue.OrderToPosition(b_order);
	CHECK_EQ(0u, unsigned(queue.items[b_position].priority));
	queue.SetPriority(b_position, 70, current_order);

	current_order = queue.PositionToOrder(current_position);
	CHECK_EQ(3u, current_order);

	b_order = queue.PositionToOrder(b_position);
	CHECK_EQ(4u, b_order);

	CheckDescendingPriority(queue, current_order + 1);

	/* move the prio=20 item back */

	a_order = queue.PositionToOrder(a_position);
	CHECK_EQ(5u, a_order);
	CHECK_EQ(20u, unsigned(queue.items[a_position].priority));
	queue.SetPriority(a_position, 5, current_order);

	current_order = queue.PositionToOrder(current_position);
	CHECK_EQ(3u, current_order);

	a_order = queue.PositionToOrder(a_position);
	CHECK_EQ(6u, a_order);
}

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for the range arithmetic of src/protocol/RangeArg.hxx.
 *
 * RangeArg is what the protocol exposes as "start:end"; the end is
 * exclusive and 4294967295 means "up to the last item", so the two
 * meanings of that sentinel are asserted here together with the clipping
 * helpers which command handlers rely on.  Everything which is constexpr
 * is also asserted at compile time.
 */

#include "protocol/RangeArg.hxx"

#include <doctest/doctest.h>

#include <limits>

namespace {

constexpr unsigned MAX = std::numeric_limits<unsigned>::max();

} // namespace

TEST_CASE("[protocol] RangeArg construction and queries")
{
	static_assert(RangeArg::Single(3) == RangeArg{3, 4});
	static_assert(RangeArg::OpenEnded(5) == RangeArg{5, MAX});
	static_assert(RangeArg::All() == RangeArg{0, MAX});

	/* doctest 2.5.3 has no CONSTEXPR_CHECK (measured by compiling), so the
	   compile-time assertions are static_assert and the rest is CHECK */
	static_assert(RangeArg::Single(3).Count() == 1);
	static_assert(RangeArg::Single(3).IsWellFormed());
	static_assert(!RangeArg::Single(3).IsEmpty());
	static_assert(!RangeArg::Single(3).IsOpenEnded());
	static_assert(!RangeArg::Single(3).IsAll());
	static_assert(!RangeArg::Single(3).Contains(2));
	static_assert(RangeArg::Single(3).Contains(3));
	static_assert(!RangeArg::Single(3).Contains(4));

	/* the end is exclusive: Single(0) does not contain 1 */
	static_assert(!RangeArg::Single(0).Contains(1));

	static_assert(RangeArg::OpenEnded(5).IsOpenEnded());
	static_assert(!RangeArg::OpenEnded(5).IsAll());
	static_assert(RangeArg::OpenEnded(5).Count() == MAX - 5);
	static_assert(RangeArg::OpenEnded(5).HasAtLeast(1000));
	static_assert(RangeArg::All().IsAll());
	static_assert(RangeArg::All().Count() == MAX);

	const RangeArg open = RangeArg::OpenEnded(5);
	CHECK(open.IsOpenEnded());
	CHECK_FALSE(open.IsAll());
	CHECK(open.Count() == MAX - 5);
	CHECK_FALSE(open.IsEmpty());
	CHECK_FALSE(open.Contains(4));
	CHECK(open.Contains(5));
	CHECK(open.HasAtLeast(1000));

	const RangeArg all = RangeArg::All();
	CHECK(all.IsAll());
	CHECK(all.IsOpenEnded());
	CHECK(all.Contains(0));
	CHECK(all.Count() == MAX);
}

TEST_CASE("[protocol] RangeArg empty and malformed ranges")
{
	static_assert(RangeArg{2, 2}.IsWellFormed());
	static_assert(RangeArg{2, 2}.IsEmpty());
	static_assert(RangeArg{2, 2}.Count() == 0);
	static_assert(RangeArg{2, 2}.HasAtLeast(0));
	static_assert(!RangeArg{2, 2}.HasAtLeast(1));

	/* inverted: not well-formed, and IsEmpty() counts it as empty */
	static_assert(!RangeArg{5, 3}.IsWellFormed());
	static_assert(RangeArg{5, 3}.IsEmpty());
	static_assert(!RangeArg{5, 3}.HasAtLeast(0));
	static_assert(!RangeArg{5, 3}.Contains(4));

	/* Count() on a malformed range is meaningless, HasAtLeast() is the
	   documented way to ask about one - and its arithmetic is unsigned, so
	   a huge request wraps around and answers "yes"; pinned here because a
	   caller which trusts it on a malformed range gets that answer */
	CHECK(RangeArg{5, 3}.HasAtLeast(MAX - 3));
}

TEST_CASE("[protocol] RangeArg clipping")
{
	/* ClipRelaxed() never fails: it moves both bounds inside count */
	{
		RangeArg r{2, 100};
		r.ClipRelaxed(10);
		CHECK(r == RangeArg{2, 10});
	}
	{
		RangeArg r{100, 200};
		r.ClipRelaxed(10);
		CHECK(r == RangeArg{10, 10});
	}
	{
		RangeArg r = RangeArg::All();
		r.ClipRelaxed(5);
		CHECK(r == RangeArg{0, 5});
	}
	{
		RangeArg r{0, 0};
		r.ClipRelaxed(5);
		CHECK(r == RangeArg{0, 0});
	}

	/* CheckClip() reports a start beyond the end of the list but keeps
	   an open-ended range usable by clipping it */
	{
		RangeArg r = RangeArg::OpenEnded(0);
		CHECK(r.CheckClip(7));
		CHECK(r == RangeArg{0, 7});
	}
	{
		RangeArg r{3, 100};
		CHECK(r.CheckClip(7));
		CHECK(r == RangeArg{3, 7});
	}
	{
		RangeArg r{8, 100};
		CHECK_FALSE(r.CheckClip(7));
	}
	{
		/* a start equal to count is allowed: an empty tail range */
		RangeArg r{7, 7};
		CHECK(r.CheckClip(7));
		CHECK(r.IsEmpty());
	}

	/* CheckAdjustEnd() is the strict sibling: an explicit end beyond
	   the list is an error, only the open-ended sentinel gets adjusted */
	{
		RangeArg r = RangeArg::OpenEnded(2);
		CHECK(r.CheckAdjustEnd(7));
		CHECK(r == RangeArg{2, 7});
		CHECK_FALSE(r.IsOpenEnded());
	}
	{
		RangeArg r{2, 100};
		CHECK_FALSE(r.CheckAdjustEnd(7));
		CHECK(r == RangeArg{2, 100});
	}
	{
		RangeArg r{8, 100};
		CHECK_FALSE(r.CheckAdjustEnd(7));
	}
	{
		RangeArg r{2, 5};
		CHECK(r.CheckAdjustEnd(7));
		CHECK(r == RangeArg{2, 5});
	}
	{
		RangeArg r{2, 7};
		CHECK(r.CheckAdjustEnd(7));
		CHECK(r == RangeArg{2, 7});
	}
}

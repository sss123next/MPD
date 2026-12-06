// SPDX-License-Identifier: BSD-2-Clause
// Copyright CM4all GmbH
// author: Max Kellermann <max.kellermann@ionos.com>

#include "util/IntrusiveTreeSet.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdlib> // for std::rand()
#include <deque>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <utility>

namespace {

struct IntItem final : IntrusiveTreeSetHook<IntrusiveHookMode::TRACK> {
	int value;

	IntItem(int _value) noexcept:value(_value) {}

	struct GetKey {
		constexpr int operator()(const IntItem &item) const noexcept {
			return item.value;
		}
	};
};

} // anonymous namespace

/* The helper is called from inside a test case, which is what makes the
   assertions in it legal: doctest refuses an assertion while no test case
   is running. */
template<bool constant_time_size>
static void
TestBasic()
{
	IntItem a{1}, b{2}, c{3}, d{4}, e{5}, f{1};

	IntrusiveTreeSet<IntItem,
		IntrusiveTreeSetOperators<IntItem, IntItem::GetKey>,
		IntrusiveTreeSetBaseHookTraits<IntItem>,
		IntrusiveTreeSetOptions{.constant_time_size=constant_time_size}> set;

	CHECK(set.size() == 0U);
	CHECK(set.empty());

	CHECK_FALSE(a.is_linked());
	CHECK_FALSE(b.is_linked());

	set.insert(b);

	CHECK_FALSE(a.is_linked());
	CHECK(b.is_linked());

	CHECK(set.size() == 1U);
	CHECK(set.find(2) == set.iterator_to(b));
	CHECK(&set.front() == &b);

	set.insert(a);
	CHECK(&set.front() == &a);

	CHECK(a.is_linked());
	CHECK(b.is_linked());

	set.insert(c);
	CHECK(&set.front() == &a);

	CHECK(set.size() == 3U);

	CHECK(set.find(3) != set.end());
	CHECK(set.find(3) == set.iterator_to(c));

	CHECK(set.find(4) == set.end());

	CHECK(c.is_linked());

	set.erase(set.iterator_to(c));

	CHECK_FALSE(c.is_linked());

	CHECK(set.size() == 2U);
	CHECK(set.find(3) == set.end());
	CHECK(&set.front() == &a);

	set.insert(c);
	set.insert(d);
	set.insert(e);

	CHECK(set.size() == 5U);
	CHECK(&set.front() == &a);

	CHECK(set.find(1) == set.iterator_to(a));
	CHECK(set.find(2) == set.iterator_to(b));
	CHECK(set.find(3) == set.iterator_to(c));
	CHECK(set.find(4) == set.iterator_to(d));
	CHECK(set.find(5) == set.iterator_to(e));

	CHECK(a.is_linked());
	CHECK_FALSE(f.is_linked());

	set.erase(set.iterator_to(a));
	CHECK_FALSE(a.is_linked());
	CHECK_FALSE(f.is_linked());
	CHECK(set.find(1) == set.end());
	CHECK(set.size() == 4U);
	CHECK(&set.front() == &b);

	set.insert(f);
	CHECK_FALSE(a.is_linked());
	CHECK(f.is_linked());
	CHECK(set.find(1) == set.iterator_to(f));
	CHECK(set.size() == 5U);
	CHECK(&set.front() == &f);

	set.pop_front();
	CHECK_FALSE(f.is_linked());

	set.clear_and_dispose([](auto *i){ i->value = -1; });

	CHECK(set.size() == 0U);
	CHECK(set.empty());

	CHECK(a.value == 1);
	CHECK(b.value == -1);
	CHECK(c.value == -1);
	CHECK(d.value == -1);
	CHECK(e.value == -1);
	CHECK(f.value == 1);
}

TEST_CASE("IntrusiveTreeSet: basic insert, erase and dispose")
{
	TestBasic<false>();
	TestBasic<true>();
}

template<int... values>
static constexpr auto
MakeIntItems(std::integer_sequence<int, values...>) noexcept
	-> std::array<IntItem, sizeof...(values)>
{
	return {values...};
}

TEST_CASE("IntrusiveTreeSet: unbalanced insertion order")
{
	auto items = MakeIntItems(std::make_integer_sequence<int, 32>());

	IntrusiveTreeSet<IntItem,
			 IntrusiveTreeSetOperators<IntItem, IntItem::GetKey>> set;

	set.insert(items[0]);
	set.insert(items[5]);
	set.insert(items[10]);
	set.insert(items[15]);
	set.insert(items[20]);
	set.insert(items[25]);
	set.insert(items[30]);
	set.insert(items[1]);
	set.insert(items[2]);
	set.insert(items[3]);
	set.insert(items[31]);
	set.insert(items[4]);
	set.insert(items[6]);
	set.insert(items[7]);
	set.insert(items[21]);
	set.insert(items[22]);
	set.insert(items[23]);
	set.insert(items[24]);
	set.insert(items[26]);
	set.insert(items[8]);
	set.insert(items[9]);
	set.insert(items[11]);
	set.insert(items[12]);
	set.insert(items[13]);
	set.insert(items[14]);
	set.insert(items[27]);
	set.insert(items[28]);
	set.insert(items[29]);
	set.insert(items[16]);
	set.insert(items[17]);
	set.insert(items[18]);
	set.insert(items[19]);

	CHECK(set.size() == items.size());

	for (const auto &i : items) {
		CHECK(i.is_linked());
	}

	/* The original incremented the counter inside the assertion
	   (expected++); doctest decomposes the expression into its two
	   operands, so the increment is spelled out instead. */
	int expected = 0;
	for (const auto &i : set) {
		CHECK(i.value == expected);
		++expected;
	}

	for (std::size_t remove = 0; remove < items.size(); ++remove) {
		CHECK(items[remove].is_linked());
		set.pop_front();
		CHECK_FALSE(items[remove].is_linked());

#ifndef NDEBUG
		set.Check();
#endif

		expected = remove + 1;
		for (const auto &i : set) {
			CHECK(i.value == expected);
			++expected;
		}
	}
}

TEST_CASE("IntrusiveTreeSet: 1024 random values")
{
	std::set<int> dedup;
	std::deque<std::unique_ptr<IntItem>> items;
	IntrusiveTreeSet<IntItem,
			 IntrusiveTreeSetOperators<IntItem, IntItem::GetKey>> set;

	std::srand(42);
	for (unsigned i = 0; i < 1024; ++i) {
		/* prevent duplicates to avoid different ordering of
		   identical values in the std::deque and in the
		   IntrusiveTreeSet */
		int value;
		while (true) {
			value = std::rand();
			if (dedup.insert(value).second)
				break;
		}

		items.emplace_back(std::make_unique<IntItem>(value));
		set.insert(*items.back());

#ifndef NDEBUG
		set.Check();
#endif
	}

	std::sort(items.begin(), items.end(), [](const auto &a, const auto &b){
		return a->value < b->value;
	});

	std::size_t idx = 0;

	for (const auto &i : set) {
		CHECK(i.value == items[idx]->value);
		++idx;
	}

	while (!set.empty()) {
		CHECK_FALSE(items.empty());
		CHECK(items.front()->is_linked());
		CHECK(items.front()->value == set.front().value);

		// erase the front element
		set.pop_front();
		CHECK_FALSE(items.front()->is_linked());
		items.pop_front();

#ifndef NDEBUG
		set.Check();
#endif

		// erase a random element
		const auto r = std::next(items.begin(), std::rand() % items.size());
		CHECK((*r)->is_linked());
		set.erase(set.iterator_to(**r));
		CHECK_FALSE((*r)->is_linked());
		items.erase(r);

#ifndef NDEBUG
		set.Check();
#endif

		idx = 0;
		for (const auto &i : set) {
			CHECK(i.value == items[idx]->value);
			++idx;
		}
	}

	CHECK(items.empty());
}

/**
 * Verify that is_linked() returns false for all items after clear().
 */
TEST_CASE("IntrusiveTreeSet: clear unlinks every item")
{
	IntItem a{1}, b{2}, c{3}, d{4}, e{5};

	IntrusiveTreeSet<IntItem,
			 IntrusiveTreeSetOperators<IntItem, IntItem::GetKey>> set;

	set.insert(a);
	set.insert(b);
	set.insert(c);
	set.insert(d);
	set.insert(e);

	CHECK(a.is_linked());
	CHECK(b.is_linked());
	CHECK(c.is_linked());
	CHECK(d.is_linked());
	CHECK(e.is_linked());
	CHECK(set.size() == 5U);

	set.clear();

	CHECK(set.empty());
	CHECK_FALSE(a.is_linked());
	CHECK_FALSE(b.is_linked());
	CHECK_FALSE(c.is_linked());
	CHECK_FALSE(d.is_linked());
	CHECK_FALSE(e.is_linked());

	/* verify items can be re-inserted after clear() */
	set.insert(c);
	set.insert(a);

	CHECK(set.size() == 2U);
	CHECK(a.is_linked());
	CHECK_FALSE(b.is_linked());
	CHECK(c.is_linked());
	CHECK(&set.front() == &a);
	CHECK(set.find(1) == set.iterator_to(a));
	CHECK(set.find(3) == set.iterator_to(c));

#ifndef NDEBUG
	set.Check();
#endif
}

/**
 * Verify that is_linked() returns false for all items after
 * clear_and_dispose().
 */
TEST_CASE("IntrusiveTreeSet: clear_and_dispose unlinks every item")
{
	IntItem a{1}, b{2}, c{3};

	IntrusiveTreeSet<IntItem,
			 IntrusiveTreeSetOperators<IntItem, IntItem::GetKey>> set;

	set.insert(a);
	set.insert(b);
	set.insert(c);

	unsigned dispose_count = 0;
	set.clear_and_dispose([&dispose_count](auto *) { ++dispose_count; });

	CHECK(dispose_count == 3U);
	CHECK(set.empty());
	CHECK_FALSE(a.is_linked());
	CHECK_FALSE(b.is_linked());
	CHECK_FALSE(c.is_linked());

	/* verify items can be re-inserted after clear_and_dispose() */
	set.insert(b);

	CHECK(set.size() == 1U);
	CHECK(b.is_linked());
	CHECK(&set.front() == &b);

#ifndef NDEBUG
	set.Check();
#endif
}

struct ZeroIntItem final : IntrusiveTreeSetHook<IntrusiveHookMode::TRACK> {
	int value = 0;

	struct GetKey {
		constexpr int operator()(const ZeroIntItem &item) const noexcept {
			return item.value;
		}
	};
};

/**
 * Fill a tree with many all-zero values.  This verifies the
 * robustness of the RedBlackTree implementation for this corner case.
 */
TEST_CASE("IntrusiveTreeSet: 1024 identical values")
{
	std::array<ZeroIntItem, 1024> items;

	IntrusiveTreeSet<ZeroIntItem,
			 IntrusiveTreeSetOperators<ZeroIntItem, ZeroIntItem::GetKey>> set;

	set.insert(items[0]);
	set.insert(items[5]);
	set.insert(items[10]);
	set.insert(items[15]);
	set.insert(items[20]);
	set.insert(items[25]);
	set.insert(items[30]);
	set.insert(items[1]);
	set.insert(items[2]);
	set.insert(items[3]);
	set.insert(items[31]);
	set.insert(items[4]);
	set.insert(items[6]);
	set.insert(items[7]);
	set.insert(items[21]);
	set.insert(items[22]);
	set.insert(items[23]);
	set.insert(items[24]);
	set.insert(items[26]);
	set.insert(items[8]);
	set.insert(items[9]);
	set.insert(items[11]);
	set.insert(items[12]);
	set.insert(items[13]);
	set.insert(items[14]);
	set.insert(items[27]);
	set.insert(items[28]);
	set.insert(items[29]);
	set.insert(items[16]);
	set.insert(items[17]);
	set.insert(items[18]);
	set.insert(items[19]);

	for (std::size_t i = 32; i < items.size(); ++i)
		set.insert(items[i]);

	CHECK(set.size() == items.size());

	for (const auto &i : items) {
		CHECK(i.is_linked());
	}

	for (const auto &i : set) {
		CHECK(i.value == 0);
	}

	for (auto &i : items) {
		CHECK(i.is_linked());
		set.erase(set.iterator_to(i));
		CHECK_FALSE(i.is_linked());

#ifndef NDEBUG
		set.Check();
#endif
	}

	CHECK(set.empty());
}

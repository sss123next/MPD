// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/IntrusiveHashSet.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <functional>
#include <string>

namespace {

struct IntItem final : IntrusiveHashSetHook<IntrusiveHookMode::TRACK> {
	int value;

	IntItem(int _value) noexcept:value(_value) {}

	struct Hash {
		constexpr std::size_t operator()(const IntItem &i) const noexcept {
			return i.value;
		}

		constexpr std::size_t operator()(int i) const noexcept {
			return i;
		}
	};

	struct Equal {
		constexpr bool operator()(const IntItem &a,
					  const IntItem &b) const noexcept {
			return a.value == b.value;
		}
	};
};

} // anonymous namespace

TEST_CASE("IntrusiveHashSet: basic")
{
	IntItem a{1}, b{2}, c{3}, d{4}, e{5}, f{1};

	IntrusiveHashSet<IntItem, 3,
			 IntrusiveHashSetOperators<IntItem, std::identity,
						   IntItem::Hash,
						   IntItem::Equal>> set;

	{
		auto [position, inserted] = set.insert_check(2);
		REQUIRE(inserted);
		set.insert_commit(position, b);
	}

	CHECK_FALSE(set.insert_check(2).second);
	CHECK_FALSE(set.insert_check(b).second);

	{
		auto [position, inserted] = set.insert_check(a);
		REQUIRE(inserted);
		set.insert_commit(position, a);
	}

	set.insert(c);

	CHECK(set.size() == 3U);

	CHECK(set.find(c) != set.end());
	CHECK(set.find(c) == set.iterator_to(c));
	CHECK(set.find(3) != set.end());
	CHECK(set.find(3) == set.iterator_to(c));

	CHECK(set.find(4) == set.end());
	CHECK(set.find(d) == set.end());

	set.erase(set.iterator_to(c));

	CHECK(set.size() == 2U);
	CHECK(set.find(3) == set.end());
	CHECK(set.find(c) == set.end());

	set.insert(c);
	set.insert(d);
	set.insert(e);

	CHECK(set.size() == 5U);
	CHECK_FALSE(set.insert_check(1).second);
	CHECK(set.insert_check(1).first == set.iterator_to(a));
	CHECK_FALSE(set.insert_check(f).second);
	CHECK(set.insert_check(f).first == set.iterator_to(a));

	CHECK(set.find(1) == set.iterator_to(a));
	CHECK(set.find(2) == set.iterator_to(b));
	CHECK(set.find(3) == set.iterator_to(c));
	CHECK(set.find(4) == set.iterator_to(d));
	CHECK(set.find(5) == set.iterator_to(e));

	CHECK(set.find(a) == set.iterator_to(a));
	CHECK(set.find(b) == set.iterator_to(b));
	CHECK(set.find(c) == set.iterator_to(c));
	CHECK(set.find(d) == set.iterator_to(d));
	CHECK(set.find(e) == set.iterator_to(e));

	set.erase(set.find(1));

	{
		auto [position, inserted] = set.insert_check(f);
		REQUIRE(inserted);
		set.insert_commit(position, f);
	}

	CHECK(set.find(a) == set.iterator_to(f));
	CHECK(set.find(f) == set.iterator_to(f));
	CHECK(set.find(1) == set.iterator_to(f));

	set.clear_and_dispose([](auto *i){ i->value = -1; });

	CHECK(a.value == 1);
	CHECK(b.value == -1);
	CHECK(c.value == -1);
	CHECK(d.value == -1);
	CHECK(e.value == -1);
	CHECK(f.value == -1);
}

TEST_CASE("IntrusiveHashSet: duplicate keys")
{
	IntItem a{1}, b{2}, c{3}, d{4}, e{5}, f{1};

	IntrusiveHashSet<IntItem, 3,
			 IntrusiveHashSetOperators<IntItem, std::identity,
						   IntItem::Hash,
						   IntItem::Equal>> set;

	set.insert(a);
	set.insert(b);
	set.insert(c);
	set.insert(d);
	set.insert(e);
	set.insert(f);

	CHECK(set.find(f) != set.end());

	/* a and f carry the same key, so the lookup may resolve to either
	   of them.  doctest refuses || inside an assertion, hence the
	   disjunctions are computed into named values first; the end()
	   check moved inside them because they dereference the iterator */
	const auto it_a = set.find(a);
	const auto it_f = set.find(f);
	const bool a_is_one_of_the_pair =
		it_a != set.end() && (&*it_a == &a || &*it_a == &f);
	const bool f_is_one_of_the_pair =
		it_f != set.end() && (&*it_f == &a || &*it_f == &f);
	CHECK(a_is_one_of_the_pair);
	CHECK(f_is_one_of_the_pair);

	CHECK(set.remove_and_dispose_key(a, [](auto*){}) == 2U);
	CHECK(set.find(a) == set.end());
	CHECK(set.find(f) == set.end());

	CHECK(set.find(b) != set.end());
	CHECK(&*set.find(b) == &b);
	CHECK(set.remove_and_dispose_key(b, [](auto*){}) == 1U);
	CHECK(set.find(b) == set.end());
	CHECK(set.remove_and_dispose_key(b, [](auto*){}) == 0U);
	CHECK(set.find(b) == set.end());
}

TEST_CASE("IntrusiveHashSet: for_each_key")
{
	IntItem a{1}, b{2}, c{3}, d{1}, e{1};

	IntrusiveHashSet<IntItem, 3,
			 IntrusiveHashSetOperators<IntItem, std::identity,
						   IntItem::Hash,
						   IntItem::Equal>> set;

	set.insert(a);
	set.insert(b);
	set.insert(c);
	set.insert(d);
	set.insert(e);

	/* The assertions inside the callback are CHECK rather than the
	   original ASSERT: REQUIRE would unwind out of the container's own
	   iteration, and the count below already decides the case. */

	/* key with multiple matches */
	{
		std::size_t count = 0;
		set.for_each_key(1, [&count](const IntItem &item) {
			CHECK(item.value == 1);
			++count;
		});
		CHECK(count == 3U);
	}

	/* key with single match */
	{
		std::size_t count = 0;
		set.for_each_key(2, [&count](const IntItem &item) {
			CHECK(item.value == 2);
			++count;
		});
		CHECK(count == 1U);
	}

	/* key with no matches */
	{
		std::size_t count = 0;
		set.for_each_key(42, [&count]([[maybe_unused]] const IntItem &item) {
			++count;
		});
		CHECK(count == 0U);
	}

	/* const overload */
	{
		const auto &cset = set;
		std::size_t count = 0;
		cset.for_each_key(1, [&count](const IntItem &item) {
			CHECK(item.value == 1);
			++count;
		});
		CHECK(count == 3U);
	}
}

TEST_CASE("IntrusiveHashSet: two tags on one item")
{
	struct A {};
	struct B {};

	struct TaggedItem final
		: IntrusiveHashSetHook<IntrusiveHookMode::NORMAL, A>,
		  IntrusiveHashSetHook<IntrusiveHookMode::NORMAL, B> {
		int a, b;

		TaggedItem(int _a, int _b) noexcept
			:a(_a), b(_b) {}
	};

	struct GetA {
		int operator()(const TaggedItem &item) const noexcept {
			return item.a;
		}
	};

	struct GetB {
		int operator()(const TaggedItem &item) const noexcept {
			return item.b;
		}
	};

	TaggedItem one{1, 11}, two{2, 22};

	IntrusiveHashSet<TaggedItem, 3,
			 IntrusiveHashSetOperators<TaggedItem, GetA,
						   std::hash<int>,
						   std::equal_to<int>>,
			 IntrusiveHashSetBaseHookTraits<TaggedItem, A>> a;

	IntrusiveHashSet<TaggedItem, 3,
			 IntrusiveHashSetOperators<TaggedItem, GetB,
						   std::hash<int>,
						   std::equal_to<int>>,
			 IntrusiveHashSetBaseHookTraits<TaggedItem, B>> b;

	CHECK(a.empty());
	CHECK(b.empty());

	a.insert(one);
	a.insert(two);

	CHECK_FALSE(a.empty());
	CHECK(b.empty());

	b.insert(one);

	CHECK_FALSE(a.empty());
	CHECK_FALSE(b.empty());

	a.clear();

	CHECK(a.empty());
	CHECK_FALSE(b.empty());

	a.insert(two);
	a.insert(one);

	CHECK_FALSE(a.empty());
	CHECK_FALSE(b.empty());

	b.erase(b.iterator_to(one));

	CHECK_FALSE(a.empty());
	CHECK(b.empty());
}

/**
 * safe_remove_and_dispose_key_if() moves all matching items to a
 * temporary list before disposing them, so the disposer may manipulate
 * the container - something remove_and_dispose_key_if() (disposing while
 * iterating the live bucket) does not allow.
 */
TEST_CASE("IntrusiveHashSet: safe_remove_and_dispose_key_if")
{
	IntItem a{1}, b{1}, c{1}, d{2};

	IntrusiveHashSet<IntItem, 3,
			 IntrusiveHashSetOperators<IntItem, std::identity,
						   IntItem::Hash,
						   IntItem::Equal>> set;
	set.insert(a);
	set.insert(b);
	set.insert(c);
	set.insert(d);

	std::size_t disposed = 0;

	/* remove the value-1 items that match the predicate (a and c,
	   but not b); the disposer erases the surviving same-bucket
	   item b, which would corrupt remove_and_dispose_key_if()'s
	   iteration of the live bucket */
	const std::size_t n = set.safe_remove_and_dispose_key_if(
		a,
		[&b](const IntItem &i){ return &i != &b; },
		[&](IntItem *){
			++disposed;
			if (b.is_linked())
				set.erase(set.iterator_to(b));
		});

	CHECK(n == std::size_t(2));
	CHECK(disposed == std::size_t(2));

	/* a and c were disposed, b was erased by the disposer */
	CHECK_FALSE(a.is_linked());
	CHECK_FALSE(b.is_linked());
	CHECK_FALSE(c.is_linked());
	CHECK(set.find(a) == set.end());

	/* the item in the other bucket is untouched */
	CHECK(d.is_linked());
	CHECK(set.find(d) != set.end());
}

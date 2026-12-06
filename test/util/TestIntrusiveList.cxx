// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/IntrusiveList.hxx"
#include "util/SortList.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <iterator>
#include <string>

namespace {

template<IntrusiveHookMode mode>
struct CharItem final : IntrusiveListHook<mode> {
	char ch;

	constexpr CharItem(char _ch) noexcept:ch(_ch) {}
};

template<IntrusiveHookMode mode>
static std::string
ToString(const IntrusiveList<CharItem<mode>> &list,
	 typename IntrusiveList<CharItem<mode>>::const_iterator it,
	 std::size_t n) noexcept
{
	std::string result;
	for (std::size_t i = 0; i < n; ++i, ++it)
		result.push_back(it == list.end() ? '_' : it->ch);
	return result;
}

template<IntrusiveHookMode mode>
static std::string
ToStringReverse(const IntrusiveList<CharItem<mode>> &list,
		typename IntrusiveList<CharItem<mode>>::const_iterator it,
		std::size_t n) noexcept
{
	std::string result;
	for (std::size_t i = 0; i < n; ++i, --it)
		result.push_back(it == list.end() ? '_' : it->ch);
	return result;
}

} // anonymous namespace

TEST_CASE("IntrusiveList: splice a range from another list")
{
	using Item = CharItem<IntrusiveHookMode::NORMAL>;

	Item items[]{'a', 'b', 'c'};

	IntrusiveList<Item> list;
	for (auto &i : items)
		list.push_back(i);

	CHECK(ToString(list, list.begin(), 5) == "abc_a");
	CHECK(ToStringReverse(list, list.begin(), 5) == "a_cba");

	items[1].unlink();

	CHECK(ToString(list, list.begin(), 4) == "ac_a");
	CHECK(ToStringReverse(list, list.begin(), 4) == "a_ca");

	IntrusiveList<Item> other_list;
	Item other_items[]{'d', 'e', 'f', 'g'};
	for (auto &i : other_items)
		other_list.push_back(i);

	list.splice(std::next(list.begin()), other_list,
		    other_list.iterator_to(other_items[1]),
		    other_list.iterator_to(other_items[3]), 2);

	CHECK(ToString(other_list, other_list.begin(), 4) == "dg_d");
	CHECK(ToStringReverse(other_list, other_list.begin(), 4) == "d_gd");

	CHECK(ToString(list, list.begin(), 6) == "aefc_a");
	CHECK(ToStringReverse(list, list.begin(), 6) == "a_cfea");
}

TEST_CASE("IntrusiveList: track hook mode reports linkage")
{
	using Item = CharItem<IntrusiveHookMode::TRACK>;

	Item items[]{'a', 'b', 'c'};

	for (const auto &i : items)
		CHECK_FALSE(i.is_linked());

	IntrusiveList<Item> list;

	list.push_back(items[1]);
	list.push_back(items[2]);
	list.push_front(items[0]);

	for (const auto &i : items)
		CHECK(i.is_linked());

	CHECK(ToString(list, list.begin(), 5) == "abc_a");
	CHECK(ToStringReverse(list, list.begin(), 5) == "a_cba");

	items[1].unlink();

	CHECK(items[0].is_linked());
	CHECK_FALSE(items[1].is_linked());
	CHECK(items[2].is_linked());

	CHECK(ToString(list, list.begin(), 4) == "ac_a");
	CHECK(ToStringReverse(list, list.begin(), 4) == "a_ca");

	list.erase(list.iterator_to(items[0]));

	CHECK_FALSE(items[0].is_linked());
	CHECK_FALSE(items[1].is_linked());
	CHECK(items[2].is_linked());

	CHECK(ToString(list, list.begin(), 3) == "c_c");
	CHECK(ToStringReverse(list, list.begin(), 3) == "c_c");

	list.clear();

	CHECK_FALSE(items[0].is_linked());
	CHECK_FALSE(items[1].is_linked());
	CHECK_FALSE(items[2].is_linked());

	CHECK(ToString(list, list.begin(), 2) == "__");
	CHECK(ToStringReverse(list, list.begin(), 2) == "__");

	{
		IntrusiveList<Item> list2;
		list2.push_back(items[0]);
		CHECK(items[0].is_linked());
	}

	CHECK_FALSE(items[0].is_linked());
}

TEST_CASE("IntrusiveList: auto_unlink hook drops a destroyed item")
{
	using Item = CharItem<IntrusiveHookMode::AUTO_UNLINK>;

	Item a{'a'};
	CHECK_FALSE(a.is_linked());

	IntrusiveList<Item> list;

	Item b{'b'};
	CHECK_FALSE(b.is_linked());

	{
		Item c{'c'};

		list.push_back(a);
		list.push_back(b);
		list.push_back(c);

		CHECK(a.is_linked());
		CHECK(b.is_linked());
		CHECK(c.is_linked());

		CHECK(ToString(list, list.begin(), 5) == "abc_a");
	}

	CHECK(ToString(list, list.begin(), 5) == "ab_ab");

	CHECK(a.is_linked());
	CHECK(b.is_linked());
}

TEST_CASE("IntrusiveList: two tags on one item")
{
	struct A {};
	struct B {};

	struct TaggedItem
		: public IntrusiveListHook<IntrusiveHookMode::NORMAL, A>,
		  public IntrusiveListHook<IntrusiveHookMode::NORMAL, B> {};

	TaggedItem one, two;

	IntrusiveList<TaggedItem, IntrusiveListBaseHookTraits<TaggedItem, A>> a;
	IntrusiveList<TaggedItem, IntrusiveListBaseHookTraits<TaggedItem, B>> b;

	CHECK(a.empty());
	CHECK(b.empty());

	a.push_back(one);
	a.push_back(two);

	CHECK_FALSE(a.empty());
	CHECK(b.empty());

	b.push_back(one);

	CHECK_FALSE(a.empty());
	CHECK_FALSE(b.empty());

	a.clear();

	CHECK(a.empty());
	CHECK_FALSE(b.empty());

	a.push_back(two);
	a.push_back(one);

	CHECK_FALSE(a.empty());
	CHECK_FALSE(b.empty());

	b.erase(b.iterator_to(one));

	CHECK_FALSE(a.empty());
	CHECK(b.empty());
}

TEST_CASE("IntrusiveList: MergeList")
{
	using Item = CharItem<IntrusiveHookMode::NORMAL>;

	const auto predicate = [](const Item &a, const Item &b){
		return a.ch < b.ch;
	};

	Item items[]{'c', 'k', 'u'};

	IntrusiveList<Item> list;
	for (auto &i : items)
		list.push_back(i);

	IntrusiveList<Item> other_list;
	Item other_items[]{'a', 'b', 'g', 'm', 'n', 'x', 'y', 'z'};
	for (auto &i : other_items)
		other_list.push_back(i);

	MergeList(list, other_list, predicate);

	CHECK(ToString(list, list.begin(), 13) == "abcgkmnuxyz_a");
	CHECK(other_list.empty());

	Item more_items[]{'a', 'o', 'p', 'q'};
	for (auto &i : more_items)
		other_list.push_back(i);

	MergeList(list, other_list, predicate);

	CHECK(ToString(list, list.begin(), 17) == "aabcgkmnopquxyz_a");
	CHECK(&*list.begin() == &other_items[0]);
	CHECK(&*std::next(list.begin()) == &more_items[0]);
}

TEST_CASE("IntrusiveList: SortList")
{
	using Item = CharItem<IntrusiveHookMode::NORMAL>;

	const auto predicate = [](const Item &a, const Item &b){
		return a.ch < b.ch;
	};

	Item items[]{'z', 'a', 'b', 'q', 'b', 'c', 't', 'm', 'y'};

	IntrusiveList<Item> list;
	SortList(list, predicate);
	CHECK(ToString(list, list.begin(), 2) == "__");

	list.push_back(items[0]);
	SortList(list, predicate);
	CHECK(ToString(list, list.begin(), 3) == "z_z");

	list.push_back(items[1]);
	SortList(list, predicate);
	CHECK(ToString(list, list.begin(), 4) == "az_a");
	SortList(list, predicate);
	CHECK(ToString(list, list.begin(), 4) == "az_a");

	list.clear();
	for (auto &i : items)
		list.push_back(i);

	SortList(list, predicate);
	CHECK(ToString(list, list.begin(), 11) == "abbcmqtyz_a");
	CHECK(&*std::next(list.begin(), 1) == &items[2]);
	CHECK(&*std::next(list.begin(), 2) == &items[4]);
}

TEST_CASE("IntrusiveList: splice_if")
{
	using Item = CharItem<IntrusiveHookMode::NORMAL>;

	IntrusiveList<Item> dst;
	Item dst_items[]{'1', '2'};
	for (auto &i : dst_items)
		dst.push_back(i);

	IntrusiveList<Item> src;
	Item src_items[]{'a', 'b', 'c', 'd', 'e'};
	for (auto &i : src_items)
		src.push_back(i);

	const auto is_bd = [](const Item &i){
		return i.ch == 'b' || i.ch == 'd';
	};

	/* move the matching items to the end of dst */
	const std::size_t n = dst.splice_if(src, is_bd);

	CHECK(n == std::size_t(2));

	/* the non-matching items remain in src, in order */
	CHECK(ToString(src, src.begin(), 4) == "ace_");

	/* the matching items were appended to dst, keeping their
	   relative order (b before d) */
	CHECK(ToString(dst, dst.begin(), 5) == "12bd_");

	/* a predicate that matches nothing moves nothing */
	CHECK(dst.splice_if(src, [](const Item &){ return false; })
	      == std::size_t(0));
	CHECK(ToString(src, src.begin(), 4) == "ace_");

	/* splice before a given position, not just at the end */
	CHECK(dst.splice_if(std::next(dst.begin()), src,
			    [](const Item &i){ return i.ch == 'a'; })
	      == std::size_t(1));
	CHECK(ToString(src, src.begin(), 3) == "ce_");
	CHECK(ToString(dst, dst.begin(), 6) == "1a2bd_");
}

/**
 * Call clear_and_dispose(), and let the disposer unlink the last
 * item.
 */
TEST_CASE("IntrusiveList: disposer may unlink during clear_and_dispose")
{
	using Item = CharItem<IntrusiveHookMode::TRACK>;

	Item a{'a'}, b{'b'};

	bool a_disposed = false;

	CHECK_FALSE(a.is_linked());
	CHECK_FALSE(b.is_linked());

	IntrusiveList<Item> list;
	list.push_back(a);
	list.push_back(b);

	CHECK(a.is_linked());
	CHECK(b.is_linked());

	list.clear_and_dispose([&](Item *item){
		CHECK_FALSE(a.is_linked());
		CHECK(b.is_linked());
		CHECK(item == &a);
		CHECK_FALSE(a_disposed);

		a_disposed = true;

		b.unlink();
	});

	CHECK(a_disposed);
	CHECK(list.empty());
}

/**
 * Call clear_and_dispose(), and let the disposer push a new item.
 */
TEST_CASE("IntrusiveList: disposer may push during clear_and_dispose")
{
	using Item = CharItem<IntrusiveHookMode::TRACK>;

	Item a{'a'}, b{'b'};

	bool a_disposed = false, b_added = false, b_disposed = false;

	CHECK_FALSE(a.is_linked());
	CHECK_FALSE(b.is_linked());

	IntrusiveList<Item> list;
	list.push_back(a);

	CHECK(a.is_linked());
	CHECK_FALSE(b.is_linked());

	/* FAIL_CHECK rather than FAIL: the disposer runs inside the
	   container's own loop, and a require-failure would throw out of
	   it instead of recording the failure */
	list.clear_and_dispose([&](Item *item){
		if (!a_disposed) {
			CHECK(item == &a);
			CHECK_FALSE(a.is_linked());
			CHECK_FALSE(b.is_linked());
			CHECK_FALSE(a_disposed);
			CHECK_FALSE(b_disposed);
			CHECK_FALSE(b_added);

			a_disposed = true;

			list.push_back(b);
			CHECK_FALSE(a.is_linked());
			CHECK(b.is_linked());

			b_added = true;
		} else if (!b_disposed) {
			CHECK(b_added);
			CHECK(item == &b);
			CHECK_FALSE(a.is_linked());
			CHECK_FALSE(b.is_linked());
			CHECK(a_disposed);
			CHECK_FALSE(b_disposed);

			b_disposed = true;
		} else {
			FAIL_CHECK("more items disposed than were ever added");
		}
	});

	CHECK(a_disposed);
	CHECK(b_added);
	CHECK(b_disposed);
	CHECK(list.empty());
}

/**
 * safe_remove_and_dispose_if() moves all matching items to a temporary
 * list before disposing them, so the disposer may manipulate the
 * original list - something remove_and_dispose_if(), which disposes
 * while iterating the live list, does not allow.
 */
TEST_CASE("IntrusiveList: safe_remove_and_dispose_if")
{
	using Item = CharItem<IntrusiveHookMode::TRACK>;

	Item items[]{'a', 'b', 'c', 'd'};

	IntrusiveList<Item> list;
	for (auto &i : items)
		list.push_back(i);

	std::string disposed;

	const std::size_t n = list.safe_remove_and_dispose_if(
		[](const Item &i){ return i.ch == 'b' || i.ch == 'd'; },
		[&](Item *item){
			disposed.push_back(item->ch);

			/* manipulate the original list from the disposer:
			   while disposing the matching items, unlink the
			   surviving 'a' - this would corrupt
			   remove_and_dispose_if()'s iteration */
			if (items[0].is_linked())
				items[0].unlink();
		});

	CHECK(n == std::size_t(2));

	/* both matching items were disposed, in list order */
	CHECK(disposed == "bd");

	/* 'a' was unlinked by the disposer and 'b'+'d' were removed, so
	   only 'c' remains */
	CHECK_FALSE(items[0].is_linked());
	CHECK_FALSE(items[1].is_linked());
	CHECK(items[2].is_linked());
	CHECK_FALSE(items[3].is_linked());
	CHECK(ToString(list, list.begin(), 2) == "c_");
}

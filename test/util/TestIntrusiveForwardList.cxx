// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/IntrusiveForwardList.hxx"

#include <doctest/doctest.h>

#include <string>

namespace {

struct CharItem final : IntrusiveForwardListHook {
	char ch;

	constexpr CharItem(char _ch) noexcept:ch(_ch) {}
};

static std::string
ToString(const auto &list) noexcept
{
	std::string result;
	for (const auto &i : list)
		result.push_back(i.ch);
	return result;
}

} // anonymous namespace

TEST_CASE("IntrusiveForwardList: basic")
{
	using Item = CharItem;

	Item items[]{'a', 'b', 'c'};

	using List = IntrusiveForwardList<CharItem>;
	List list;
	CHECK(ToString(list) == "");
	list.reverse();
	CHECK(ToString(list) == "");

	for (auto &i : items)
		list.push_front(i);

	CHECK(ToString(list) == "cba");

	list.reverse();
	CHECK(ToString(list) == "abc");

	list.pop_front();
	CHECK(ToString(list) == "bc");
	list.reverse();
	CHECK(ToString(list) == "cb");

	/* move constructor */
	auto list2 = std::move(list);
	CHECK(ToString(list2) == "cb");
	CHECK(ToString(list) == "");

	/* move operator */
	list = std::move(list2);
	CHECK(ToString(list) == "cb");
	CHECK(ToString(list2) == "");

	// insert_after()
	List::insert_after(list.begin(), items[0]);
	CHECK(ToString(list) == "cab");
}

TEST_CASE("IntrusiveForwardList: constant time size")
{
	using Item = CharItem;

	Item items[]{'a', 'b', 'c'};

	IntrusiveForwardList<
		CharItem, IntrusiveForwardListBaseHookTraits<CharItem>,
		IntrusiveForwardListOptions{.constant_time_size = true}> list;
	CHECK(ToString(list) == "");
	CHECK(list.size() == 0U);

	list.reverse();
	CHECK(ToString(list) == "");
	CHECK(list.size() == 0U);

	for (auto &i : items)
		list.push_front(i);

	CHECK(ToString(list) == "cba");
	CHECK(list.size() == 3U);

	list.reverse();
	CHECK(ToString(list) == "abc");
	CHECK(list.size() == 3U);

	list.pop_front();
	CHECK(ToString(list) == "bc");
	CHECK(list.size() == 2U);
	list.reverse();
	CHECK(ToString(list) == "cb");
	CHECK(list.size() == 2U);

	/* move constructor */
	auto list2 = std::move(list);
	CHECK(ToString(list2) == "cb");
	CHECK(list2.size() == 2U);
	CHECK(ToString(list) == "");
	CHECK(list.size() == 0U);

	/* move operator */
	list = std::move(list2);
	CHECK(ToString(list) == "cb");
	CHECK(list.size() == 2U);
	CHECK(ToString(list2) == "");
	CHECK(list2.size() == 0U);

	// insert_after()
	list.insert_after(list.begin(), items[0]);
	CHECK(ToString(list) == "cab");
	CHECK(list.size() == 3U);
}

TEST_CASE("IntrusiveForwardList: cached last element")
{
	using Item = CharItem;

	Item items[]{'a', 'b', 'c'};

	using List =IntrusiveForwardList<
		CharItem, IntrusiveForwardListBaseHookTraits<CharItem>,
		IntrusiveForwardListOptions{.cache_last = true}>;
	List list;
	CHECK(ToString(list) == "");
	list.reverse();
	CHECK(ToString(list) == "");

	/* test push_back() */

	for (auto &i : items)
		list.push_back(i);

	CHECK(ToString(list) == "abc");
	CHECK(&list.back() == &items[2]);

	list.clear();

	/* test push_back() again to see if clear() has worked */

	for (auto &i : items)
		list.push_back(i);

	CHECK(ToString(list) == "abc");
	CHECK(&list.back() == &items[2]);

	list.clear();

	for (auto &i : items)
		list.push_front(i);

	CHECK(ToString(list) == "cba");
	CHECK(&list.back() == &items[0]);

	list.erase_after(list.begin());
	CHECK(ToString(list) == "ca");
	CHECK(&list.back() == &items[0]);

	list.reverse();
	CHECK(ToString(list) == "ac");
	CHECK(&list.back() == &items[2]);

	list.erase_after(list.begin());
	CHECK(ToString(list) == "a");
	CHECK(&list.back() == &items[0]);

	list.reverse();
	CHECK(ToString(list) == "a");
	CHECK(&list.back() == &items[0]);

	list.pop_front();
	CHECK(ToString(list) == "");

	list.insert_after(list.before_begin(), items[0]);
	CHECK(ToString(list) == "a");
	CHECK(&list.back() == &items[0]);

	list.insert_after(list.before_begin(), items[1]);
	CHECK(ToString(list) == "ba");
	CHECK(&list.back() == &items[0]);

	list.pop_front();
	CHECK(ToString(list) == "a");
	CHECK(&list.back() == &items[0]);

	list.pop_front();
	CHECK(ToString(list) == "");

	for (auto &i : items)
		list.push_back(i);

	CHECK(ToString(list) == "abc");
	CHECK(&list.back() == &items[2]);

	/* move constructor */
	auto list2 = std::move(list);
	CHECK(ToString(list2) == "abc");
	CHECK(&list2.back() == &items[2]);
	CHECK(ToString(list) == "");

	/* move operator */
	list = std::move(list2);
	CHECK(ToString(list) == "abc");
	CHECK(&list.back() == &items[2]);
	CHECK(ToString(list2) == "");

	list.erase_after(list.begin());
	CHECK(ToString(list) == "ac");
	CHECK(&list.back() == &items[2]);

	list.erase_after(list.before_begin());
	CHECK(ToString(list) == "c");
	CHECK(&list.back() == &items[2]);

	// insert_after()
	list.insert_after(list.begin(), items[0]);
	CHECK(ToString(list) == "ca");
	CHECK(&list.back() == &items[0]);
}

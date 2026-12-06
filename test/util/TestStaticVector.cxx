// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/StaticVector.hxx"

#include <doctest/doctest.h>

#include <iterator>
#include <memory>
#include <type_traits>

namespace {

/**
 * A type that counts how many instances are currently alive, to verify
 * that destructors are invoked the correct number of times.
 */
struct Counted {
	static inline int live = 0;

	int value;

	explicit Counted(int _value) noexcept:value(_value) { ++live; }
	Counted(const Counted &src) noexcept:value(src.value) { ++live; }
	Counted(Counted &&src) noexcept:value(src.value) { ++live; }
	~Counted() noexcept { --live; }

	/* assignment reuses an existing instance, so it does not
	   change the live count */
	Counted &operator=(const Counted &) noexcept = default;
	Counted &operator=(Counted &&) noexcept = default;
};

} // anonymous namespace

/* The count assertions are REQUIRE where the following statement would
   dereference an element which may not exist at all when the size is
   wrong; the rest stayed CHECK. */

TEST_CASE("StaticVector: erase destroys the vacated slots")
{
	REQUIRE(Counted::live == 0);

	{
		StaticVector<Counted, 8> v;
		for (int i = 0; i < 5; ++i)
			v.emplace_back(i);
		REQUIRE(v.size() == 5u);
		REQUIRE(Counted::live == 5);

		/* erase a single element in the middle */
		v.erase(std::next(v.begin(), 1));
		CHECK(v.size() == 4u);
		CHECK(Counted::live == 4);

		/* erase a range of two elements */
		v.erase(std::next(v.begin(), 1), std::next(v.begin(), 3));
		CHECK(v.size() == 2u);
		CHECK(Counted::live == 2);

		/* the survivors are the expected ones, in order */
		CHECK(v[0].value == 0);
		CHECK(v[1].value == 4);
	}

	/* nothing leaked after the vector was destroyed */
	CHECK(Counted::live == 0);
}

TEST_CASE("StaticVector: trivial copy and move semantics")
{
	using Vector = StaticVector<int, 4>;

	CHECK(std::is_trivially_copy_constructible_v<Vector>);
	CHECK(std::is_nothrow_copy_constructible_v<Vector>);
	CHECK(std::is_trivially_copy_assignable_v<Vector>);
	CHECK(std::is_nothrow_copy_assignable_v<Vector>);
	CHECK(std::is_trivially_move_constructible_v<Vector>);
	CHECK(std::is_nothrow_move_constructible_v<Vector>);
	CHECK(std::is_trivially_move_assignable_v<Vector>);
	CHECK(std::is_nothrow_move_assignable_v<Vector>);

	Vector source;
	source.emplace_back(1);
	source.emplace_back(2);

	auto copied = source;
	REQUIRE(copied.size() == 2u);
	CHECK(copied[0] == 1);
	CHECK(copied[1] == 2);

	Vector copy_assigned;
	copy_assigned.emplace_back(9);
	copy_assigned = source;
	REQUIRE(copy_assigned.size() == 2u);
	CHECK(copy_assigned[0] == 1);
	CHECK(copy_assigned[1] == 2);

	auto moved = std::move(copied);
	REQUIRE(moved.size() == 2u);
	CHECK(moved[0] == 1);
	CHECK(moved[1] == 2);

	Vector move_assigned;
	move_assigned.emplace_back(7);
	move_assigned = std::move(copy_assigned);
	REQUIRE(move_assigned.size() == 2u);
	CHECK(move_assigned[0] == 1);
	CHECK(move_assigned[1] == 2);
}

class CopyMoveValue {
	std::unique_ptr<int> value;

public:
	explicit CopyMoveValue(int src)
		:value(std::make_unique<int>(src)) {}

	CopyMoveValue(const CopyMoveValue &src)
		:value(std::make_unique<int>(*src.value)) {}

	CopyMoveValue(CopyMoveValue &&) noexcept = default;

	CopyMoveValue &operator=(const CopyMoveValue &src)
	{
		if (this != &src)
			value = std::make_unique<int>(*src.value);

		return *this;
	}

	CopyMoveValue &operator=(CopyMoveValue &&) noexcept = default;

	int Get() const noexcept {
		return *value;
	}

	void Set(int src) noexcept {
		*value = src;
	}
};

TEST_CASE("StaticVector: non-trivial copy and move semantics")
{
	using Vector = StaticVector<CopyMoveValue, 4>;

	CHECK_FALSE(std::is_trivially_copy_constructible_v<Vector>);
	CHECK_FALSE(std::is_nothrow_copy_constructible_v<Vector>);
	CHECK_FALSE(std::is_trivially_copy_assignable_v<Vector>);
	CHECK_FALSE(std::is_nothrow_copy_assignable_v<Vector>);
	CHECK_FALSE(std::is_trivially_move_constructible_v<Vector>);
	CHECK(std::is_nothrow_move_constructible_v<Vector>);
	CHECK_FALSE(std::is_trivially_move_assignable_v<Vector>);
	CHECK(std::is_nothrow_move_assignable_v<Vector>);

	Vector source;
	source.emplace_back(1);
	source.emplace_back(2);

	auto copied = source;
	REQUIRE(copied.size() == 2u);
	CHECK(copied[0].Get() == 1);
	CHECK(copied[1].Get() == 2);

	copied[0].Set(10);
	CHECK(source[0].Get() == 1);

	Vector copy_assigned;
	copy_assigned.emplace_back(9);
	copy_assigned = source;
	REQUIRE(copy_assigned.size() == 2u);
	CHECK(copy_assigned[0].Get() == 1);
	CHECK(copy_assigned[1].Get() == 2);

	copy_assigned[1].Set(20);
	CHECK(source[1].Get() == 2);

	auto moved = std::move(copied);
	REQUIRE(moved.size() == 2u);
	CHECK(moved[0].Get() == 10);
	CHECK(moved[1].Get() == 2);

	Vector move_assigned;
	move_assigned.emplace_back(7);
	move_assigned = std::move(copy_assigned);
	REQUIRE(move_assigned.size() == 2u);
	CHECK(move_assigned[0].Get() == 1);
	CHECK(move_assigned[1].Get() == 20);
}

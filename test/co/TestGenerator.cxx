// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "co/Generator.hxx"

#include <doctest/doctest.h>

#ifdef __clang__
#pragma GCC diagnostic ignored "-Wunreachable-code-loop-increment"
#endif

namespace {

Co::Generator<int>
Empty()
{
	co_return;
}

Co::Generator<int>
CountTo3()
{
	co_yield 1;
	co_yield 2;
	co_yield 3;
}

struct Exception {};

Co::Generator<int>
ThrowAfter2()
{
	co_yield 1;
	co_yield 2;
	throw Exception{};
}

} // namespace

TEST_CASE("[co] Co::Generator: an empty generator")
{
	/*
	 * The reference wrote FAIL() as the loop body.  doctest does have
	 * FAIL(), but it aborts the test case, which would leave the loop
	 * count itself unchecked -- counting says the same thing and survives.
	 */
	int iterations = 0;
	for([[maybe_unused]] const int i : Empty())
		++iterations;

	CHECK(iterations == 0);
}

TEST_CASE("[co] Co::Generator: three values")
{
	int expected = 0;
	for (const int i : CountTo3())
		CHECK(i == ++expected);

	CHECK(expected == 3);
}

TEST_CASE("[co] Co::Generator: an exception in the generator")
{
	int expected = 0;
	bool thrown = false;

	/*
	 * A FAIL() behind the loop would have landed inside this try block,
	 * where doctest's own exception is not a Exception; a flag says
	 * plainly whether the loop ended because of the generator or because
	 * it ran out of values.
	 */
	try {
		for (const int i : ThrowAfter2())
			CHECK(i == ++expected);
	} catch (const Exception &) {
		thrown = true;
	}

	CHECK(thrown);
	CHECK(expected == 2);
}

TEST_CASE("[co] Co::Generator: breaking out of the loop")
{
	/* destroying the generator half-way must not run the coroutine to
	   its end */
	int expected = 0;
	for (const int i : CountTo3()) {
		CHECK(i == ++expected);
		if (i == 2)
			break;
	}

	CHECK(expected == 2);
}

TEST_CASE("[co] Co::Generator: two generators at once")
{
	/*
	 * New: the reference never held two generators at the same time,
	 * which is what mpd does when it walks two lists in lock step.  Each
	 * coroutine has to keep its own position.
	 *
	 * The Generator owns the coroutine frame (UniqueHandle), so it must
	 * outlive its iterators -- begin() on a temporary would hand out a
	 * dangling handle.
	 */
	const auto a_gen = CountTo3();
	const auto b_gen = CountTo3();

	auto a = a_gen.begin();
	auto b = b_gen.begin();

	CHECK(*a == 1);
	CHECK(*b == 1);

	++a;
	CHECK(*a == 2);
	CHECK(*b == 1);

	++b;
	++b;
	CHECK(*a == 2);
	CHECK(*b == 3);
	CHECK(a != a_gen.end());
	CHECK(b != b_gen.end());

	++a;
	++a;
	CHECK(a == a_gen.end());
	/* b stopped on its last value and knows nothing about a */
	CHECK(*b == 3);
	CHECK(b != b_gen.end());
}

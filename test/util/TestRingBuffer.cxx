// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/RingBuffer.hxx"
#include "util/SpanCast.hxx"

#include <doctest/doctest.h>

#include <array>
#include <string_view>

using std::string_view_literals::operator""sv;

TEST_CASE("RingBuffer: direct read and write")
{
	RingBuffer<char> b{3};

	CHECK(b.WriteAvailable() == 3U);
	CHECK(b.ReadAvailable() == 0U);
	CHECK(ToStringView(b.Read()) == ""sv);

	auto w = b.Write();
	CHECK(w.size() == 3U);

	w[0] = 'a';
	w[1] = 'b';

	b.Append(2);
	// "ab__"

	CHECK(b.WriteAvailable() == 1U);
	CHECK(b.Read().size() == 2U);
	CHECK(b.ReadAvailable() == 2U);
	CHECK(ToStringView(b.Read()) == "ab"sv);

	b.Consume(1);
	// "_b__"

	CHECK(b.WriteAvailable() == 2U);
	CHECK(b.ReadAvailable() == 1U);
	CHECK(ToStringView(b.Read()) == "b"sv);

	w = b.Write();
	CHECK(w.size() == 2U);
	w[0] = 'c';
	w[1] = 'd';
	b.Append(2);
	// "_bcd"

	CHECK(b.WriteAvailable() == 0U);
	CHECK(b.ReadAvailable() == 3U);
	CHECK(ToStringView(b.Read()) == "bcd"sv);

	b.Consume(1);
	// "__cd"

	CHECK(b.WriteAvailable() == 1U);
	CHECK(b.ReadAvailable() == 2U);
	CHECK(ToStringView(b.Read()) == "cd"sv);

	w = b.Write();
	CHECK(w.size() == 1U);
	w[0] = 'e';
	b.Append(1);
	// "e_cd"

	CHECK(b.WriteAvailable() == 0U);
	CHECK(b.ReadAvailable() == 3U);
	CHECK(ToStringView(b.Read()) == "cd"sv);

	b.Consume(2);
	// "e___"

	CHECK(b.WriteAvailable() == 2U);
	CHECK(b.ReadAvailable() == 1U);
	CHECK(ToStringView(b.Read()) == "e"sv);
}

TEST_CASE("RingBuffer: ReadTo and WriteFrom")
{
	RingBuffer<char> b{4};

	CHECK(b.WriteAvailable() == 4U);
	CHECK(b.ReadAvailable() == 0U);

	CHECK(b.WriteFrom(std::span{"abcdef"sv}) == 4U);
	// "abcd_"

	CHECK(b.WriteAvailable() == 0U);
	CHECK(b.ReadAvailable() == 4U);

	{
		std::array<char, 3> d;
		CHECK(b.ReadTo(d) == 3U);
		// "___d_"

		CHECK(ToStringView(d) == "abc"sv);
	}

	CHECK(b.WriteAvailable() == 3U);
	CHECK(b.ReadAvailable() == 1U);

	CHECK(b.WriteFrom(std::span{"gh"sv}) == 2U);
	// "h__dg"

	CHECK(b.WriteAvailable() == 1U);
	CHECK(b.ReadAvailable() == 3U);

	{
		std::array<char, 5> d;
		CHECK(b.ReadTo(d) == 3U);
		// "_____"

		CHECK(ToStringView(d).substr(0, 3) == "dgh"sv);
	}

	CHECK(b.WriteAvailable() == 4U);
	CHECK(b.ReadAvailable() == 0U);
}

TEST_CASE("RingBuffer: ReadFramesTo")
{
	RingBuffer<char> b{8};

	CHECK(b.WriteFrom(std::span{"abcdefgh"sv}) == 8U);
	// "abcdefgh_"

	{
		/* the destination buffer is not a multiple of the
		   frame size; only whole frames may be read */
		std::array<char, 5> d;
		CHECK(b.ReadFramesTo(d, 3) == 3U);
		// "___defgh_"

		CHECK(ToStringView(d).substr(0, 3) == "abc"sv);
	}

	CHECK(b.ReadAvailable() == 5U);

	{
		/* this time, the amount of available data is not a
		   multiple of the frame size */
		std::array<char, 8> d;
		CHECK(b.ReadFramesTo(d, 3) == 3U);
		// "______gh_"

		CHECK(ToStringView(d).substr(0, 3) == "def"sv);
	}

	CHECK(b.ReadAvailable() == 2U);

	{
		/* not enough data for one frame */
		std::array<char, 8> d;
		CHECK(b.ReadFramesTo(d, 3) == 0U);
	}

	CHECK(b.ReadAvailable() == 2U);

	/* now check the same with a read which wraps around the end
	   of the ring buffer */

	CHECK(b.WriteFrom(std::span{"ijklmn"sv}) == 6U);
	// "jklmn_ghi"

	CHECK(b.ReadAvailable() == 8U);

	{
		std::array<char, 5> d;
		CHECK(b.ReadFramesTo(d, 2) == 4U);
		// "_klmn____"

		CHECK(ToStringView(d).substr(0, 4) == "ghij"sv);
	}

	CHECK(b.ReadAvailable() == 4U);

	{
		std::array<char, 4> d;
		CHECK(b.ReadFramesTo(d, 2) == 4U);
		// "_________"

		CHECK(ToStringView(d) == "klmn"sv);
	}

	CHECK(b.ReadAvailable() == 0U);
}

TEST_CASE("RingBuffer: WriteFramesFrom")
{
	RingBuffer<char> b{8};

	{
		/* the source buffer is not a multiple of the frame
		   size; only whole frames may be written */
		CHECK(b.WriteFramesFrom(std::span{"abcde"sv}, 3) == 3U);
		// "abc______"

		CHECK(b.ReadAvailable() == 3U);
		CHECK(ToStringView(b.Read()) == "abc"sv);
	}

	{
		/* this time, the amount of free space is not a
		   multiple of the frame size */
		CHECK(b.WriteFramesFrom(std::span{"defghijk"sv}, 3) == 3U);
		// "abcdef___"

		CHECK(b.WriteAvailable() == 2U);
		CHECK(ToStringView(b.Read()) == "abcdef"sv);
	}

	{
		/* not enough space for one frame */
		CHECK(b.WriteFramesFrom(std::span{"ghi"sv}, 3) == 0U);

		CHECK(b.WriteAvailable() == 2U);
		CHECK(ToStringView(b.Read()) == "abcdef"sv);
	}
}

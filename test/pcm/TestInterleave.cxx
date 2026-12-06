// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "pcm/Interleave.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

template<typename T>
static void
TestInterleaveN()
{
	static constexpr T src1[] = { 1, 4, 7 };
	static constexpr T src2[] = { 2, 5, 8 };
	static constexpr T src3[] = { 3, 6, 9 };
	static constexpr const T *src_all[] = { src1, src2, src3 };

	static constexpr size_t n_frames = std::size(src1);
	static constexpr unsigned channels = std::size(src_all);

	static const std::span<const void *const> src{
		(const void *const*)src_all,
		channels,
	};

	/* one sample too many in the buffer: the extra slot must still hold
	   the poison, which is what shows that nothing was written past the
	   end */
	static constexpr T poison = T(0xdeadbeef);
	T dest[n_frames * channels + 1];
	std::fill_n(dest, std::size(dest), poison);

	PcmInterleave(dest, src, n_frames, sizeof(T));

	CHECK_EQ(T(1), dest[0]);
	CHECK_EQ(T(2), dest[1]);
	CHECK_EQ(T(3), dest[2]);
	CHECK_EQ(T(4), dest[3]);
	CHECK_EQ(T(5), dest[4]);
	CHECK_EQ(T(6), dest[5]);
	CHECK_EQ(T(7), dest[6]);
	CHECK_EQ(T(8), dest[7]);
	CHECK_EQ(T(9), dest[8]);
	CHECK_EQ(poison, dest[9]);
}

} // namespace

TEST_CASE("[pcm] PcmInterleave: 8 bit samples")
{
	TestInterleaveN<uint8_t>();
}

TEST_CASE("[pcm] PcmInterleave: 16 bit samples")
{
	TestInterleaveN<uint16_t>();
}

TEST_CASE("[pcm] PcmInterleave: 24 bit samples")
{
	using T = uint8_t;
	static constexpr T src1[] = { 1, 2, 3, 4, 5, 6 };
	static constexpr T src2[] = { 7, 8, 9, 10, 11, 12 };
	static constexpr T src3[] = { 13, 14, 15, 16, 17, 18 };
	static constexpr const T *src_all[] = { src1, src2, src3 };

	static constexpr size_t n_frames = std::size(src1) / 3;
	static constexpr unsigned channels = std::size(src_all);

	static const std::span<const void *const> src{
		(const void *const*)src_all,
		channels,
	};

	static constexpr T poison = 0xff;
	T dest[n_frames * channels * 3 + 1];
	std::fill_n(dest, std::size(dest), poison);

	PcmInterleave(dest, src, n_frames, 3);

	CHECK_EQ(T(1), dest[0]);
	CHECK_EQ(T(2), dest[1]);
	CHECK_EQ(T(3), dest[2]);
	CHECK_EQ(T(7), dest[3]);
	CHECK_EQ(T(8), dest[4]);
	CHECK_EQ(T(9), dest[5]);
	CHECK_EQ(T(13), dest[6]);
	CHECK_EQ(T(14), dest[7]);
	CHECK_EQ(T(15), dest[8]);
	CHECK_EQ(T(4), dest[9]);
	CHECK_EQ(T(5), dest[10]);
	CHECK_EQ(T(6), dest[11]);
	CHECK_EQ(T(10), dest[12]);
	CHECK_EQ(T(11), dest[13]);
	CHECK_EQ(T(12), dest[14]);
	CHECK_EQ(T(16), dest[15]);
	CHECK_EQ(T(17), dest[16]);
	CHECK_EQ(T(18), dest[17]);
	CHECK_EQ(poison, dest[18]);
}

TEST_CASE("[pcm] PcmInterleave: 32 bit samples")
{
	/* The reference passed uint8_t here, a leftover from the 8 bit case,
	   so no 32 bit sample width was covered anywhere in the suite. */
	TestInterleaveN<uint32_t>();
}

TEST_CASE("[pcm] PcmInterleave: 64 bit samples")
{
	TestInterleaveN<uint64_t>();
}

/*
 * Two channels take their own fast path (PcmInterleaveT() has a dedicated
 * case 2 which the three-channel helper above never reaches), so that
 * specialisation needs a case of its own.
 */
TEST_CASE("[pcm] PcmInterleave: stereo fast path")
{
	static constexpr uint16_t src1[] = { 1, 2, 3 };
	static constexpr uint16_t src2[] = { 4, 5, 6 };
	static constexpr const uint16_t *src_all[] = { src1, src2 };

	static constexpr size_t n_frames = std::size(src1);
	static constexpr unsigned channels = std::size(src_all);

	static const std::span<const void *const> src{
		(const void *const*)src_all,
		channels,
	};

	static constexpr uint16_t poison = 0xbeef;
	uint16_t dest[n_frames * channels + 1];
	std::fill_n(dest, std::size(dest), poison);

	PcmInterleave(dest, src, n_frames, sizeof(uint16_t));

	CHECK_EQ(uint16_t(1), dest[0]);
	CHECK_EQ(uint16_t(4), dest[1]);
	CHECK_EQ(uint16_t(2), dest[2]);
	CHECK_EQ(uint16_t(5), dest[3]);
	CHECK_EQ(uint16_t(3), dest[4]);
	CHECK_EQ(uint16_t(6), dest[5]);
	CHECK_EQ(poison, dest[6]);
}

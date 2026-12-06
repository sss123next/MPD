// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "PcmTestUtil.hxx"
#include "pcm/PcmFormat.hxx"
#include "pcm/Dither.hxx"
#include "pcm/Buffer.hxx"
#include "pcm/SampleFormat.hxx"

#include <cstdlib>

TEST_CASE("[pcm] pcm_convert_to_16: from 8 bit")
{
	constexpr size_t N = 509;
	const auto src = TestDataBuffer<int8_t, N>();

	PcmBuffer buffer;

	PcmDither dither;
	auto d = pcm_convert_to_16(buffer, dither, SampleFormat::S8, src);
	CHECK_EQ(N, d.size());

	for (size_t i = 0; i < N; ++i)
		CHECK_EQ(int(src[i]), d[i] >> 8);
}

TEST_CASE("[pcm] pcm_convert_to_24: from 16 bit")
{
	constexpr size_t N = 509;
	const auto src = TestDataBuffer<int16_t, N>();

	PcmBuffer buffer;

	auto d = pcm_convert_to_24(buffer, SampleFormat::S16, src);
	CHECK_EQ(N, d.size());

	for (size_t i = 0; i < N; ++i)
		CHECK_EQ(int(src[i]), d[i] >> 8);
}

/*
 * The only narrowing conversion in this area -- Convert32To24 is the single
 * user of RightShiftSampleConvert.  Every case above widens, so the shift
 * there could be off by any amount without a single CHECK noticing it.
 */
TEST_CASE("[pcm] pcm_convert_to_24: from 32 bit")
{
	constexpr size_t N = 509;
	const auto src = TestDataBuffer<int32_t, N>();

	PcmBuffer buffer;

	auto d = pcm_convert_to_24(buffer, SampleFormat::S32, src);
	CHECK_EQ(N, d.size());

	for (size_t i = 0; i < N; ++i)
		CHECK_EQ(src[i] >> 8, d[i]);
}

TEST_CASE("[pcm] pcm_convert_to_32: from 16 bit")
{
	constexpr size_t N = 509;
	const auto src = TestDataBuffer<int16_t, N>();

	PcmBuffer buffer;

	auto d = pcm_convert_to_32(buffer, SampleFormat::S16, src);
	CHECK_EQ(N, d.size());

	for (size_t i = 0; i < N; ++i)
		CHECK_EQ(int(src[i]), d[i] >> 16);
}

TEST_CASE("[pcm] float round trip through 16 bit")
{
	constexpr size_t N = 509;
	const auto src = TestDataBuffer<int16_t, N>();

	PcmBuffer buffer1, buffer2;

	auto f = pcm_convert_to_float(buffer1, SampleFormat::S16, src);
	CHECK_EQ(N, f.size());

	for (size_t i = 0; i != f.size(); ++i) {
		CHECK_GE(f[i], -1.f);
		CHECK_LE(f[i], 1.f);
	}

	PcmDither dither;

	auto d = pcm_convert_to_16(buffer2, dither,
				   SampleFormat::FLOAT,
				   std::as_bytes(f));
	CHECK_EQ(N, d.size());

	for (size_t i = 0; i < N; ++i)
		CHECK_EQ(src[i], d[i]);

	/* check if clamping works */
	auto *writable = const_cast<float *>(f.data());
	*writable++ = 1.01;
	*writable++ = 10;
	*writable++ = -1.01;
	*writable++ = -10;

	d = pcm_convert_to_16(buffer2, dither,
			      SampleFormat::FLOAT,
			      std::as_bytes(f));
	CHECK_EQ(N, d.size());

	CHECK_EQ(32767, int(d[0]));
	CHECK_EQ(32767, int(d[1]));
	CHECK_EQ(-32768, int(d[2]));
	CHECK_EQ(-32768, int(d[3]));

	for (size_t i = 4; i < N; ++i)
		CHECK_EQ(src[i], d[i]);
}

TEST_CASE("[pcm] float round trip through 32 bit")
{
	constexpr size_t N = 509;
	const auto src = TestDataBuffer<int32_t, N>();

	PcmBuffer buffer1, buffer2;

	auto f = pcm_convert_to_float(buffer1, SampleFormat::S32, src);
	CHECK_EQ(N, f.size());

	for (size_t i = 0; i != f.size(); ++i) {
		CHECK_GE(f[i], -1.f);
		CHECK_LE(f[i], 1.f);
	}

	auto d = pcm_convert_to_32(buffer2,
				   SampleFormat::FLOAT,
				   std::as_bytes(f));
	CHECK_EQ(N, d.size());

	/* a float holds fewer mantissa bits than int32_t, so the round trip
	   is allowed to drift by this much (doctest's Approx is relative and
	   useless across zero) */
	constexpr int64_t error = 64;

	for (size_t i = 0; i < N; ++i)
		CHECK(std::abs(int64_t{src[i]} - int64_t{d[i]}) <= error);

	/* check if clamping works */
	auto *writable = const_cast<float *>(f.data());
	*writable++ = 1.01;
	*writable++ = 10;
	*writable++ = -1.01;
	*writable++ = -10;

	d = pcm_convert_to_32(buffer2,
			      SampleFormat::FLOAT,
			      std::as_bytes(f));
	CHECK_EQ(N, d.size());

	CHECK_EQ(2147483647, int(d[0]));
	CHECK_EQ(2147483647, int(d[1]));
	CHECK_EQ(-2147483648, int(d[2]));
	CHECK_EQ(-2147483648, int(d[3]));

	for (size_t i = 4; i < N; ++i)
		CHECK(std::abs(int64_t{src[i]} - int64_t{d[i]}) <= error);
}

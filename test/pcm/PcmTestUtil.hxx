// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/**
 * Shared helpers of the PCM test suite: pseudo-random sample buffers and
 * a comparison with a tolerance.  Ported from the meson-era
 * test/test_pcm_util.hxx.
 */

#pragma once

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>

template<typename T>
struct RandomInt {
	typedef std::minstd_rand Engine;
	Engine engine;

	static_assert(sizeof(T) <= sizeof(Engine::result_type),
		      "RNG result type too small");

	T operator()() {
		return T(engine());
	}
};

/** Generates 24 bit signed values stored in an #int32_t. */
struct RandomInt24 : RandomInt<int32_t> {
	int32_t operator()() {
		auto t = RandomInt::operator()();
		t &= 0xffffff;
		if (t & 0x800000)
			t |= 0xff000000;
		return t;
	}
};

struct RandomFloat {
	std::mt19937 gen;
	std::uniform_real_distribution<float> dis;

	RandomFloat():gen(std::random_device()()), dis(-1.0, 1.0) {}

	float operator()() {
		return dis(gen);
	}
};

/**
 * A fixed-size buffer of pseudo-random samples.  The conversion
 * operators hand out the buffer as a pointer or as a byte span, which is
 * what the functions under test take.
 */
template<typename T, size_t N>
class TestDataBuffer : std::array<T, N> {
public:
	using typename std::array<T, N>::const_pointer;
	using std::array<T, N>::size;
	using std::array<T, N>::begin;
	using std::array<T, N>::end;
	using std::array<T, N>::operator[];

	/*
	 * A forwarding reference here, not the by-value parameter the meson-era
	 * original used: two buffers built from one generator have to differ,
	 * otherwise every comparison between them is vacuous.  With pass-by-
	 * value the generator copy is discarded, each buffer restarts the same
	 * sequence, and TestMix() ended up mixing a buffer with an identical
	 * copy of itself -- no volume or crossfade error could be seen.
	 */
	template<typename G=RandomInt<T>>
	TestDataBuffer(G &&g=G()):std::array<T, N>() {
		for (auto &i : *this)
			i = g();
	}

	operator typename std::array<T, N>::const_pointer() const {
		return begin();
	}

	operator std::span<const T>() const {
		return { begin(), size() };
	}

	operator std::span<const std::byte>() const {
		return { (const std::byte *)begin(), size() * sizeof(T) };
	}
};

/**
 * Compares two sample buffers element-wise; each element may differ by at
 * most @p tolerance (dithering and mixing round, so an exact match is not
 * what the code under test promises).
 */
template<typename T>
void
AssertEqualWithTolerance(const T &a, const T &b, unsigned tolerance)
{
	CHECK_EQ(a.size(), b.size());

	for(std::size_t i = 0; i < a.size(); ++i) {
		const int64_t x = a[i], y = b[i];

		CHECK_GE(x, y - int64_t(tolerance));
		CHECK_LE(x, y + int64_t(tolerance));
	}
}

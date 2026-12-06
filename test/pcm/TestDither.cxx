// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Including pcm/Dither.cxx rather than linking it, exactly as the meson-era
 * reference (test/test_pcm_dither.cxx) did.  Not a shortcut: the
 * definitions of Dither24To16()/Dither32To16() in that file are marked
 * `inline`, so libpcm_basic.a holds no such symbol at all (measured with
 * `nm -C`: not one dither24/dither32 symbol, defined or undefined), and no
 * link line can supply them.  This is how the production code gets them
 * too -- src/pcm/PcmFormat.cxx, Mix.cxx and Volume.cxx each include
 * Dither.cxx for the same reason.
 */

#include "PcmTestUtil.hxx"
#include "pcm/Dither.cxx"

TEST_CASE("[pcm] PcmDither: Dither24To16")
{
	constexpr unsigned N = 509;
	const auto src = TestDataBuffer<int32_t, N>(RandomInt24());

	int16_t dest[N];
	PcmDither dither;
	dither.Dither24To16(dest, src.begin(), src.end());

	for (unsigned i = 0; i < N; ++i) {
		CHECK_GE(dest[i], (src[i] >> 8) - 8);
		CHECK_LT(dest[i], (src[i] >> 8) + 8);
	}
}

TEST_CASE("[pcm] PcmDither: Dither32To16")
{
	constexpr unsigned N = 509;
	const auto src = TestDataBuffer<int32_t, N>();

	int16_t dest[N];
	PcmDither dither;
	dither.Dither32To16(dest, src.begin(), src.end());

	for (unsigned i = 0; i < N; ++i) {
		CHECK_GE(dest[i], (src[i] >> 16) - 8);
		CHECK_LT(dest[i], (src[i] >> 16) + 8);
	}
}

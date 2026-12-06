// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Unit tests for mixramp_interpolate().
 *
 * The function is static in src/player/CrossFade.cxx, so the meson reference
 * (test/tag/meson.build before 174a842fc) included that translation unit
 * here and this test does the same -- which is also why the `player` library
 * must not be linked into this executable: it carries its own copy of these
 * definitions.
 */
#include "player/CrossFade.cxx"

#include <doctest/doctest.h>

#include <cmath>

TEST_CASE("[tag] MixRamp: interpolating a ramp list")
{
	static constexpr char ramp[] = "1.0 0.00;3.0 0.10;6.0 2.50;";

	/*
	 * mixramp_interpolate() only reads the list (ParseFloat() takes a
	 * const char*), so the literal can be passed straight in -- the
	 * reference strdup()ed and free()d a copy in front of every single
	 * call.
	 *
	 * gtest's EXPECT_NEAR() is an absolute margin while doctest::Approx()
	 * counts a relative epsilon, so the margin is spelled out here rather
	 * than translated into a scale factor that would change with the
	 * expected value.
	 */
	CHECK(std::abs(mixramp_interpolate(ramp, 0).count() - 0.0) <= 0.05);
	CHECK(std::abs(mixramp_interpolate(ramp, 1).count() - 0.0) <= 0.005);
	CHECK(std::abs(mixramp_interpolate(ramp, 3).count() - 0.1) <= 0.005);
	CHECK(std::abs(mixramp_interpolate(ramp, 6).count() - 2.5) <= 0.01);
	CHECK(std::abs(mixramp_interpolate(ramp, 2).count() - 0.05) <= 0.05);
	CHECK(std::abs(mixramp_interpolate(ramp, 4).count() - 0.9) <= 0.05);
	CHECK(std::abs(mixramp_interpolate(ramp, 4.5).count() - 1.3) <= 0.05);
	CHECK(std::abs(mixramp_interpolate(ramp, 5).count() - 1.7) <= 0.05);

	/* past the last entry of the list there is no overlap left */
	CHECK(mixramp_interpolate(ramp, 6.1) < FloatDuration::zero());
}

TEST_CASE("[tag] MixRamp: a ramp list that cannot be parsed")
{
	static constexpr char ramp[] = "1.0 0.00;3.0 0.10;6.0 2.50;";

	/*
	 * New: the reference covered no broken list at all, although mpd
	 * reads this string out of a tag.  Everything that is not a
	 * "<dB> <seconds>;" pair ends the list, and reaching the end without
	 * a match is signalled by a negative duration.
	 */
	CHECK(mixramp_interpolate("", 0) < FloatDuration::zero());
	CHECK(mixramp_interpolate("foo", 0) < FloatDuration::zero());
	/* a dB value without the space that must separate it from the time */
	CHECK(mixramp_interpolate("1.0", 0) < FloatDuration::zero());
	/* the time is missing */
	CHECK(mixramp_interpolate("1.0 ", 0) < FloatDuration::zero());

	/* a list that ends after one pair is still a list */
	static constexpr char single[] = "0.5 1.5;";
	CHECK(std::abs(mixramp_interpolate(single, 0.5).count() - 1.5) <= 0.005);
}

TEST_CASE("[tag] MixRamp: interpolating below the first entry")
{
	static constexpr char ramp[] = "1.0 0.00;3.0 0.10;6.0 2.50;";

	/*
	 * New: for a required dB below the first entry there is no previous
	 * pair to interpolate from, so the first duration is the floor --
	 * mixramp_interpolate() returns it instead of extrapolating into
	 * negative time.
	 */
	CHECK(std::abs(mixramp_interpolate(ramp, 0.5).count() - 0.0) <= 0.005);
}

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "pcm/AudioFormat.hxx"
#include "pcm/AudioParser.hxx"
#include "util/StringBuffer.hxx"

#include <doctest/doctest.h>

#include <string_view>

using std::string_view_literals::operator""sv;

/**
 * #AudioFormat has no operator<<, so doctest would print both sides of a
 * failing comparison as "{?}".  MPD's own ToString() renders exactly the
 * notation these cases are written in.
 */
namespace doctest {
template<>
struct StringMaker<AudioFormat> {
	static String convert(const AudioFormat &af) {
		return ToString(af).c_str();
	}
};
}

namespace {

struct AudioFormatStringTest {
	AudioFormat af;
	std::string_view s;
};

constexpr AudioFormatStringTest af_string_tests[] = {
	{ AudioFormat(44100, SampleFormat::S8, 1), "44100:8:1"sv },
	{ AudioFormat(44100, SampleFormat::S16, 2), "44100:16:2"sv },
	{ AudioFormat(48000, SampleFormat::S24_P32, 6), "48000:24:6"sv },
	{ AudioFormat(192000, SampleFormat::FLOAT, 2), "192000:f:2"sv },
	{ AudioFormat(352801, SampleFormat::DSD, 2), "352801:dsd:2"sv },
	/* a rate which is a multiple of 44100 has a shorthand */
	{ AudioFormat(352800, SampleFormat::DSD, 2), "dsd64:2"sv },
};

constexpr AudioFormatStringTest af_mask_tests[] = {
	{ AudioFormat(44100, SampleFormat::UNDEFINED, 1), "44100:*:1"sv },
	{ AudioFormat(44100, SampleFormat::S16, 0), "44100:16:*"sv },
	{ AudioFormat(0, SampleFormat::S24_P32, 6), "*:24:6"sv },
	{ AudioFormat::Undefined(), "*:*:*"sv },
};

} // namespace

TEST_CASE("[pcm] AudioFormat: ToString")
{
	for (const auto &i : af_string_tests) {
		const auto rendered = ToString(i.af);
		CHECK(std::string_view{rendered.c_str()} == i.s);
	}
}

TEST_CASE("[pcm] AudioFormat: ParseAudioFormat")
{
	for (const auto &i : af_string_tests) {
		/* the full notation is accepted with and without allowing
		   masks */
		CHECK(i.af == ParseAudioFormat(i.s, false));
		CHECK(i.af == ParseAudioFormat(i.s, true));
	}

	/* masks only where they are allowed */
	for (const auto &i : af_mask_tests)
		CHECK(i.af == ParseAudioFormat(i.s, true));
}

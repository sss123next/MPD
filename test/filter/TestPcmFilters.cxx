// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * The three software PCM plugins which need neither configuration nor an
 * optional dependency: convert, volume and normalize.  Every number here is
 * what the filter actually produced.
 */

#include "filter/Filter.hxx"
#include "filter/Prepared.hxx"
#include "filter/plugins/ConvertFilterPlugin.hxx"
#include "filter/plugins/NormalizeFilterPlugin.hxx"
#include "filter/plugins/VolumeFilterPlugin.hxx"
#include "pcm/AudioFormat.hxx"
#include "pcm/SampleFormat.hxx"
#include "pcm/Volume.hxx"
#include "util/SpanCast.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <span>

namespace {

constexpr AudioFormat float_format{44100, SampleFormat::FLOAT, 2};
constexpr AudioFormat s16_format{44100, SampleFormat::S16, 2};
constexpr AudioFormat s24_p32_format{44100, SampleFormat::S24_P32, 2};
constexpr AudioFormat s32_format{44100, SampleFormat::S32, 2};

} // namespace

TEST_CASE("[filter] convert scales float down to signed 16 bit")
{
	auto filter = convert_filter_new(float_format, s16_format);
	CHECK(filter->GetOutAudioFormat() == s16_format);

	static const float in[6] = {0.5f, -0.5f, 0.25f, 1.0f, -1.0f, 0.0f};
	static const int16_t expected[6] = {16384, -16384, 8192, 32767, -32768, 0};
	const auto out = filter->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(out.size() == sizeof(expected));
	const auto samples = FromBytesStrict<const int16_t>(out);
	REQUIRE(samples.size() == std::size(expected));
	CHECK(std::equal(samples.begin(), samples.end(), std::begin(expected)));

	/* nothing is held back across whole frames */
	CHECK(filter->Flush().empty());
}

TEST_CASE("[filter] convert scales signed 16 bit up to float")
{
	auto filter = convert_filter_new(s16_format, float_format);
	CHECK(filter->GetOutAudioFormat() == float_format);

	static const int16_t in[5] = {0, 16384, -16384, 32767, -32768};
	static const float expected[5] = {0.0f, 0.5f, -0.5f,
		32767.0f / 32768.0f, -1.0f};
	const auto out = filter->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(out.size() == sizeof(expected));
	const auto samples = FromBytesStrict<const float>(out);
	REQUIRE(samples.size() == std::size(expected));
	CHECK(std::equal(samples.begin(), samples.end(), std::begin(expected)));
}

TEST_CASE("[filter] converting to the input format copies nothing")
{
	static const int16_t in[5] = {0, 16384, -16384, 32767, -32768};

	auto filter = convert_filter_new(s16_format, s16_format);
	CHECK(filter->GetOutAudioFormat() == s16_format);

	/* the no-op shortcut hands back the callers buffer */
	const auto out = filter->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(out.data() == (const std::byte *)in);
	CHECK(out.size() == sizeof(in));
	CHECK(filter->Flush().empty());
}

TEST_CASE("[filter] a prepared converter is inert until it learns the format")
{
	static const float in[2] = {0.5f, -0.25f};

	AudioFormat af = float_format;
	auto filter = convert_filter_prepare()->Open(af);
	CHECK(filter->GetOutAudioFormat() == float_format);

	/* without a target format it is the no-op shortcut */
	const auto passthrough = filter->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(passthrough.data() == (const std::byte *)in);
	CHECK(passthrough.size() == sizeof(in));

	convert_filter_set(filter.get(), s16_format);
	CHECK(filter->GetOutAudioFormat() == s16_format);
	static const float full[2] = {1.0f, -1.0f};
	static const int16_t expected[2] = {32767, -32768};
	const auto converted = filter->FilterPCM(std::as_bytes(std::span{full}));
	CHECK(converted.size() == sizeof(expected));
	const auto samples = FromBytesStrict<const int16_t>(converted);
	REQUIRE(samples.size() == std::size(expected));
	CHECK(std::equal(samples.begin(), samples.end(), std::begin(expected)));

	/* asking for the input format again returns to the shortcut */
	convert_filter_set(filter.get(), float_format);
	CHECK(filter->GetOutAudioFormat() == float_format);
	const auto back = filter->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(back.data() == (const std::byte *)in);
}

TEST_CASE("[filter] volume raises 16 bit input to 24 in 32")
{
	static const int16_t in[5] = {0, 1000, -1000, 32767, -32768};
	const auto bytes = std::as_bytes(std::span{in});

	auto prepared = volume_filter_prepare();
	AudioFormat af = s16_format;
	auto filter = prepared->Open(af);

	/* the caller keeps sending 16 bit, the filter emits 24 bit in a
	   32 bit container, four times the bytes */
	CHECK(af == s16_format);
	CHECK(filter->GetOutAudioFormat() == s24_p32_format);
	CHECK(volume_filter_get(filter.get()) == PCM_VOLUME_1);

	static const int32_t at_one[5] = {0, 256000, -256000, 8388352, -8388608};
	{
		const auto out = filter->FilterPCM(bytes);
		CHECK(out.size() == sizeof(at_one));
		const auto samples = FromBytesStrict<const int32_t>(out);
		REQUIRE(samples.size() == std::size(at_one));
		CHECK(std::equal(samples.begin(), samples.end(), std::begin(at_one)));
	}

	volume_filter_set(filter.get(), PCM_VOLUME_1 / 2);
	CHECK(volume_filter_get(filter.get()) == PCM_VOLUME_1 / 2);
	static const int32_t at_half[5] = {0, 128000, -128000, 4194176, -4194304};
	{
		const auto out = filter->FilterPCM(bytes);
		const auto samples = FromBytesStrict<const int32_t>(out);
		REQUIRE(samples.size() == std::size(at_half));
		CHECK(std::equal(samples.begin(), samples.end(), std::begin(at_half)));
	}

	/* silence keeps the size of the output, not its content */
	volume_filter_set(filter.get(), 0);
	{
		const auto out = filter->FilterPCM(bytes);
		CHECK(out.size() == sizeof(at_one));
		for (const int32_t sample : FromBytesStrict<const int32_t>(out))
			CHECK(sample == 0);
	}

	/* above unity the same scale simply continues */
	volume_filter_set(filter.get(), PCM_VOLUME_1 * 2);
	static const int32_t at_double[5] = {0, 512000, -512000, 16776704, -16777216};
	{
		const auto out = filter->FilterPCM(bytes);
		const auto samples = FromBytesStrict<const int32_t>(out);
		REQUIRE(samples.size() == std::size(at_double));
		CHECK(std::equal(samples.begin(), samples.end(), std::begin(at_double)));
	}
}

TEST_CASE("[filter] volume scales floating point without converting it")
{
	static const float in[3] = {0.5f, -0.25f, 1.0f};
	const auto bytes = std::as_bytes(std::span{in});

	AudioFormat af = float_format;
	auto filter = volume_filter_prepare()->Open(af);
	CHECK(filter->GetOutAudioFormat() == float_format);

	/* at unity there is neither conversion nor copying */
	const auto at_one = filter->FilterPCM(bytes);
	CHECK(at_one.data() == (const std::byte *)in);
	CHECK(at_one.size() == sizeof(in));

	volume_filter_set(filter.get(), PCM_VOLUME_1 / 4);
	static const float expected[3] = {0.125f, -0.0625f, 0.25f};
	const auto out = filter->FilterPCM(bytes);
	CHECK(out.size() == sizeof(expected));
	const auto samples = FromBytesStrict<const float>(out);
	REQUIRE(samples.size() == std::size(expected));
	CHECK(std::equal(samples.begin(), samples.end(), std::begin(expected)));
}

TEST_CASE("[filter] volume leaves 32 bit and 8 bit input alone")
{
	static const int32_t in[2] = {1000000, -1000000};

	AudioFormat af = s32_format;
	auto filter = volume_filter_prepare()->Open(af);
	CHECK(filter->GetOutAudioFormat() == s32_format);
	/* no conversion is possible for 32 bit, so at unity nothing at all
	   happens to the buffer */
	const auto out = filter->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(out.data() == (const std::byte *)in);

	AudioFormat s8{44100, SampleFormat::S8, 2};
	auto narrow = volume_filter_prepare()->Open(s8);
	CHECK(narrow->GetOutAudioFormat() == (AudioFormat{44100, SampleFormat::S8, 2}));
}

TEST_CASE("[filter] normalize demands 16 bit integer input")
{
	AudioFormat af = float_format;
	auto filter = normalize_filter_prepare()->Open(af);
	CHECK(af == s16_format);
	CHECK(filter->GetOutAudioFormat() == s16_format);
}

TEST_CASE("[filter] normalize raises quiet input one step at a time")
{
	static const int16_t quiet[4] = {4096, -4096, 4096, -4096};
	const auto bytes = std::as_bytes(std::span{quiet});

	static const int16_t step1[4] = {4096, -4096, 4096, -4096};
	static const int16_t step2[4] = {4096, -4108, 4120, -4132};
	static const int16_t step3[4] = {4144, -4152, 4160, -4168};
	static const int16_t step4[4] = {4188, -4196, 4204, -4212};
	const std::span<const int16_t> steps[4] = {
		std::span{step1}, std::span{step2}, std::span{step3}, std::span{step4},
	};

	AudioFormat af = s16_format;
	auto filter = normalize_filter_prepare()->Open(af);

	/* the first block passes through while the gain history fills
	   up, then the correction creeps in one notch per block */
	for (const auto expected : steps) {
		const auto out = filter->FilterPCM(bytes);
		CHECK(out.size() == sizeof(quiet));
		const auto samples = FromBytesStrict<const int16_t>(out);
		REQUIRE(samples.size() == expected.size());
		CHECK(std::equal(samples.begin(), samples.end(), expected.begin()));
	}

	/* the correction really grows: the last block is louder than
	   the first one */
	CHECK(std::abs(step4[0]) > std::abs(step1[0]));
	CHECK(std::abs(step4[3]) > std::abs(step1[3]));
}

TEST_CASE("[filter] normalize leaves input at the target amplitude alone")
{
	static const int16_t loud[4] = {16384, -16384, 16384, -16384};
	const auto bytes = std::as_bytes(std::span{loud});

	AudioFormat af = s16_format;
	auto filter = normalize_filter_prepare()->Open(af);

	/* 16384 is what the normalizer aims at, there is nothing to
	   raise */
	for (unsigned i = 0; i < 2; ++i) {
		const auto out = filter->FilterPCM(bytes);
		CHECK(out.size() == sizeof(loud));
		const auto samples = FromBytesStrict<const int16_t>(out);
		REQUIRE(samples.size() == std::size(loud));
		CHECK(std::equal(samples.begin(), samples.end(), std::begin(loud)));
	}

	CHECK(filter->Flush().empty());
}

TEST_CASE("[filter] normalize restarts its history on reset")
{
	static const int16_t quiet[4] = {4096, -4096, 4096, -4096};
	static const int16_t silent[4] = {0, 0, 0, 0};

	AudioFormat af = s16_format;
	auto filter = normalize_filter_prepare()->Open(af);

	/* let it build up gain first */
	for (unsigned i = 0; i < 4; ++i)
		filter->FilterPCM(std::as_bytes(std::span{quiet}));

	filter->Reset();

	/* silence stays silence, whatever gain was in store */
	const auto out = filter->FilterPCM(std::as_bytes(std::span{silent}));
	const auto samples = FromBytesStrict<const int16_t>(out);
	REQUIRE(samples.size() == std::size(silent));
	CHECK(std::equal(samples.begin(), samples.end(), std::begin(silent)));
}


// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "DecoderUtil.hxx"
#include "FfmpegFixture.hxx"
#include "decoder/plugins/FfmpegDecoderPlugin.hxx"

extern "C" {
#include <libavformat/avformat.h>
}

#include <doctest/doctest.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

/*
 * Port of the meson-era gtest suite (test/decoder/TestFfmpegDecoder.cxx, the
 * second half of the reference TestDecoderPlugins binary).  Subject: which
 * stream MPD picks out of a multi-track container -- the one with the
 * default disposition, the first audio stream when no track is flagged, and
 * audio rather than video when both are present.  The container is
 * synthesized in memory by FfmpegFixture.cxx, which is gtest-free and is
 * compiled into this binary unchanged.
 *
 * Two deliberate differences from the original:
 *
 * - GTEST_SKIP() has no doctest 2.5.3 equivalent (there is no runtime skip),
 *   so the "muxer unavailable" path reports a message and returns.  That is
 *   the honest spelling of "not applicable here", but it does mean the case
 *   shows as passed; check the message output on a machine whose FFmpeg
 *   lacks the matroska muxer.
 * - GetValue() returns nullptr for an absent tag; REQUIRE the pointer before
 *   comparing, so a missing tag fails as a null check instead of
 *   constructing a std::string_view from nullptr.
 */

namespace {

constexpr size_t TEST_FRAMES = 4096;
constexpr int16_t MONO_SAMPLE = 0x1111;
constexpr int16_t STEREO_LEFT = 0x2233;
constexpr int16_t STEREO_RIGHT = 0x4455;

std::vector<int16_t>
MakeMonoSamples(size_t frames, int16_t value) {
	return std::vector<int16_t>(frames, value);
}

std::vector<int16_t>
MakeStereoSamples(size_t frames, int16_t left, int16_t right) {
	std::vector<int16_t> samples;
	samples.reserve(frames * 2);
	for (size_t i = 0; i < frames; ++i) {
		samples.push_back(left);
		samples.push_back(right);
	}
	return samples;
}

FfmpegAudioTrackSpec
MakeMonoTrack(int disposition, const char *title) {
	FfmpegAudioTrackSpec track;
	track.sample_rate = 44100;
	track.channels = 1;
	track.disposition = disposition;
	track.metadata = {{"title", title}};
	track.samples = MakeMonoSamples(TEST_FRAMES, MONO_SAMPLE);
	return track;
}

FfmpegAudioTrackSpec
MakeStereoTrack(int disposition, const char *title) {
	FfmpegAudioTrackSpec track;
	track.sample_rate = 48000;
	track.channels = 2;
	track.disposition = disposition;
	track.metadata = {{"title", title}};
	track.samples = MakeStereoSamples(TEST_FRAMES, STEREO_LEFT, STEREO_RIGHT);
	return track;
}

/*
 * Checking every one of the 4096 frames with its own assertion would bury a
 * single wrong sample under thousands of records, so the first mismatch is
 * reported with its index and the case is aborted -- the same net effect the
 * original's ASSERT_EQ loop had.
 */
void
ExpectAllSamples(const std::vector<int16_t> &samples, size_t expected_count,
		 const std::function<int16_t(size_t)> &expected) {
	REQUIRE(samples.size() == expected_count);
	for (size_t i = 0; i < samples.size(); ++i)
		if (samples[i] != expected(i))
			FAIL("sample " << i << " is " << (int) samples[i]
			     << ", expected " << (int) expected(i));
}

void
ExpectMonoDecoded(const CaptureDecoderClient &client) {
	REQUIRE(client.initialized);
	CHECK(client.audio_format == AudioFormat(44100, SampleFormat::S16, 1));
	ExpectAllSamples(client.GetAudioSamplesS16(), TEST_FRAMES,
			 [](size_t) { return MONO_SAMPLE; });
}

void
ExpectStereoDecoded(const CaptureDecoderClient &client) {
	REQUIRE(client.initialized);
	CHECK(client.audio_format == AudioFormat(48000, SampleFormat::S16, 2));
	ExpectAllSamples(client.GetAudioSamplesS16(), TEST_FRAMES * 2,
			 [](size_t i) {
				 return i % 2 == 0 ? STEREO_LEFT : STEREO_RIGHT;
			 });
}

void
CheckScan(const DecoderScanResult &scan, AudioFormat audio_format,
	  const char *album, const char *title) {
	REQUIRE(scan.recognized);
	CHECK(scan.audio_format == audio_format);

	if (album != nullptr) {
		REQUIRE(scan.tag.GetValue(TAG_ALBUM) != nullptr);
		CHECK(std::string_view{scan.tag.GetValue(TAG_ALBUM)} == album);
	}

	REQUIRE(scan.tag.GetValue(TAG_TITLE) != nullptr);
	CHECK(std::string_view{scan.tag.GetValue(TAG_TITLE)} == title);
}

std::vector<std::byte>
SynthesizeOrSkip(const FfmpegContainerSpec &spec, const char *case_name) {
	const auto data = SynthesizeFfmpegContainer(spec);
	if (!data)
		MESSAGE(case_name << ": skipped, FFmpeg was built without the "
			     "matroska muxer");
	return std::move(data).value_or(std::vector<std::byte>{});
}

} // namespace

TEST_CASE("[decoder] FFmpeg: default audio stream first")
{
	ScopeDecoderPluginInit init{ffmpeg_decoder_plugin};
	REQUIRE(init.IsInitialized());

	FfmpegContainerSpec spec;
	spec.format_name = "matroska";
	spec.muxer_options = {{"default_mode", "passthrough"}};
	spec.metadata = {{"album", "Multi-Stream Test"}};
	spec.audio_tracks = {
		MakeMonoTrack(AV_DISPOSITION_DEFAULT, "Default First"),
		MakeStereoTrack(0, "Non-Default Second"),
	};

	const auto data = SynthesizeOrSkip(spec, "default_first");
	if (data.empty())
		return;

	CheckScan(ScanMemoryStream(ffmpeg_decoder_plugin, "default_first.mka", data),
		  AudioFormat(44100, SampleFormat::S16, 1),
		  "Multi-Stream Test", "Default First");

	ExpectMonoDecoded(DecodeMemoryStream(ffmpeg_decoder_plugin,
					     "default_first.mka", data));
}

TEST_CASE("[decoder] FFmpeg: default audio stream second")
{
	ScopeDecoderPluginInit init{ffmpeg_decoder_plugin};
	REQUIRE(init.IsInitialized());

	FfmpegContainerSpec spec;
	spec.format_name = "matroska";
	spec.muxer_options = {{"default_mode", "passthrough"}};
	spec.metadata = {{"album", "Multi-Stream Test"}};
	spec.audio_tracks = {
		MakeMonoTrack(0, "Commentary Track"),
		MakeStereoTrack(AV_DISPOSITION_DEFAULT, "Main Stereo Track"),
	};

	const auto data = SynthesizeOrSkip(spec, "default_second");
	if (data.empty())
		return;

	CheckScan(ScanMemoryStream(ffmpeg_decoder_plugin, "default_second.mka", data),
		  AudioFormat(48000, SampleFormat::S16, 2),
		  "Multi-Stream Test", "Main Stereo Track");

	ExpectStereoDecoded(DecodeMemoryStream(ffmpeg_decoder_plugin,
					       "default_second.mka", data));
}

TEST_CASE("[decoder] FFmpeg: no default audio stream falls back to the first")
{
	ScopeDecoderPluginInit init{ffmpeg_decoder_plugin};
	REQUIRE(init.IsInitialized());

	FfmpegContainerSpec spec;
	spec.format_name = "matroska";
	spec.muxer_options = {{"default_mode", "passthrough"}};
	spec.audio_tracks = {
		MakeMonoTrack(0, "First Audio"),
		MakeStereoTrack(0, "Second Audio"),
	};

	const auto data = SynthesizeOrSkip(spec, "no_default");
	if (data.empty())
		return;

	CheckScan(ScanMemoryStream(ffmpeg_decoder_plugin, "no_default.mka", data),
		  AudioFormat(44100, SampleFormat::S16, 1),
		  nullptr, "First Audio");

	ExpectMonoDecoded(DecodeMemoryStream(ffmpeg_decoder_plugin,
					     "no_default.mka", data));
}

TEST_CASE("[decoder] FFmpeg: video plus two audio streams")
{
	ScopeDecoderPluginInit init{ffmpeg_decoder_plugin};
	REQUIRE(init.IsInitialized());

	FfmpegContainerSpec spec;
	spec.format_name = "matroska";
	spec.muxer_options = {{"default_mode", "passthrough"}};
	spec.video_tracks = {
		FfmpegVideoTrackSpec{
			.codec_id = AV_CODEC_ID_MJPEG,
			.width = 16,
			.height = 16,
			.disposition = AV_DISPOSITION_DEFAULT,
			.frames = 16,
		},
	};
	spec.audio_tracks = {
		MakeMonoTrack(0, "Secondary Audio"),
		MakeStereoTrack(AV_DISPOSITION_DEFAULT, "Primary Audio"),
	};

	const auto data = SynthesizeOrSkip(spec, "video_plus_two_audio");
	if (data.empty())
		return;

	CheckScan(ScanMemoryStream(ffmpeg_decoder_plugin,
				   "video_plus_two_audio.mkv", data),
		  AudioFormat(48000, SampleFormat::S16, 2),
		  nullptr, "Primary Audio");

	ExpectStereoDecoded(DecodeMemoryStream(ffmpeg_decoder_plugin,
					       "video_plus_two_audio.mkv", data));
}

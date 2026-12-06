// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "DecoderUtil.hxx"
#include "decoder/plugins/PcmDecoderPlugin.hxx"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <vector>

/*
 * Port of the meson-era gtest suite (test/decoder/TestPcmDecoder.cxx — один
 * из двух исходников эталонного бинарника TestDecoderPlugins).  Отличия от
 * оригинала только косметические: EXPECT/ASSERT -> CHECK/REQUIRE и то, что
 * <vector> теперь включён явно (оригинал получал его транзитивно).
 */

TEST_CASE("[decoder] PCM: RFC 2586 audio/L16")
{
	ScopeDecoderPluginInit init{pcm_decoder_plugin};
	REQUIRE(init.IsInitialized());

	/* RFC 2586 audio/L16 is big-endian signed 16-bit PCM */
	static constexpr std::array<std::byte, 8> raw_be{
		std::byte{0x12}, std::byte{0x34},
		std::byte{0x56}, std::byte{0x78},
		std::byte{0xfe}, std::byte{0xdc},
		std::byte{0x00}, std::byte{0x01},
	};

	const auto client =
		DecodeMemoryStream(pcm_decoder_plugin, "test.pcm", raw_be,
				   "audio/L16;rate=48000;channels=2");

	REQUIRE(client.initialized);
	CHECK(client.audio_format == AudioFormat(48000, SampleFormat::S16, 2));

	const auto samples = client.GetAudioSamplesS16();
	REQUIRE(samples.size() == 4U);
	CHECK(samples[0] == static_cast<int16_t>(0x1234));
	CHECK(samples[1] == static_cast<int16_t>(0x5678));
	CHECK(samples[2] == static_cast<int16_t>(-0x0124));
	CHECK(samples[3] == static_cast<int16_t>(0x0001));
}

TEST_CASE("[decoder] PCM: seek to a frame position")
{
	ScopeDecoderPluginInit init{pcm_decoder_plugin};
	REQUIRE(init.IsInitialized());

	/* 1000 mono frames at 10000 Hz = 100 ms (10 frames/ms) */
	static constexpr size_t FRAMES = 1000;
	std::vector<std::byte> raw_be(FRAMES * 2);
	for (size_t i = 0; i < FRAMES; ++i) {
		const uint16_t v = static_cast<uint16_t>(i);
		raw_be[2 * i] = std::byte{static_cast<uint8_t>((v >> 8) & 0xffU)};
		raw_be[2 * i + 1] = std::byte{static_cast<uint8_t>(v & 0xffU)};
	}

	/* Seek to 50 ms = frame 500 */
	static constexpr size_t SEEK_FRAME = 500;
	CaptureDecoderClient client;
	client.QueueSeek(SongTime::FromMS(50));
	DecodeMemoryStream(pcm_decoder_plugin, "seek.pcm", raw_be, client,
			   "audio/L16;rate=10000;channels=1");

	REQUIRE(client.initialized);
	CHECK(client.seekable);
	CHECK(client.seeks_completed == 1U);
	CHECK_FALSE(client.seek_error);

	/* PcmDecoderPlugin submits its first chunk before handling SEEK,
	   so verify that the tail after seeking ends cleanly at the last
	   frame and that the seek landed at frame 500. */
	const auto samples = client.GetAudioSamplesS16();
	REQUIRE(samples.size() >= FRAMES - SEEK_FRAME);
	CHECK(samples.back() == static_cast<int16_t>(FRAMES - 1));
	CHECK(samples[samples.size() - (FRAMES - SEEK_FRAME)] ==
	      static_cast<int16_t>(SEEK_FRAME));
}

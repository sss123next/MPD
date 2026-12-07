// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#pragma once

#include "output/Interface.hxx"
#include "mixer/Listener.hxx"
#include "pcm/AudioFormat.hxx"
#include "util/StringBuffer.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

/**
 * #AudioFormat has no operator<<, so doctest would print both sides of a
 * failing comparison as "{?}"; see test/pcm/TestAudioFormat.cxx.
 */
namespace doctest {
template<>
struct StringMaker<AudioFormat> {
	static String convert(const AudioFormat &af) {
		return ToString(af).c_str();
	}
};
}

/**
 * A recording #AudioOutput: every virtual method counts its calls and every
 * failure mode is a knob.  Open() records the format it was handed, which is
 * the only way to observe what the filter chain negotiated with a device
 * without having a device.
 */
class FakeOutput final : public AudioOutput {
	unsigned open_calls = 0;

public:
	/* the flags are protected in AudioOutput */
	static constexpr unsigned NEED_FULL =
		FLAG_NEED_FULLY_DEFINED_AUDIO_FORMAT;
	static constexpr unsigned PAUSE = FLAG_PAUSE;
	static constexpr unsigned ENABLE_DISABLE = FLAG_ENABLE_DISABLE;

	/** The format passed to each Open() call. */
	std::vector<AudioFormat> opens;

	/** 1-based index of the Open() call which throws; 0 = none */
	unsigned open_throw_on = 0;

	/**
	 * 1-based index of the Open() call which reports DSD back to MPD,
	 * as a DSD-capable device would; 0 = none.
	 */
	unsigned open_force_dsd_on = 0;

	bool hardware_pause = false;
	bool enable_throws = false;
	bool drain_throws = false;
	bool pause_result = false;
	std::chrono::steady_clock::duration delay{};

	unsigned close_calls = 0;
	unsigned cancel_calls = 0;
	unsigned drain_calls = 0;
	unsigned enable_calls = 0;
	unsigned disable_calls = 0;
	unsigned interrupt_calls = 0;

	/** Size of the buffer seen by the last Play() call. */
	std::size_t play_bytes = 0;

	explicit FakeOutput(unsigned flags = 0) noexcept
		:AudioOutput(flags) {}

	bool SupportsHardwarePause() const noexcept override {
		return hardware_pause;
	}

	void Open(AudioFormat &audio_format) override {
		const unsigned n = ++open_calls;
		if (open_throw_on == n)
			throw std::runtime_error("fake cannot open");
		if (open_force_dsd_on == n)
			audio_format.format = SampleFormat::DSD;
		opens.push_back(audio_format);
	}

	void Close() noexcept override { ++close_calls; }

	std::size_t Play(std::span<const std::byte> src) override {
		play_bytes = src.size();
		/* A partial count: it proves that FilteredAudioOutput
		   reports the number of bytes the device consumed rather
		   than the number it was asked to play. */
		return src.size() / 2;
	}

	void Drain() override {
		++drain_calls;
		if (drain_throws)
			throw std::runtime_error("fake drain failed");
	}

	void Cancel() noexcept override { ++cancel_calls; }

	void Interrupt() noexcept override { ++interrupt_calls; }

	void Enable() override {
		++enable_calls;
		if (enable_throws)
			throw std::runtime_error("fake enable failed");
	}

	void Disable() noexcept override { ++disable_calls; }

	bool Pause() override { return pause_result; }

	std::chrono::steady_clock::duration Delay() const noexcept override {
		return delay;
	}
};

/** Counts what #FilteredAudioOutput proxies on to its listener. */
class FakeMixerListener final : public MixerListener {
public:
	unsigned volume_calls = 0;
	unsigned change_calls = 0;
	int last_volume = -1;

	void OnMixerVolumeChanged(Mixer &, int volume) noexcept override {
		++volume_calls;
		last_volume = volume;
	}

	void OnMixerChanged() noexcept override { ++change_calls; }
};

inline std::unique_ptr<AudioOutput>
UpcastOutput(std::unique_ptr<FakeOutput> fake) noexcept
{
	return std::unique_ptr<AudioOutput>{std::move(fake)};
}

/** The message of an exception, as text doctest can print. */
inline std::string
ShowException(const std::exception &e)
{
	return std::string{e.what()};
}

/** The message of the exception nested inside \a e, or an empty string. */
inline std::string
ShowNested(const std::exception &e)
{
	try {
		std::rethrow_if_nested(e);
		return {};
	} catch (const std::exception &n) {
		return ShowException(n);
	}
}

/** Runs \a f, returns the message of the exception it threw, or empty. */
template<typename F>
inline std::string
CaptureException(F &&f)
{
	try {
		std::forward<F>(f)();
	} catch (const std::exception &e) {
		return ShowException(e);
	}
	return {};
}

inline bool
IsSilence(std::span<const std::byte> s) noexcept
{
	return std::all_of(s.begin(), s.end(),
			   [](std::byte b) noexcept { return b == std::byte{}; });
}

/**
 * Reads PCM samples out of a filter output as 16 bit values, whatever the
 * sample format of the buffer is: S24_P32 keeps a 24 bit sample in the upper
 * 24 bits of a 32 bit word (S16 to S24_P32 is a left shift by 8, see
 * LeftShiftSampleConvert in src/pcm/PcmFormat.cxx), so widening S16 to
 * S24_P32 costs nothing here.
 */
template<std::size_t N>
inline std::array<int32_t, N>
ReadSamples(std::span<const std::byte> s, SampleFormat format)
{
	std::array<int32_t, N> out{};
	for (std::size_t i = 0; i < N; ++i) {
		switch (format) {
		case SampleFormat::S16: {
			int16_t v;
			std::memcpy(&v, s.data() + i * sizeof(v), sizeof(v));
			out[i] = v;
			break;
		}
		case SampleFormat::S24_P32: {
			int32_t v;
			std::memcpy(&v, s.data() + i * sizeof(v), sizeof(v));
			out[i] = v >> 8;
			break;
		}
		default:
			throw std::logic_error("unsupported sample format");
		}
	}

	return out;
}

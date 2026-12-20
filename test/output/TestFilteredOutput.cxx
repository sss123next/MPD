// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * #FilteredAudioOutput - the wrapper which owns the filter chain, the mixer
 * and the format negotiation between MPD and one output device.
 *
 * A FakeOutput stands in for the hardware, so everything observed here (the
 * mixer type, the replay gain filters, the DSD fallback, the wording of a
 * failure) is decided by src/output/, not by a driver.
 *
 * Two invariants of this class shape most cases below: the filter chain is
 * built by Setup() and the Filter objects behind the observers exist only
 * after the chain has been opened, and the opened chain must be destroyed
 * before the output which owns it (FilterObserver asserts exactly that).
 */

#include "FakeOutput.hxx"

#include "output/Defaults.hxx"
#include "output/Filtered.hxx"
#include "config/Block.hxx"
#include "config/Registry.hxx"
#include "config/ReplayGainConfig.hxx"
#include "event/Loop.hxx"
#include "filter/Filter.hxx"
#include "filter/Prepared.hxx"
#include "mixer/Mixer.hxx"
#include "mixer/plugins/NullMixerPlugin.hxx"
#include "mixer/plugins/SoftwareMixerPlugin.hxx"
#include "pcm/AudioFormat.hxx"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

/**
 * Wrap a ConfigBlock into a BlockView for the "audio_output" block
 * type.  Uses the global ConfigRegistry which is populated by the
 * static ConfigRegistryInit constructor in Registry.cxx.
 *
 * If the ConfigBlock is null (default-constructed, line < 0), returns
 * a default-constructed BlockView whose IsDefined() returns false,
 * matching the original ConfigBlock::IsNull() semantics.
 */
[[gnu::pure]]
static BlockView
MakeOutputBlockView(const ConfigBlock &block) noexcept
{
	if (block.IsNull())
		return {};
	return ConfigRegistry::Instance().MakeBlockView("audio_output", block);
}

constexpr AudioFormat PCM{44100, SampleFormat::S16, 2};
constexpr AudioFormat DSD{44100, SampleFormat::DSD, 2};
constexpr AudioFormat FLOAT_PCM{44100, SampleFormat::FLOAT, 2};

/** A section naming the device and, if given, its mixer type. */
ConfigBlock
OutputBlock(const char *name, const char *mixer_type = nullptr)
{
	ConfigBlock block{1};
	block.AddBlockParam("name", name);
	if (mixer_type != nullptr)
		block.AddBlockParam("mixer_type", mixer_type);
	return block;
}

/** Wraps \a fake in a #FilteredAudioOutput, as audio_output_new() would. */
std::unique_ptr<FilteredAudioOutput>
NewOutput(std::unique_ptr<FakeOutput> fake, const ConfigBlock &block,
	  const AudioOutputDefaults &defaults)
{
	const auto bv = MakeOutputBlockView(block);
	return std::make_unique<FilteredAudioOutput>("fake",
		UpcastOutput(std::move(fake)), bv, defaults, nullptr);
}

} // namespace

TEST_CASE("FilteredAudioOutput configuration")
{
	const AudioOutputDefaults defaults;

	{
		const ConfigBlock block = OutputBlock("My Name", "none");
		auto ao = NewOutput(std::make_unique<FakeOutput>(
			FakeOutput::ENABLE_DISABLE | FakeOutput::PAUSE),
			block, defaults);

		CHECK(std::string{ao->GetName()} == "My Name");
		CHECK(std::string{ao->GetPluginName()} == "fake");
		/* The log name wraps the display name in quotes and appends
		   the plugin in parentheses; it is the prefix of every error
		   message the wrapper reports. */
		CHECK(std::string{ao->GetLogName()}
			== "\"My Name\" (fake)");

		/* The constructor only parses the configuration: the chain
		   appears in Setup(), the Filter objects behind the
		   observers in the chain's Open(). */
		CHECK(ao->prepared_filter == nullptr);
		CHECK(ao->mixer == nullptr);
		CHECK(ao->volume_filter.Get() == nullptr);
		CHECK(ao->convert_filter.Get() == nullptr);

		/* Enable/disable and pause are the wrapper's own questions
		   which it asks of the device; the format requirement is read
		   from the device directly. */
		CHECK(ao->SupportsEnableDisable());
		CHECK(ao->SupportsPause());
		CHECK(!ao->output->GetNeedFullyDefinedAudioFormat());
	}

	{
		/* No name, no device - even with an otherwise valid format. */
		ConfigBlock block{2};
		block.AddBlockParam("format", "48000:16:2");
		CHECK_THROWS_WITH(NewOutput(std::make_unique<FakeOutput>(),
					    block, defaults),
			"Missing \"name\" configuration");
	}

	{
		/* Without a configuration section the device is the detected
		   default one and the format is an all-wildcard mask. */
		const ConfigBlock null_block;
		auto ao = NewOutput(std::make_unique<FakeOutput>(), null_block,
				    defaults);
		CHECK(std::string{ao->GetName()} == "default detected output");
		CHECK(std::string{ao->GetLogName()}
			== "\"default detected output\" (fake)");
		CHECK(ao->config_audio_format == AudioFormat::Undefined());
		CHECK(!ao->config_audio_format.IsMaskDefined());
	}

	{
		/* A mask which fixes the sample rate only stays a mask. */
		ConfigBlock block{3};
		block.AddBlockParam("name", "Partial");
		block.AddBlockParam("format", "44100:*:*");
		auto ao = NewOutput(std::make_unique<FakeOutput>(), block,
				    defaults);
		CHECK(ao->config_audio_format
			== AudioFormat{44100, SampleFormat::UNDEFINED, 0});
		CHECK(ao->config_audio_format.IsDefined());
		CHECK(ao->config_audio_format.IsMaskDefined());
		CHECK(!ao->config_audio_format.IsFullyDefined());
	}
}

TEST_CASE("FilteredAudioOutput mixer type")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;

	struct Case {
		/** "mixer_type" in the section, nullptr = unset */
		const char *block_type;
		/** "mixer_enabled" in the section, nullptr = unset */
		const char *mixer_enabled;
		/** the global default */
		MixerType defaults;
		/** the expected mixer plugin, nullptr = no mixer at all */
		const MixerPlugin *expected;
	};

	const Case cases[] = {
		/* The section wins over the global default. */
		{ "none", nullptr, MixerType::SOFTWARE, nullptr },
		{ "software", nullptr, MixerType::NONE,
		  &software_mixer_plugin },
		{ "null", nullptr, MixerType::SOFTWARE, &null_mixer_plugin },
		/* "hardware" asks the output plugin for its mixer plugin;
		   the fake has none, so there is nothing to create. */
		{ "hardware", nullptr, MixerType::SOFTWARE, nullptr },
		/* Unset: the global default decides. */
		{ nullptr, nullptr, MixerType::SOFTWARE,
		  &software_mixer_plugin },
		{ nullptr, nullptr, MixerType::NONE, nullptr },
		{ nullptr, nullptr, MixerType::NULL_, &null_mixer_plugin },
		/* mixer_enabled=0 switches the mixer off even where the
		   default would create one. */
		{ nullptr, "0", MixerType::SOFTWARE, nullptr },
		{ nullptr, "1", MixerType::SOFTWARE, &software_mixer_plugin },
	};

	for (const auto &c : cases) {
		ConfigBlock block{1};
		block.AddBlockParam("name", "M");
		if (c.block_type != nullptr)
			block.AddBlockParam("mixer_type", c.block_type);
		if (c.mixer_enabled != nullptr)
			block.AddBlockParam("mixer_enabled", c.mixer_enabled);

		AudioOutputDefaults defaults;
		defaults.mixer_type = c.defaults;

		auto ao = NewOutput(std::make_unique<FakeOutput>(), block,
				    defaults);
		ao->Setup(event_loop, replay_gain, nullptr, MakeOutputBlockView(block), defaults);

		INFO("mixer_type="
			<< (c.block_type != nullptr ? c.block_type : "(unset)")
			<< " mixer_enabled="
			<< (c.mixer_enabled != nullptr ? c.mixer_enabled : "(unset)"));

		if (c.expected == nullptr) {
			CHECK(ao->mixer == nullptr);
			continue;
		}

		REQUIRE(ao->mixer != nullptr);
		CHECK(ao->mixer->IsPlugin(*c.expected));
		/* Both built-in mixers are "global": they are independent of
		   the output being open, so LockAutoClose() leaves them
		   alone. */
		CHECK(ao->mixer->IsGlobal());
		/* A freshly created mixer reports full volume, in percent. */
		CHECK(ao->mixer->LockGetVolume() == 100);
	}
}

TEST_CASE("FilteredAudioOutput software mixer volume")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;

	const ConfigBlock block = OutputBlock("V", "software");
	AudioOutputDefaults defaults;
	defaults.mixer_type = MixerType::SOFTWARE;

	auto ao = NewOutput(std::make_unique<FakeOutput>(), block, defaults);
	ao->Setup(event_loop, replay_gain, nullptr, MakeOutputBlockView(block), defaults);
	REQUIRE(ao->mixer != nullptr);
	REQUIRE(ao->mixer->IsPlugin(software_mixer_plugin));

	/* The chain has to be opened first: OpenSoftwareMixer() hands the
	   volume filter to the mixer, and the filter exists only once the
	   chain has been opened. */
	CHECK(ao->volume_filter.Get() == nullptr);

	AudioFormat in = PCM;
	auto filter = ao->prepared_filter->Open(in);
	CHECK(in == PCM);
	CHECK(ao->volume_filter.Get() != nullptr);
	CHECK(ao->convert_filter.Get() != nullptr);
	/* The volume filter works on 24 bits in 32 bit containers, so it
	   forces that format on the whole chain. */
	CHECK(filter->GetOutAudioFormat()
		== AudioFormat{44100, SampleFormat::S24_P32, 2});

	ao->OpenSoftwareMixer();
	ao->OpenOutputAndConvert(PCM);
	CHECK(ao->out_audio_format == PCM);

	const std::array<int16_t, 4> in_samples{1000, 2000, -3000, 4000};
	constexpr unsigned frames = in_samples.size() / PCM.channels;
	const std::span<const std::byte> src{
		(const std::byte *)in_samples.data(), sizeof(in_samples)};

	/* #Filter::FilterPCM() hands out what fits into its own buffer and
	   the rest arrives from ReadMore(), so a block is collected the way
	   the player collects it. */
	auto play = [&](unsigned volume) {
		ao->mixer->LockSetVolume(volume);

		std::vector<std::byte> out;
		const auto append = [&](std::span<const std::byte> s) {
			out.insert(out.end(), s.begin(), s.end());
		};

		append(filter->FilterPCM(src));
		while (true) {
			const std::span more = filter->ReadMore();
			if (more.empty())
				break;
			append(more);
		}

		/* The bytes come out in the format the device was opened
		   with, which is what the player writes to it.  The head of
		   the chain still reports the negotiated S24_P32 above -
		   the filter which converts it back to S16 is its child,
		   and #Filter caches its own output format. */
		CHECK(out.size()
			== frames * ao->out_audio_format.GetFrameSize());

		return ReadSamples<in_samples.size()>(out,
			ao->out_audio_format.format);
	};

	const auto loud = play(100);
	CHECK(ao->mixer->LockGetVolume() == 100);

	const auto muted = play(0);
	CHECK(ao->mixer->LockGetVolume() == 0);

	/* The volume is applied as a shift with dither, so a pass-through at
	   full volume is exact within a few least significant bits (measured
	   1000 2000 -2999 3998) - and those bits are what tells the signal
	   and the silence apart here. */
	for (std::size_t i = 0; i < in_samples.size(); ++i) {
		CHECK(std::abs(loud[i] - (int32_t)in_samples[i]) <= 4);
		CHECK(std::abs(muted[i]) <= 4);
	}

	/* The software mixer scales exponentially in percent, not linearly:
	   doubling the amplitude at volume 50 asks for volume 66. */
	CHECK(ao->mixer->LockSetScaledVolume(50, 2.0f) == 66);

	const auto half = play(50);
	for (std::size_t i = 0; i < in_samples.size(); ++i) {
		CHECK(std::abs(half[i]) > std::abs(muted[i]));
		CHECK(std::abs(half[i]) < std::abs(loud[i]));
	}

	/* Closing the software mixer detaches the volume filter from the
	   mixer, which is what lets the player destroy the filter chain
	   underneath a mixer which is still open.  A volume change
	   afterwards is stored by the mixer but reaches no filter, so the
	   signal stays as quiet as the last volume the filter ever saw. */
	ao->CloseSoftwareMixer();
	const auto detached = play(100);
	CHECK(ao->mixer->LockGetVolume() == 100);
	for (std::size_t i = 0; i < in_samples.size(); ++i)
		/* the dither history of the filter differs between the two
		   calls, so the last bits are not bit-identical */
		CHECK(std::abs(detached[i] - half[i]) <= 8);

	ao->Close(false);
}

TEST_CASE("FilteredAudioOutput replay gain handler")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;

	struct Case {
		/** "replay_gain_handler" in the section, nullptr = unset */
		const char *handler;
		/** whether the two replay gain filters are expected */
		bool expected;
	};

	const Case cases[] = {
		/* "software" is the default, and it is the only handler
		   which needs no mixer. */
		{ nullptr, true },
		{ "software", true },
		{ "none", false },
		/* "mixer" needs a mixer: without one, the request is logged
		   and dropped, the filters are still built. */
		{ "mixer", true },
	};

	for (const auto &c : cases) {
		ConfigBlock block{1};
		block.AddBlockParam("name", "R");
		block.AddBlockParam("mixer_type", "none");
		if (c.handler != nullptr)
			block.AddBlockParam("replay_gain_handler", c.handler);

		AudioOutputDefaults defaults;
		defaults.mixer_type = MixerType::NONE;

		auto ao = NewOutput(std::make_unique<FakeOutput>(), block,
				    defaults);
		ao->Setup(event_loop, replay_gain, nullptr, MakeOutputBlockView(block), defaults);

		INFO("replay_gain_handler="
			<< (c.handler != nullptr ? c.handler : "(unset)"));

		/* Cross-fading needs a second, independent instance of the
		   filter, so Setup() always builds a pair. */
		CHECK((ao->prepared_replay_gain_filter != nullptr) == c.expected);
		CHECK((ao->prepared_other_replay_gain_filter != nullptr)
			== c.expected);
		CHECK(ao->mixer == nullptr);
	}

	{
		/* Anything else is a configuration error rather than a
		   silent fallback. */
		const ConfigBlock block = []{
			ConfigBlock b{2};
			b.AddBlockParam("name", "R");
			b.AddBlockParam("mixer_type", "none");
			b.AddBlockParam("replay_gain_handler", "wibble");
			return b;
		}();

		AudioOutputDefaults defaults;
		defaults.mixer_type = MixerType::NONE;

		auto ao = NewOutput(std::make_unique<FakeOutput>(), block,
				    defaults);
		CHECK_THROWS_WITH(ao->Setup(event_loop, replay_gain, nullptr,
					    MakeOutputBlockView(block), defaults),
			"Invalid \"replay_gain_handler\" value");
	}
}

TEST_CASE("FilteredAudioOutput needs a full audio format")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;
	const AudioOutputDefaults defaults;

	{
		/* A device which sets FLAG_NEED_FULLY_DEFINED_AUDIO_FORMAT
		   (because it cannot negotiate a format) refuses a mask. */
		ConfigBlock block{1};
		block.AddBlockParam("name", "F");
		block.AddBlockParam("mixer_type", "none");
		block.AddBlockParam("format", "44100:*:*");

		auto ao = NewOutput(
			std::make_unique<FakeOutput>(FakeOutput::NEED_FULL),
			block, defaults);
		CHECK(ao->output->GetNeedFullyDefinedAudioFormat());
		CHECK(!ao->config_audio_format.IsFullyDefined());
		CHECK_THROWS_WITH(ao->Setup(event_loop, replay_gain, nullptr,
					    MakeOutputBlockView(block), defaults),
			"Need full audio format specification");
	}

	{
		ConfigBlock block{1};
		block.AddBlockParam("name", "F");
		block.AddBlockParam("mixer_type", "none");
		block.AddBlockParam("format", "44100:16:2");

		auto ao = NewOutput(
			std::make_unique<FakeOutput>(FakeOutput::NEED_FULL),
			block, defaults);
		ao->Setup(event_loop, replay_gain, nullptr, MakeOutputBlockView(block), defaults);
		CHECK(ao->config_audio_format.IsFullyDefined());
		CHECK(ao->prepared_filter != nullptr);
	}

	{
		/* The mixer type is read in Setup(), so this is where an
		   unknown one surfaces - not in the constructor. */
		const ConfigBlock block = []{
			ConfigBlock b{2};
			b.AddBlockParam("name", "W");
			b.AddBlockParam("mixer_type", "wibble");
			return b;
		}();

		auto ao = NewOutput(std::make_unique<FakeOutput>(), block,
				    defaults);
		CHECK_THROWS_WITH(ao->Setup(event_loop, replay_gain, nullptr,
					    MakeOutputBlockView(block), defaults),
			"Unrecognized mixer type");
	}
}

TEST_CASE("FilteredAudioOutput open and close")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;
	AudioOutputDefaults defaults;
	defaults.mixer_type = MixerType::NONE;

	auto prepare = [&](std::unique_ptr<FakeOutput> fake,
			   const char *name = "O") {
		ConfigBlock block{1};
		block.AddBlockParam("name", name);
		block.AddBlockParam("mixer_type", "none");
		auto ao = NewOutput(std::move(fake), block, defaults);
		ao->Setup(event_loop, replay_gain, nullptr, MakeOutputBlockView(block), defaults);
		return std::tuple{std::move(block), std::move(ao)};
	};

	{
		/* Plain PCM open: the device keeps the requested format and
		   reports it back unchanged. */
		auto fake = std::make_unique<FakeOutput>();
		FakeOutput *device = fake.get();
		auto [block, ao] = prepare(std::move(fake));

		AudioFormat in = PCM;
		auto filter = ao->prepared_filter->Open(in);
		ao->OpenOutputAndConvert(PCM);

		CHECK(device->opens.size() == 1);
		CHECK(device->opens[0] == PCM);
		CHECK(ao->out_audio_format == PCM);
		CHECK(device->close_calls == 0);

		ao->Close(false);
		CHECK(device->close_calls == 1);
		/* Close without drain throws the buffered data away. */
		CHECK(device->cancel_calls == 1);
		CHECK(device->drain_calls == 0);
	}

	{
		/* A device which answers a DSD format for a DSD stream makes
		   the convert filter fail (nothing can convert to DSD yet),
		   and the wrapper then closes the device and retries once,
		   with float as the compromise format. */
		auto fake = std::make_unique<FakeOutput>();
		FakeOutput *device = fake.get();
		device->open_force_dsd_on = 1;
		auto [block, ao] = prepare(std::move(fake));

		AudioFormat in = PCM;
		auto filter = ao->prepared_filter->Open(in);

		CHECK_NOTHROW(ao->OpenOutputAndConvert(DSD));

		REQUIRE(device->opens.size() == 2);
		CHECK(device->opens[0] == DSD);
		CHECK(device->opens[1] == FLOAT_PCM);
		CHECK(ao->out_audio_format == FLOAT_PCM);
		/* the failed attempt was closed before the retry */
		CHECK(device->close_calls == 1);
	}

	{
		/* If the device cannot be opened at all, the error names the
		   device and keeps the device's own reason nested. */
		auto fake = std::make_unique<FakeOutput>();
		FakeOutput *device = fake.get();
		device->open_throw_on = 1;
		auto [block, ao] = prepare(std::move(fake));

		AudioFormat in = PCM;
		auto filter = ao->prepared_filter->Open(in);

		try {
			ao->OpenOutputAndConvert(DSD);
			FAIL("expected an exception");
		} catch (const std::exception &e) {
			CHECK(ShowException(e) == "Failed to open \"O\" (fake)");
			CHECK(ShowNested(e) == "fake cannot open");
		}

		CHECK(device->opens.size() == 0);
		/* nothing was ever opened, so nothing needs closing */
		CHECK(device->close_calls == 0);
	}

	{
		/* The retry may fail as well - and then it is reported
		   unchanged, because the wrapper retries exactly once. */
		auto fake = std::make_unique<FakeOutput>();
		FakeOutput *device = fake.get();
		device->open_force_dsd_on = 1;
		device->open_throw_on = 2;
		auto [block, ao] = prepare(std::move(fake));

		AudioFormat in = PCM;
		auto filter = ao->prepared_filter->Open(in);

		try {
			ao->OpenOutputAndConvert(DSD);
			FAIL("expected an exception");
		} catch (const std::exception &e) {
			CHECK(ShowException(e) == "Failed to open \"O\" (fake)");
			CHECK(ShowNested(e) == "fake cannot open");
		}

		REQUIRE(device->opens.size() == 1);
		/* the first (DSD) attempt was closed, the retry never
		   succeeded */
		CHECK(device->close_calls == 1);
	}

	{
		/* Close(drain=true) waits for the device to run empty.  When
		   the device refuses to drain, the error is logged and the
		   device is closed anyway - closing must not fail. */
		auto fake = std::make_unique<FakeOutput>();
		FakeOutput *device = fake.get();
		device->drain_throws = true;
		auto [block, ao] = prepare(std::move(fake), "C");

		CHECK_NOTHROW(ao->Close(true));
		CHECK(device->drain_calls == 1);
		CHECK(device->cancel_calls == 0);
		CHECK(device->close_calls == 1);

		ao->Close(false);
		CHECK(device->drain_calls == 1);
		CHECK(device->cancel_calls == 1);
		CHECK(device->close_calls == 2);
	}
}

TEST_CASE("FilteredAudioOutput pause")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;
	AudioOutputDefaults defaults;
	defaults.mixer_type = MixerType::NONE;

	for (bool hardware : {false, true}) {
		ConfigBlock block{1};
		block.AddBlockParam("name", "P");
		block.AddBlockParam("mixer_type", "none");

		auto fake = std::make_unique<FakeOutput>(FakeOutput::PAUSE);
		FakeOutput *device = fake.get();
		device->hardware_pause = hardware;
		device->pause_result = hardware;

		auto ao = NewOutput(std::move(fake), block, defaults);
		ao->Setup(event_loop, replay_gain, nullptr, MakeOutputBlockView(block), defaults);

		INFO("hardware_pause=" << hardware);

		CHECK(ao->SupportsPause());

		/* A device which can pause on its own keeps its buffer:
		   BeginPause() must not throw the data away first. */
		ao->BeginPause();
		CHECK(device->cancel_calls == (hardware ? 0u : 1u));

		/* IteratePause() reports what the device says, and the
		   device decides whether the pause may continue. */
		CHECK(ao->IteratePause() == hardware);
		ao->EndPause();
	}
}

TEST_CASE("FilteredAudioOutput enable disable and play")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;
	AudioOutputDefaults defaults;
	defaults.mixer_type = MixerType::NONE;

	ConfigBlock block{1};
	block.AddBlockParam("name", "E");
	block.AddBlockParam("mixer_type", "none");

	auto fake = std::make_unique<FakeOutput>(
		FakeOutput::ENABLE_DISABLE | FakeOutput::PAUSE);
	FakeOutput *device = fake.get();
	device->enable_throws = true;

	auto ao = NewOutput(std::move(fake), block, defaults);
	ao->Setup(event_loop, replay_gain, nullptr, MakeOutputBlockView(block), defaults);

	CHECK(ao->SupportsEnableDisable());

	/* A device which cannot be enabled reports why, and the message
	   names the device. */
	try {
		ao->Enable();
		FAIL("expected an exception");
	} catch (const std::exception &e) {
		CHECK(ShowException(e)
			== "Failed to enable output \"E\" (fake)");
		CHECK(ShowNested(e) == "fake enable failed");
	}
	CHECK(device->enable_calls == 1);

	device->enable_throws = false;
	CHECK_NOTHROW(ao->Enable());
	CHECK(device->enable_calls == 2);

	ao->Disable();
	CHECK(device->disable_calls == 1);

	/* Play() reports the number of bytes the device consumed, not the
	   number which was handed to it. */
	const std::array<std::byte, 10> buf{};
	CHECK(ao->Play(buf) == buf.size() / 2);
	CHECK(device->play_bytes == buf.size());

	device->delay = std::chrono::milliseconds{123};
	CHECK(ao->Delay() == std::chrono::milliseconds{123});

	ao->Interrupt();
	ao->Cancel();
	ao->Drain();
	CHECK(device->interrupt_calls == 1);
	CHECK(device->cancel_calls == 1);
	CHECK(device->drain_calls == 1);

	/* Attributes are the device's business: the wrapper forwards both
	   ways, and the base class rejects an unknown attribute. */
	CHECK(ao->GetAttributes().empty());
	try {
		ao->SetAttribute("x", "y");
		FAIL("expected an exception");
	} catch (const std::exception &e) {
		CHECK(ShowException(e) == "Unsupported attribute");
	}
}

TEST_CASE("FilteredAudioOutput mixer listener")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;

	const ConfigBlock block = OutputBlock("L", "software");
	AudioOutputDefaults defaults;
	defaults.mixer_type = MixerType::SOFTWARE;

	auto ao = NewOutput(std::make_unique<FakeOutput>(), block, defaults);
	ao->Setup(event_loop, replay_gain, nullptr, MakeOutputBlockView(block), defaults);
	REQUIRE(ao->mixer != nullptr);

	/* The mixer's own listener is the output itself, which forwards to
	   whoever set mixer_listener - and drops the call while nobody did,
	   which is the state before the player attaches itself. */
	ao->mixer->listener.OnMixerChanged();
	ao->mixer->listener.OnMixerVolumeChanged(*ao->mixer, 42);

	FakeMixerListener listener;
	ao->mixer_listener = &listener;

	ao->mixer->listener.OnMixerChanged();
	ao->mixer->listener.OnMixerVolumeChanged(*ao->mixer, 43);

	CHECK(listener.change_calls == 1);
	CHECK(listener.volume_calls == 1);
	CHECK(listener.last_volume == 43);

	/* LockSetVolume() stores the volume; the notification above is what
	   a mixer does on its own initiative. */
	ao->mixer->LockSetVolume(33);
	CHECK(ao->mixer->LockGetVolume() == 33);

	/* OpenSoftwareMixer()/CloseSoftwareMixer() are no-ops for any other
	   mixer plugin, so the player may call them unconditionally. */
	const ConfigBlock null_block = OutputBlock("N", "null");
	auto null_ao = NewOutput(std::make_unique<FakeOutput>(), null_block,
				 defaults);
	null_ao->Setup(event_loop, replay_gain, nullptr,
		       MakeOutputBlockView(null_block), defaults);
	REQUIRE(null_ao->mixer != nullptr);
	REQUIRE(null_ao->mixer->IsPlugin(null_mixer_plugin));
	null_ao->OpenSoftwareMixer();
	null_ao->CloseSoftwareMixer();
	CHECK(null_ao->mixer->IsPlugin(null_mixer_plugin));
}

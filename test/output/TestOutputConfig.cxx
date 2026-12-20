// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * The audio output plugin registry and the configuration side of
 * src/output/Init.cxx: which settings audio_output_new() accepts, which ones
 * it rejects, and the wording of the complaint it reports.
 *
 * The "null" device is the only output plugin which is always built and needs
 * neither hardware nor an optional dependency, so it is the plugin driven
 * here.
 */

#include "FakeOutput.hxx"

#include "output/Defaults.hxx"
#include "output/Filtered.hxx"
#include "output/OutputPlugin.hxx"
#include "output/Registry.hxx"
#include "output/plugins/NullOutputPlugin.hxx"
#include "config/Block.hxx"
#include "config/Registry.hxx"
#include "config/ReplayGainConfig.hxx"
#include "event/Loop.hxx"
#include "filter/Filter.hxx"
#include "filter/Prepared.hxx"
#include "pcm/AudioFormat.hxx"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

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

} // namespace

TEST_CASE("audio output registry")
{
	unsigned count = 0;
	unsigned detectable = 0;
	bool registered_null = false;

	/* the registry is a nullptr-terminated list of built-in plugins, so
	   iterating it must stop before dereferencing the terminator */
	for (const AudioOutputPlugin &plugin : GetAllAudioOutputPlugins()) {
		CHECK(plugin.name != nullptr);
		CHECK(plugin.init != nullptr);
		registered_null = registered_null
			|| std::string_view{plugin.name} == "null";
		detectable += plugin.test_default_device != nullptr;
		++count;
	}

	CHECK(count > 0);
	CHECK(registered_null);

	/* the lookup is an exact match: neither case-insensitive nor by
	   prefix, so both "NULL" and "nul" name an unknown plugin */
	CHECK(GetAudioOutputPluginByName("null") == &null_output_plugin);
	CHECK(GetAudioOutputPluginByName("NULL") == nullptr);
	CHECK(GetAudioOutputPluginByName("nul") == nullptr);
	CHECK(GetAudioOutputPluginByName("") == nullptr);

	/* the null device is the inert one: it has no mixer plugin of its
	   own and it cannot be probed for a default device */
	CHECK(null_output_plugin.mixer_plugin == nullptr);
	CHECK(null_output_plugin.test_default_device == nullptr);
	CHECK(!ao_plugin_test_default_device(&null_output_plugin));

	/* Recorded for "audio_output_new without configuration", which is
	   only reachable while no plugin can probe a default device. */
	MESSAGE("plugins=", count, " with test_default_device=", detectable);
}

TEST_CASE("audio_output_new without configuration")
{
	bool detectable = false;
	for (const AudioOutputPlugin &plugin : GetAllAudioOutputPlugins())
		detectable = detectable
			|| plugin.test_default_device != nullptr;

	if (detectable) {
		/* With a plugin which can probe a device, a missing
		   "audio_output" section may legitimately produce a working
		   output instead of the error asserted below. */
		MESSAGE("skipped: a plugin can probe a default device");
		return;
	}

	EventLoop event_loop;
	const ReplayGainConfig replay_gain;
	const AudioOutputDefaults defaults;

	/* A default-constructed ConfigBlock is a "null" instance (line < 0):
	   this is what MPD passes when the configuration had no
	   "audio_output" section at all. */
	const ConfigBlock null_block;
	CHECK(null_block.IsNull());

	CHECK_THROWS_WITH(audio_output_new(event_loop, event_loop, replay_gain,
					   MakeOutputBlockView(null_block),
					   defaults, nullptr),
		"Unable to detect an audio device");
}

TEST_CASE("audio_output_new configuration errors")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;
	const AudioOutputDefaults defaults;

	auto attempt = [&](const ConfigBlock &block) {
		const auto bv = MakeOutputBlockView(block);
		return CaptureException([&]{
			audio_output_new(event_loop, event_loop, replay_gain,
					 bv, defaults, nullptr);
		});
	};

	{
		/* As soon as there is a section, "type" is mandatory; the
		   null block above is the only way to have no type. */
		ConfigBlock block{1};
		block.AddBlockParam("name", "X");
		CHECK(attempt(block) == "Missing \"type\" configuration");
	}

	{
		ConfigBlock block{1};
		block.AddBlockParam("type", "nosuchoutput");
		CHECK(attempt(block)
			== "No such audio output plugin: nosuchoutput");
	}

	{
		/* The plugin name in the configuration is matched exactly,
		   so the "null" plugin is not spelled "NULL". */
		ConfigBlock block{1};
		block.AddBlockParam("type", "NULL");
		block.AddBlockParam("name", "X");
		CHECK(attempt(block) == "No such audio output plugin: NULL");
	}

	{
		/* A configured device must have a name to be shown in
		   clients and log messages. */
		ConfigBlock block{1};
		block.AddBlockParam("type", "null");
		CHECK(attempt(block) == "Missing \"name\" configuration");
	}

	{
		/* "format" is parsed with ParseAudioFormat(mask=true), so a
		   wildcard is allowed but an unknown sample format token is
		   not, and the offending token comes back quoted. */
		ConfigBlock block{1};
		block.AddBlockParam("type", "null");
		block.AddBlockParam("name", "Bad");
		block.AddBlockParam("format", "44100:99:2");
		CHECK(attempt(block) == "Invalid sample format: \"99\"");
	}

	{
		/* An unknown mixer type is reported by the block parser;
		   note that it is Setup() which reads this setting, not the
		   constructor. */
		ConfigBlock block{1};
		block.AddBlockParam("type", "null");
		block.AddBlockParam("name", "Bad");
		block.AddBlockParam("mixer_type", "wibble");
		CHECK(attempt(block) == "Unrecognized mixer type");
	}
}

TEST_CASE("audio_output_new with the null plugin")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;

	AudioOutputDefaults defaults;
	defaults.mixer_type = MixerType::NONE;

	ConfigBlock block{1};
	block.AddBlockParam("type", "null");
	block.AddBlockParam("name", "Our Null");
	block.AddBlockParam("format", "48000:16:2");
	block.AddBlockParam("mixer_type", "none");

	const auto bv = MakeOutputBlockView(block);
	auto ao = audio_output_new(event_loop, event_loop, replay_gain, bv,
				   defaults, nullptr);
	REQUIRE(ao != nullptr);

	/* The log name is the display name in quotes plus the plugin in
	   parentheses; every error message of the wrapper is built around
	   it. */
	CHECK(std::string{ao->GetName()} == "Our Null");
	CHECK(std::string{ao->GetPluginName()} == "null");
	CHECK(std::string{ao->GetLogName()} == "\"Our Null\" (null)");

	CHECK(ao->config_audio_format
		== AudioFormat{48000, SampleFormat::S16, 2});
	CHECK(ao->config_audio_format.IsFullyDefined());

	/* mixer_type=none in the section wins over the global default, so
	   there is neither a mixer nor a software volume filter */
	CHECK(ao->mixer == nullptr);

	/* The observers only see their Filter once the chain has been
	   opened; the constructor and Setup() do not open it. */
	CHECK(ao->volume_filter.Get() == nullptr);
	CHECK(ao->convert_filter.Get() == nullptr);

	/* The null device asks for neither enable/disable nor pause. */
	CHECK(!ao->SupportsEnableDisable());
	CHECK(!ao->SupportsPause());

	REQUIRE(ao->prepared_filter != nullptr);

	/* OpenOutputAndConvert() configures the convert filter of an open
	   chain, so the chain has to be opened first. */
	AudioFormat desired{44100, SampleFormat::S16, 2};
	auto filter = ao->prepared_filter->Open(desired);
	CHECK(ao->convert_filter.Get() != nullptr);

	ao->OpenOutputAndConvert(desired);
	CHECK(ao->out_audio_format == desired);

	const std::array<std::byte, 512> buf{};
	CHECK(ao->Play(buf) == buf.size());

	ao->Close(false);
}

TEST_CASE("audio_output_new with a partial format")
{
	EventLoop event_loop;
	const ReplayGainConfig replay_gain;

	AudioOutputDefaults defaults;
	defaults.mixer_type = MixerType::NONE;

	/* "44100:*:*" is a mask: the sample rate is fixed and everything
	   else stays open.  A device which does not set
	   FLAG_NEED_FULLY_DEFINED_AUDIO_FORMAT accepts it and keeps it
	   partial. */
	ConfigBlock block{1};
	block.AddBlockParam("type", "null");
	block.AddBlockParam("name", "Partial");
	block.AddBlockParam("format", "44100:*:*");
	block.AddBlockParam("mixer_type", "none");

	const auto bv = MakeOutputBlockView(block);
	auto ao = audio_output_new(event_loop, event_loop, replay_gain, bv,
				   defaults, nullptr);
	REQUIRE(ao != nullptr);

	CHECK(ao->config_audio_format
		== AudioFormat{44100, SampleFormat::UNDEFINED, 0});
	CHECK(ao->config_audio_format.IsDefined());
	CHECK(ao->config_audio_format.IsMaskDefined());
	CHECK(!ao->config_audio_format.IsFullyDefined());
	CHECK(ao->config_audio_format.IsMaskValid());
}

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * The plugin registry, the configuration facing factory (filter_configured_new
 * and FilterFactory) and the "a,b,c" chain parser.
 */

#include "filter/Factory.hxx"
#include "filter/Filter.hxx"
#include "filter/FilterPlugin.hxx"
#include "filter/LoadChain.hxx"
#include "filter/LoadOne.hxx"
#include "filter/Prepared.hxx"
#include "filter/Registry.hxx"
#include "config/Block.hxx"
#include "config/Data.hxx"
#include "pcm/AudioFormat.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <span>
#include <string>

namespace {

constexpr AudioFormat float_format{44100, SampleFormat::FLOAT, 2};
constexpr AudioFormat s16_format{44100, SampleFormat::S16, 2};

template<typename F>
std::string
ThrownMessage(F &&f)
{
	try {
		f();
	} catch (const std::exception &e) {
		return std::string{e.what()};
	}

	return "<no exception>";
}

/* a configuration with three filter templates of our own */
static ConfigData
MakeConfig()
{
	ConfigData config;

	for (const auto &[name, plugin] : {
		std::pair{"loud", "null"},
		std::pair{"quiet", "null"},
		std::pair{"sharp", "normalize"},
		std::pair{"broken", "weird"},
	}) {
		ConfigBlock block{7};
		block.AddBlockParam("name", name);
		block.AddBlockParam("plugin", plugin);
		config.AddBlock(ConfigBlockOption::AUDIO_FILTER, std::move(block));
	}

	return config;
}

} // namespace

TEST_CASE("[filter] the registry knows the plugins built into mpd")
{
	for (const char *name : {"null", "route", "normalize"}) {
		INFO("plugin " << name);
		const auto *plugin = filter_plugin_by_name(name);
		REQUIRE(plugin != nullptr);
		CHECK(std::string{plugin->name} == std::string{name});
		CHECK(plugin->init != nullptr);
	}
}

TEST_CASE("[filter] the registry lookup is by exact name")
{
	/* the helper plugins which exist only inside a chain are not
	   reachable by name, and the comparison is case sensitive */
	for (const char *name : {"", "NULL", "Null", "nullx", "null ",
		"volume", "convert", "two", "autodetect", "autoconvert"}) {
		INFO("plugin '" << name << "'");
		CHECK(filter_plugin_by_name(name) == nullptr);
	}
}

TEST_CASE("[filter] a filter section needs a plugin")
{
	ConfigBlock block{1};
	CHECK(ThrownMessage([&]{ filter_configured_new(block); })
		== "No filter plugin specified");

	block.AddBlockParam("plugin", "nosuch");
	CHECK(ThrownMessage([&]{ filter_configured_new(block); })
		== "No such filter plugin: nosuch");

	/* an empty value counts as a name, and that name is unknown */
	ConfigBlock empty_plugin{4};
	empty_plugin.AddBlockParam("plugin", "");
	CHECK(ThrownMessage([&]{ filter_configured_new(empty_plugin); })
		== "No such filter plugin: ");
}

TEST_CASE("[filter] the null filter passes the format and the data through")
{
	ConfigBlock block{2};
	block.AddBlockParam("plugin", "null");
	auto prepared = filter_configured_new(block);
	REQUIRE(prepared != nullptr);

	AudioFormat af = float_format;
	auto filter = prepared->Open(af);
	CHECK(af == float_format);
	CHECK(filter->GetOutAudioFormat() == float_format);

	static const std::byte data[] = {
		std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4},
		std::byte{5}, std::byte{6}, std::byte{7}, std::byte{8},
	};
	const auto out = filter->FilterPCM(std::span{data});
	CHECK(out.data() == data);
	CHECK(out.size() == sizeof(data));
	CHECK(filter->Flush().empty());
	CHECK(filter->ReadMore().empty());
}

TEST_CASE("[filter] a configured plugin may demand another input format")
{
	ConfigBlock block{3};
	block.AddBlockParam("plugin", "normalize");
	auto prepared = filter_configured_new(block);

	/* the normalizer works on 16 bit integers and says so */
	AudioFormat af = float_format;
	auto filter = prepared->Open(af);
	CHECK(af == s16_format);
	CHECK(filter->GetOutAudioFormat() == s16_format);
}

TEST_CASE("[filter] a filter template is looked up by name")
{
	const ConfigData config = MakeConfig();
	FilterFactory factory{config};

	CHECK(factory.MakeFilter("loud") != nullptr);
	CHECK(factory.MakeFilter("sharp") != nullptr);

	CHECK(ThrownMessage([&]{ factory.MakeFilter("nope"); })
		== "Filter template not found: nope");
	/* an empty name is a name, and it is not in the configuration */
	CHECK(ThrownMessage([&]{ factory.MakeFilter(""); })
		== "Filter template not found: ");
	/* the block was found, the plugin inside it was not */
	CHECK(ThrownMessage([&]{ factory.MakeFilter("broken"); })
		== "No such filter plugin: weird");
}

TEST_CASE("[filter] an empty chain spec yields no filter at all")
{
	const ConfigData config = MakeConfig();
	FilterFactory factory{config};

	for (const char *spec : {"", ",", ",,"}) {
		INFO("spec '" << spec << "'");
		std::unique_ptr<PreparedFilter> chain;
		CHECK_NOTHROW(filter_chain_parse(chain, factory, spec));
		CHECK(chain == nullptr);
	}
}

TEST_CASE("[filter] a chain spec is a comma separated list of templates")
{
	const ConfigData config = MakeConfig();
	FilterFactory factory{config};

	std::unique_ptr<PreparedFilter> chain;
	REQUIRE_NOTHROW(filter_chain_parse(chain, factory, "loud"));
	CHECK(chain != nullptr);

	/* empty segments are skipped, the two filters are folded */
	REQUIRE_NOTHROW(filter_chain_parse(chain, factory, "loud,,quiet"));
	CHECK(chain != nullptr);

	/* segments are not trimmed: the space belongs to the name */
	CHECK(ThrownMessage([&]{ filter_chain_parse(chain, factory, "loud, quiet"); })
		== "Filter template not found:  quiet");
	CHECK(ThrownMessage([&]{ filter_chain_parse(chain, factory, " loud"); })
		== "Filter template not found:  loud");

	/* a later segment may fail after the earlier ones were built */
	CHECK(ThrownMessage([&]{ filter_chain_parse(chain, factory, "loud,nope"); })
		== "Filter template not found: nope");
	CHECK(ThrownMessage([&]{ filter_chain_parse(chain, factory, "nope,loud"); })
		== "Filter template not found: nope");
}

TEST_CASE("[filter] a chain opens its members in order")
{
	const ConfigData config = MakeConfig();
	FilterFactory factory{config};

	std::unique_ptr<PreparedFilter> chain;
	REQUIRE_NOTHROW(filter_chain_parse(chain, factory, "loud,quiet"));
	REQUIRE(chain != nullptr);

	/* both members keep the format */
	AudioFormat af = float_format;
	auto filter = chain->Open(af);
	CHECK(af == float_format);
	CHECK(filter->GetOutAudioFormat() == float_format);

	/* a member which demands 16 bit gets a converter in front of
	   it: the chain still takes float and never tells the caller */
	REQUIRE_NOTHROW(filter_chain_parse(chain, factory, "sharp"));
	REQUIRE(chain != nullptr);
	AudioFormat af2 = float_format;
	auto filter2 = chain->Open(af2);
	CHECK(af2 == float_format);
	CHECK(filter2->GetOutAudioFormat() == s16_format);

	/* the demanding member as the head of a longer chain */
	REQUIRE_NOTHROW(filter_chain_parse(chain, factory, "sharp,loud"));
	REQUIRE(chain != nullptr);
	AudioFormat af3 = float_format;
	auto filter3 = chain->Open(af3);
	CHECK(af3 == float_format);
	CHECK(filter3->GetOutAudioFormat() == s16_format);

	/* and its data really arrives as 16 bit integers */
	static const float in[4] = {0.5f, -0.5f, 1.0f, -1.0f};
	static const int16_t expected[4] = {16384, -16384, 32767, -32768};
	const auto out = filter3->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(out.size() == sizeof(expected));
}

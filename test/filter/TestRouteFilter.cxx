// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * The "route" plugin: parsing the routes specification and moving whole
 * channels around, byte by byte.
 */

#include "filter/Filter.hxx"
#include "filter/FilterPlugin.hxx"
#include "filter/Prepared.hxx"
#include "filter/plugins/RouteFilterPlugin.hxx"
#include "config/Block.hxx"
#include "pcm/AudioFormat.hxx"
#include "pcm/SampleFormat.hxx"
#include "util/SpanCast.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr AudioFormat stereo_s16{44100, SampleFormat::S16, 2};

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

/* two frames of stereo s16: 0,1,2,3,4,5,6,7 */
constexpr int16_t in_stereo[8] = {0, 1, 2, 3, 4, 5, 6, 7};

struct Routed {
	AudioFormat format_after_open;
	AudioFormat out_format;
	std::vector<int16_t> samples;
};

/**
 * Opens the route plugin with the given specification on a stereo s16
 * input and runs one block of PCM through it.  An empty specification
 * leaves the option unset.
 */
static Routed
RunRoutes(std::string_view spec, AudioFormat in = stereo_s16)
{
	ConfigBlock block{5};
	if(!spec.empty())
		block.AddBlockParam("routes", std::string{spec});

	auto prepared = route_filter_plugin.init(block);
	AudioFormat af = in;
	auto filter = prepared->Open(af);

	const auto out = filter->FilterPCM(std::as_bytes(std::span{in_stereo}));
	const auto samples = FromBytesStrict<const int16_t>(out);
	return {
		af,
		filter->GetOutAudioFormat(),
		std::vector<int16_t>(samples.begin(), samples.end()),
	};
}

} // namespace

TEST_CASE("[filter] route defaults to a plain stereo pass through")
{
	const Routed r = RunRoutes("");
	CHECK(r.format_after_open == stereo_s16);
	CHECK(r.out_format == stereo_s16);
	CHECK(r.samples == std::vector<int16_t>{0, 1, 2, 3, 4, 5, 6, 7});

	const Routed explicit_identity = RunRoutes("0>0, 1>1");
	CHECK(explicit_identity.out_format == stereo_s16);
	CHECK(explicit_identity.samples == std::vector<int16_t>{0, 1, 2, 3, 4, 5, 6, 7});
}

TEST_CASE("[filter] route tolerates spaces around the channels")
{
	const Routed r = RunRoutes("  1>0 , 0>1  ");
	CHECK(r.out_format == stereo_s16);
	/* the channels are swapped */
	CHECK(r.samples == std::vector<int16_t>{1, 0, 3, 2, 5, 4, 7, 6});
}

TEST_CASE("[filter] the last route to a destination wins")
{
	const Routed r = RunRoutes("0>1, 0>1, 1>0");
	CHECK(r.out_format == stereo_s16);
	CHECK(r.samples == std::vector<int16_t>{1, 0, 3, 2, 5, 4, 7, 6});
}

TEST_CASE("[filter] a destination without source is silenced")
{
	/* channel 0 is never a destination, so it becomes silence while
	   channel 1 keeps its own input */
	const Routed r = RunRoutes("1>1");
	CHECK(r.out_format == stereo_s16);
	CHECK(r.samples == std::vector<int16_t>{0, 1, 0, 3, 0, 5, 0, 7});
}

TEST_CASE("[filter] a source beyond the input channels is silenced")
{
	/* channel 7 does not exist in stereo: the destination is one
	   silent channel */
	const Routed r = RunRoutes("7>0");
	CHECK(r.out_format == (AudioFormat{44100, SampleFormat::S16, 1}));
	CHECK(r.samples == std::vector<int16_t>{0, 0, 0, 0});

	/* channel 3 exists as a destination but not as a source */
	const Routed wide = RunRoutes("3>3");
	CHECK(wide.out_format == (AudioFormat{44100, SampleFormat::S16, 4}));
	CHECK(wide.samples == std::vector<int16_t>(16, 0));
}

TEST_CASE("[filter] route widens the output to the highest destination")
{
	const Routed r = RunRoutes("0>7");
	CHECK(r.out_format == (AudioFormat{44100, SampleFormat::S16, 8}));
	CHECK(r.format_after_open == stereo_s16);
	/* input channel 0 lands in output channel 7 of every frame */
	CHECK(r.samples == std::vector<int16_t>{
		0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 0, 2,
		0, 0, 0, 0, 0, 0, 0, 4,
		0, 0, 0, 0, 0, 0, 0, 6,
	});
}

TEST_CASE("[filter] a trailing half frame is dropped")
{
	ConfigBlock block{6};
	block.AddBlockParam("routes", "0>0, 1>1");
	auto prepared = route_filter_plugin.init(block);

	AudioFormat af = stereo_s16;
	auto filter = prepared->Open(af);

	static const int16_t odd[5] = {10, 20, 30, 40, 50};
	const auto out = filter->FilterPCM(std::as_bytes(std::span{odd}));
	const auto samples = FromBytesStrict<const int16_t>(out);
	REQUIRE(samples.size() == 4);
	CHECK(std::equal(samples.begin(), samples.end(), std::begin(odd)));
}

TEST_CASE("[filter] route copies whole samples of any format")
{
	ConfigBlock block{7};
	block.AddBlockParam("routes", "1>0, 0>1");
	auto prepared = route_filter_plugin.init(block);

	AudioFormat af{48000, SampleFormat::FLOAT, 2};
	auto filter = prepared->Open(af);
	CHECK(af == (AudioFormat{48000, SampleFormat::FLOAT, 2}));
	CHECK(filter->GetOutAudioFormat() == (AudioFormat{48000, SampleFormat::FLOAT, 2}));

	static const float in[4] = {1.0f, 2.0f, -3.0f, 4.0f};
	static const float expected[4] = {2.0f, 1.0f, 4.0f, -3.0f};
	const auto out = filter->FilterPCM(std::as_bytes(std::span{in}));
	REQUIRE(out.size() == sizeof(expected));
	const auto samples = FromBytesStrict<const float>(out);
	CHECK(std::equal(samples.begin(), samples.end(), std::begin(expected)));
}

TEST_CASE("[filter] route rejects a malformed specification")
{
	for (const char *spec : {"0>0,", "0>1 2", "a>b", "0>>1", ">1"}) {
		INFO("routes '" << spec << "'");
		CHECK(ThrownMessage([&]{ RunRoutes(spec); })
			== "Malformed 'routes' specification");
	}
}

TEST_CASE("[filter] route rejects channel numbers of eight and above")
{
	CHECK(ThrownMessage([&]{ RunRoutes("8>0"); })
		== "Invalid source channel number: 8");
	CHECK(ThrownMessage([&]{ RunRoutes("0>8"); })
		== "Invalid destination channel number: 8");
	CHECK(ThrownMessage([&]{ RunRoutes("1>1, 9>0"); })
		== "Invalid source channel number: 9");
}

TEST_CASE("[filter] route leaves the input format alone")
{
	/* the filter reports a different channel count but never
	   rewrites what the caller asked for */
	const Routed narrow = RunRoutes("1>0", (AudioFormat{44100, SampleFormat::S16, 4}));
	CHECK(narrow.format_after_open == (AudioFormat{44100, SampleFormat::S16, 4}));
	CHECK(narrow.out_format == (AudioFormat{44100, SampleFormat::S16, 1}));
}

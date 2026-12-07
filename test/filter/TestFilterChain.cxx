// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * The chaining layer: how PreparedTwoFilters negotiates an audio format
 * between two filters, how FilterPCM(), ReadMore() and Flush() travel
 * through TwoFilters, and how autoconvert_filter_new() papers over a
 * filter which demands another input format.
 */

#include "filter/Filter.hxx"
#include "filter/Prepared.hxx"
#include "filter/plugins/AutoConvertFilterPlugin.hxx"
#include "filter/plugins/TwoFilters.hxx"
#include "pcm/AudioFormat.hxx"
#include "util/SpanCast.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr AudioFormat float_format{44100, SampleFormat::FLOAT, 2};
constexpr AudioFormat s16_format{44100, SampleFormat::S16, 2};

/* eight distinct bytes, used as the input of a chain */
const std::byte in_bytes[] = {
	std::byte{0x11}, std::byte{0x22}, std::byte{0x33}, std::byte{0x44},
	std::byte{0x55}, std::byte{0x66}, std::byte{0x77}, std::byte{0x88},
};
const std::byte head_bytes[] = {std::byte{0xa0}, std::byte{0xa1}};
const std::byte tail_bytes[] = {std::byte{0xb0}, std::byte{0xb1}, std::byte{0xb2}};
const std::byte tail_flush_bytes[] = {std::byte{0xc0}};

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

/**
 * Counts every call and hands back exactly the spans a test asked for,
 * so that a chain can be observed from the outside.
 */
class EchoFilter final : public Filter {
	void Logged(const char *method) {
		if(log != nullptr)
			log->push_back(name + "." + method);
	}

public:
	std::span<const std::byte> result{}, more_result{}, flush_result{};
	bool passthrough = false;

	std::string name;
	std::vector<std::string> *log = nullptr;

	unsigned reset_calls = 0, filter_calls = 0;
	unsigned read_more_calls = 0, flush_calls = 0;
	std::span<const std::byte> last_src{};

	explicit EchoFilter(AudioFormat af) noexcept :Filter(af) {}

	void Reset() noexcept override {
		++reset_calls;
		Logged("reset");
	}

	std::span<const std::byte> FilterPCM(std::span<const std::byte> src) override {
		++filter_calls;
		last_src = src;
		Logged("filter");
		return passthrough ? src : result;
	}

	std::span<const std::byte> ReadMore() override {
		++read_more_calls;
		Logged("read_more");
		return more_result;
	}

	std::span<const std::byte> Flush() override {
		++flush_calls;
		Logged("flush");
		return flush_result;
	}
};

/**
 * Opens an #EchoFilter, optionally overwriting the caller's audio
 * format the way a demanding plugin would.
 */
class PreparedEcho final : public PreparedFilter {
	std::optional<AudioFormat> required;
	std::string name;
	std::vector<std::string> *log;

public:
	unsigned opens = 0;
	AudioFormat seen = AudioFormat::Undefined();
	EchoFilter *created = nullptr;

	explicit PreparedEcho(std::string _name,
			      std::optional<AudioFormat> _required = {},
			      std::vector<std::string> *_log = nullptr) noexcept
		:required(_required), name(std::move(_name)), log(_log) {}

	std::unique_ptr<Filter> Open(AudioFormat &af) override;
};

std::unique_ptr<Filter>
PreparedEcho::Open(AudioFormat &af)
{
	++opens;
	seen = af;
	if(required)
		af = *required;

	auto filter = std::make_unique<EchoFilter>(af);
	filter->name = name;
	filter->log = log;
	created = filter.get();
	return filter;
}

} // namespace

TEST_CASE("[filter] chain hands the head output format to the tail")
{
	std::vector<std::string> log;
	auto first = std::make_unique<PreparedEcho>("head", s16_format, &log);
	auto *first_raw = first.get();
	auto second = std::make_unique<PreparedEcho>("tail", std::nullopt, &log);
	auto *second_raw = second.get();

	PreparedTwoFilters chain{std::move(first), std::move(second), "tail"};

	AudioFormat af = float_format;
	auto filter = chain.Open(af);

	/* the head overwrote the callers format, and the tail was
	   offered whatever the head actually produces */
	CHECK(first_raw->opens == 1);
	CHECK(second_raw->opens == 1);
	CHECK(first_raw->seen == float_format);
	CHECK(second_raw->seen == s16_format);
	CHECK(af == s16_format);
	CHECK(filter->GetOutAudioFormat() == s16_format);
	CHECK(log.empty());
}

TEST_CASE("[filter] chain rejects a tail which changed the input format")
{
	auto first = std::make_unique<PreparedEcho>("head");
	auto *first_raw = first.get();
	auto second = std::make_unique<PreparedEcho>("tail", s16_format);
	auto *second_raw = second.get();

	PreparedTwoFilters chain{std::move(first), std::move(second), "tail"};

	AudioFormat af = float_format;
	/* both filters are open already when the mismatch is noticed,
	   and the message names the tail filter and the format it was
	   fed */
	CHECK(ThrownMessage([&]{ chain.Open(af); })
		== "Audio format not supported by filter \"tail\": 44100:f:2");
	CHECK(first_raw->opens == 1);
	CHECK(second_raw->opens == 1);
	CHECK(second_raw->seen == float_format);
}

TEST_CASE("[filter] chain hides the tail while the head swallows the input")
{
	auto first = std::make_unique<PreparedEcho>("head");
	auto *first_raw = first.get();
	auto second = std::make_unique<PreparedEcho>("tail");
	auto *second_raw = second.get();

	PreparedTwoFilters chain{std::move(first), std::move(second), "tail"};

	AudioFormat af = float_format;
	auto filter = chain.Open(af);
	EchoFilter *const head = first_raw->created;
	EchoFilter *const tail = second_raw->created;

	tail->result = std::span{tail_bytes};
	/* the head emitted nothing: the tail must not be called */
	CHECK(filter->FilterPCM(std::span{in_bytes}).empty());
	CHECK(head->filter_calls == 1);
	CHECK(tail->filter_calls == 0);

	/* as soon as the head emits, the tail is fed exactly that */
	head->result = std::span{head_bytes};
	const auto out = filter->FilterPCM(std::span{in_bytes});
	CHECK(head->last_src.data() == in_bytes);
	CHECK(head->last_src.size() == sizeof(in_bytes));
	CHECK(tail->last_src.data() == head_bytes);
	CHECK(tail->last_src.size() == sizeof(head_bytes));
	CHECK(out.data() == tail_bytes);
	CHECK(out.size() == sizeof(tail_bytes));
}

TEST_CASE("[filter] chain passes data through both filters")
{
	auto first = std::make_unique<PreparedEcho>("head");
	auto *first_raw = first.get();
	auto second = std::make_unique<PreparedEcho>("tail");
	auto *second_raw = second.get();

	PreparedTwoFilters chain{std::move(first), std::move(second), "tail"};

	AudioFormat af = float_format;
	auto filter = chain.Open(af);
	first_raw->created->passthrough = true;
	second_raw->created->passthrough = true;

	const auto out = filter->FilterPCM(std::span{in_bytes});
	CHECK(second_raw->created->last_src.data() == in_bytes);
	CHECK(out.data() == in_bytes);
	CHECK(out.size() == sizeof(in_bytes));
}

TEST_CASE("[filter] chain resets the head before the tail")
{
	std::vector<std::string> log;
	auto first = std::make_unique<PreparedEcho>("head", std::nullopt, &log);
	auto second = std::make_unique<PreparedEcho>("tail", std::nullopt, &log);

	PreparedTwoFilters chain{std::move(first), std::move(second), "tail"};

	AudioFormat af = float_format;
	auto filter = chain.Open(af);

	filter->Reset();
	filter->Reset();
	CHECK(log == std::vector<std::string>{"head.reset", "tail.reset",
			"head.reset", "tail.reset"});
}

TEST_CASE("[filter] chain read more drains the tail before the head is asked")
{
	auto first = std::make_unique<PreparedEcho>("head");
	auto *first_raw = first.get();
	auto second = std::make_unique<PreparedEcho>("tail");
	auto *second_raw = second.get();

	PreparedTwoFilters chain{std::move(first), std::move(second), "tail"};

	AudioFormat af = float_format;
	auto filter = chain.Open(af);
	EchoFilter *const head = first_raw->created;
	EchoFilter *const tail = second_raw->created;

	/* pending tail data wins, the head is not even queried */
	tail->more_result = std::span{tail_bytes};
	CHECK(filter->ReadMore().data() == tail_bytes);
	CHECK(tail->read_more_calls == 1);
	CHECK(head->read_more_calls == 0);

	/* now the head has more, and its output goes through the tail */
	tail->more_result = {};
	head->more_result = std::span{head_bytes};
	tail->result = std::span{tail_bytes};
	CHECK(filter->ReadMore().data() == tail_bytes);
	CHECK(head->read_more_calls == 1);
	CHECK(tail->last_src.data() == head_bytes);

	/* both are exhausted: the head is asked again but the tail is
	   not fed */
	const unsigned tail_filter_calls = tail->filter_calls;
	head->more_result = {};
	CHECK(filter->ReadMore().empty());
	CHECK(head->read_more_calls == 2);
	CHECK(tail->read_more_calls == 3);
	CHECK(tail->filter_calls == tail_filter_calls);
}

TEST_CASE("[filter] chain flush reaches the tail last")
{
	auto first = std::make_unique<PreparedEcho>("head");
	auto *first_raw = first.get();
	auto second = std::make_unique<PreparedEcho>("tail");
	auto *second_raw = second.get();

	PreparedTwoFilters chain{std::move(first), std::move(second), "tail"};

	AudioFormat af = float_format;
	auto filter = chain.Open(af);
	EchoFilter *const head = first_raw->created;
	EchoFilter *const tail = second_raw->created;

	/* data the tail still holds is returned first, the head is
	   untouched */
	tail->more_result = std::span{tail_bytes};
	CHECK(filter->Flush().data() == tail_bytes);
	CHECK(head->flush_calls == 0);
	CHECK(tail->flush_calls == 0);

	/* the head flush result is piped through the tail ... */
	tail->more_result = {};
	head->flush_result = std::span{head_bytes};
	tail->result = std::span{tail_bytes};
	CHECK(filter->Flush().data() == tail_bytes);
	CHECK(head->flush_calls == 1);
	CHECK(tail->last_src.data() == head_bytes);
	CHECK(tail->flush_calls == 0);

	/* ... and because that early return did not note the head as
	   flushed, the head is flushed a second time before the tail
	   finally sees Flush() */
	head->flush_result = {};
	tail->flush_result = std::span{tail_flush_bytes};
	CHECK(filter->Flush().data() == tail_flush_bytes);
	CHECK(head->flush_calls == 2);
	CHECK(tail->flush_calls == 1);

	/* the tail is flushed on every further call */
	tail->flush_result = {};
	CHECK(filter->Flush().empty());
	CHECK(head->flush_calls == 2);
	CHECK(tail->flush_calls == 2);
}

TEST_CASE("[filter] chaining a single filter keeps it alone")
{
	auto first = std::make_unique<PreparedEcho>("head");
	auto *first_raw = first.get();
	std::unique_ptr<PreparedFilter> folded =
		ChainFilters(std::move(first), nullptr, "tail");
	CHECK(folded.get() == first_raw);

	std::unique_ptr<PreparedFilter> none;
	auto second = std::make_unique<PreparedEcho>("tail");
	auto *second_raw = second.get();
	folded = ChainFilters(std::move(none), std::move(second), "tail");
	CHECK(folded.get() == second_raw);
}

TEST_CASE("[filter] chaining two filters folds them into a pair")
{
	auto first = std::make_unique<PreparedEcho>("head");
	auto *first_raw = first.get();
	auto second = std::make_unique<PreparedEcho>("tail");
	auto *second_raw = second.get();

	std::unique_ptr<PreparedFilter> folded =
		ChainFilters(std::move(first), std::move(second), "tail");
	REQUIRE(folded != nullptr);
	CHECK(folded.get() != first_raw);
	CHECK(folded.get() != second_raw);

	/* the folded pair opens exactly like a hand written one */
	AudioFormat af = float_format;
	auto filter = folded->Open(af);
	CHECK(first_raw->created != nullptr);
	CHECK(second_raw->created != nullptr);
	CHECK(second_raw->seen == float_format);
	CHECK(filter->GetOutAudioFormat() == float_format);

	/* and it complains about the tail by the name it was given */
	auto demanding = std::make_unique<PreparedEcho>("head");
	auto tail = std::make_unique<PreparedEcho>("tail", s16_format);
	auto pair = ChainFilters(std::move(demanding), std::move(tail), "named");
	AudioFormat af2 = float_format;
	CHECK(ThrownMessage([&]{ pair->Open(af2); })
		== "Audio format not supported by filter \"named\": 44100:f:2");
}

TEST_CASE("[filter] autoconvert leaves an agreeing filter alone")
{
	auto child = std::make_unique<PreparedEcho>("child");
	auto *child_raw = child.get();
	auto prepared = autoconvert_filter_new(std::move(child));

	AudioFormat af = float_format;
	auto filter = prepared->Open(af);

	/* no converter was inserted: this is the child's own object */
	CHECK(filter.get() == child_raw->created);
	CHECK(af == float_format);
	CHECK(filter->GetOutAudioFormat() == float_format);

	static const float in[4] = {0.5f, -0.25f, 1.0f, -1.0f};
	child_raw->created->passthrough = true;
	const auto out = filter->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(out.data() == (const std::byte *)in);
	CHECK(out.size() == sizeof(in));
}

TEST_CASE("[filter] autoconvert inserts a converter for a demanding filter")
{
	auto child = std::make_unique<PreparedEcho>("child", s16_format);
	auto *child_raw = child.get();
	auto prepared = autoconvert_filter_new(std::move(child));

	AudioFormat af = float_format;
	auto filter = prepared->Open(af);

	CHECK(filter.get() != child_raw->created);
	/* the whole point of the wrapper: the caller is not told to
	   change its format, the inserted converter eats the difference */
	CHECK(af == float_format);
	CHECK(filter->GetOutAudioFormat() == s16_format);

	/* the inserted front filter really converts, with the measured
	   float to s16 numbers */
	static const float in[6] = {0.5f, -0.5f, 0.25f, 1.0f, -1.0f, 0.0f};
	static const int16_t expected[6] = {16384, -16384, 8192, 32767, -32768, 0};
	child_raw->created->passthrough = true;
	const auto out = filter->FilterPCM(std::as_bytes(std::span{in}));
	CHECK(out.size() == sizeof(expected));
	const auto samples = FromBytesStrict<const int16_t>(out);
	REQUIRE(samples.size() == std::size(expected));
	CHECK(std::equal(samples.begin(), samples.end(), std::begin(expected)));
}

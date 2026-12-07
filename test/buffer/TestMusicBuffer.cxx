// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * The chunk pool shared by the player thread, the music pipe and every audio
 * output: MusicBuffer on top of SliceBuffer, plus the Write() and Expand()
 * bookkeeping of a single MusicChunk.
 */

#include "MusicBuffer.hxx"
#include "MusicChunk.hxx"
#include "MusicChunkPtr.hxx"
#include "Chrono.hxx"
#include "pcm/AudioFormat.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <vector>

namespace {

constexpr AudioFormat stereo_s16{44100, SampleFormat::S16, 2};

/* the PCM area of a chunk, rounded down to a whole frame */
constexpr size_t data_size = CHUNK_SIZE - sizeof(MusicChunkInfo);

} // namespace

TEST_CASE("[buffer] a chunk is exactly one CHUNK_SIZE object")
{
	CHECK(sizeof(MusicChunk) == CHUNK_SIZE);
	CHECK(data_size < CHUNK_SIZE);
}

TEST_CASE("[buffer] the pool hands out every chunk exactly once")
{
	MusicBuffer buffer{4};
	CHECK(buffer.GetSize() == 4);
	CHECK(!buffer.IsFull());

	/* the pointers are handed over deliberately, so that Return() is
	   what puts them back */
	std::vector<MusicChunk *> chunks;
	for (unsigned i = 0; i < buffer.GetSize(); ++i) {
		auto chunk = buffer.Allocate();
		REQUIRE(chunk != nullptr);
		CHECK(chunk->length == 0);
		chunks.push_back(chunk.release());
	}

	CHECK(buffer.IsFull());
	/* the fifth chunk simply does not exist */
	CHECK(buffer.Allocate() == nullptr);

	for (MusicChunk *chunk : chunks)
		buffer.Return(chunk);
	CHECK(!buffer.IsFull());

	/* all four are up for grabs again */
	std::vector<MusicChunkPtr> again;
	for (unsigned i = 0; i < buffer.GetSize(); ++i) {
		auto chunk = buffer.Allocate();
		REQUIRE(chunk != nullptr);
		again.push_back(std::move(chunk));
	}
	CHECK(buffer.IsFull());
}

TEST_CASE("[buffer] dropping the pointer returns the chunk")
{
	MusicBuffer buffer{1};
	MusicChunk *raw;
	{
		auto chunk = buffer.Allocate();
		REQUIRE(chunk != nullptr);
		raw = chunk.get();
		CHECK(buffer.IsFull());
	}
	/* the deleter of MusicChunkPtr puts it back here */
	CHECK(!buffer.IsFull());

	auto again = buffer.Allocate();
	REQUIRE(again != nullptr);
	CHECK(again.get() == raw);
}

TEST_CASE("[buffer] returning a chunk frees the chain behind it")
{
	MusicBuffer buffer{3};
	auto first = buffer.Allocate();
	auto second = buffer.Allocate();
	auto third = buffer.Allocate();
	REQUIRE(first != nullptr);
	REQUIRE(second != nullptr);
	REQUIRE(third != nullptr);
	CHECK(buffer.Allocate() == nullptr);

	first->next = std::move(second);

	MusicChunk *raw_first = first.release();
	MusicChunk *raw_third = third.release();
	buffer.Return(raw_first);
	buffer.Return(raw_third);

	/* second went back to the pool together with first */
	CHECK(!buffer.IsFull());
	std::vector<MusicChunkPtr> again;
	for (unsigned i = 0; i < buffer.GetSize(); ++i) {
		auto chunk = buffer.Allocate();
		REQUIRE(chunk != nullptr);
		again.push_back(std::move(chunk));
	}
	/* all three are held by #again now, so the pool is drained */
	CHECK(buffer.IsFull());
}

TEST_CASE("[buffer] the crossfade chunk goes back with its host")
{
	MusicBuffer buffer{2};
	auto host = buffer.Allocate();
	auto mixed = buffer.Allocate();
	REQUIRE(host != nullptr);
	REQUIRE(mixed != nullptr);

	host->other = std::move(mixed);

	MusicChunk *raw_host = host.release();
	buffer.Return(raw_host);

	/* Return() clears next and other before it takes the lock, so
	   both chunks end up free */
	CHECK(!buffer.IsFull());
	auto a = buffer.Allocate();
	auto b = buffer.Allocate();
	CHECK(a != nullptr);
	CHECK(b != nullptr);
	CHECK(buffer.Allocate() == nullptr);
}

TEST_CASE("[buffer] pre-populating the pool keeps its size")
{
	MusicBuffer buffer{8};
	buffer.PopulateMemory();
	CHECK(buffer.GetSize() == 8);
	CHECK(!buffer.IsFull());

	auto chunk = buffer.Allocate();
	REQUIRE(chunk != nullptr);
	CHECK(!buffer.IsFull());
}

TEST_CASE("[buffer] a fresh chunk writes whole frames")
{
	MusicBuffer buffer{1};
	auto chunk = buffer.Allocate();
	REQUIRE(chunk != nullptr);

	CHECK(chunk->length == 0);
	CHECK(chunk->IsEmpty());

	const auto writable = chunk->Write(stereo_s16, SongTime::FromS(3u), 192);
	/* the whole data area, but never a partial frame */
	CHECK(writable.size() == data_size - data_size % stereo_s16.GetFrameSize());
	CHECK(writable.size() % stereo_s16.GetFrameSize() == 0);
	/* Write() only offers room, it does not claim it */
	CHECK(chunk->length == 0);
	CHECK(chunk->bit_rate == 192);
	CHECK(chunk->time == SongTime::FromS(3u));

	static const int16_t samples[4] = {7, -7, 32767, -32768};
	std::memcpy(writable.data(), samples, sizeof(samples));
	CHECK(!chunk->Expand(stereo_s16, sizeof(samples)));
	CHECK(chunk->length == sizeof(samples));
	CHECK(!chunk->IsEmpty());

	const auto read = chunk->ReadData();
	REQUIRE(read.size() == sizeof(samples));
	CHECK(std::memcmp(read.data(), samples, sizeof(samples)) == 0);
}

TEST_CASE("[buffer] a filled chunk keeps the stamp of its first byte")
{
	MusicBuffer buffer{1};
	auto chunk = buffer.Allocate();
	REQUIRE(chunk != nullptr);

	const auto writable = chunk->Write(stereo_s16, SongTime::FromS(3u), 192);
	REQUIRE(!chunk->Expand(stereo_s16, 8));

	/* appending must not rewrite the time stamp or the bit rate */
	const auto more = chunk->Write(stereo_s16, SongTime::FromS(9u), 999);
	CHECK(chunk->bit_rate == 192);
	CHECK(chunk->time == SongTime::FromS(3u));
	CHECK(more.size() == writable.size() - 8);
	CHECK(more.data() == writable.data() + 8);

	/* filling it to the brim reports the chunk as full */
	REQUIRE(chunk->Expand(stereo_s16, more.size()));
	CHECK(chunk->length == writable.size());
	CHECK(chunk->Write(stereo_s16, SongTime::FromS(12u), 128).empty());
}

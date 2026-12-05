// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "SongArena.hxx"
#include "DetachedSong.hxx"

#include <sys/mman.h>
#include <unistd.h>

#include <cassert>
#include <cstring>
#include <utility>

SongArena::~SongArena() noexcept
{
	for (auto &block : blocks_) {
		if (block.header != nullptr) {
			::munmap(block.header, block.map_size);
		}
	}
	blocks_.clear();
}

SongArena::Block *
SongArena::AddBlock() noexcept
{
	/* calculate capacity: how many slots fit after the header */
	const size_t header_size = sizeof(BlockHeader);
	const size_t data_size = BLOCK_SIZE > header_size
		? BLOCK_SIZE - header_size
		: 0;
	const size_t capacity = data_size / SLOT_SIZE;
	if (capacity == 0)
		return nullptr;

	const size_t map_size = BLOCK_SIZE;

	/* mmap a new block */
	void *mem = ::mmap(nullptr, map_size, PROT_READ | PROT_WRITE,
			   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (mem == MAP_FAILED)
		return nullptr;

	/* initialize header */
	auto *header = static_cast<BlockHeader *>(mem);
	header->live_count.store(0, std::memory_order_relaxed);

	Block block;
	block.header = header;
	block.capacity = (unsigned)capacity;
	block.next_slot = 0;
	block.map_size = map_size;

	blocks_.push_back(std::move(block));
	return &blocks_.back();
}

void *
SongArena::Allocate() noexcept
{
	/* try to find a block with free slots */
	for (auto &b : blocks_) {
		if (b.next_slot < b.capacity) {
			unsigned idx = b.next_slot++;
			b.header->live_count.fetch_add(1,
						       std::memory_order_relaxed);
			total_live_.fetch_add(1, std::memory_order_relaxed);
			return b.GetSlot(idx);
		}
	}

	/* no room — add a new block */
	auto *block = AddBlock();
	if (block == nullptr)
		return nullptr;

	unsigned idx = block->next_slot++;
	block->header->live_count.store(1, std::memory_order_relaxed);
	total_live_.fetch_add(1, std::memory_order_relaxed);
	return block->GetSlot(idx);
}

void
SongArena::Free(void *ptr) noexcept
{
	if (ptr == nullptr)
		return;

	auto *block = FindBlock(ptr);
	assert(block != nullptr);

	unsigned prev = block->header->live_count.fetch_sub(
		1, std::memory_order_relaxed);
	assert(prev > 0);

	total_live_.fetch_sub(1, std::memory_order_relaxed);

	/* if the block is now empty, unmap it and remove from our list */
	if (prev == 1) {
		auto *hdr = block->header;
		const auto map_sz = block->map_size;
		::munmap(hdr, map_sz);
		/* remove from blocks_ */
		for (auto it = blocks_.begin(); it != blocks_.end(); ++it) {
			if (it->header == hdr) {
				blocks_.erase(it);
				break;
			}
		}
	}
}

bool
SongArena::Owns(const void *ptr) const noexcept
{
	return FindBlock(ptr) != nullptr;
}

DetachedSong *
SongArena::Construct(const DetachedSong &source) noexcept
{
	void *slot = Allocate();
	if (slot == nullptr)
		return nullptr;

	/* determine URI sizes */
	const auto uri_sv = source.GetURI();
	const bool has_real = source.HasRealURI();
	const auto real_sv = has_real ? source.GetRealURI() : std::string_view{};

	const size_t uri_len = uri_sv.size();
	const size_t real_len = real_sv.size();

	/* can both URIs fit inline in the slot after the DetachedSong? */
	const size_t needed = (uri_len + 1) + (real_len > 0 ? real_len + 1 : 0);
	const bool inline_strings = needed <= INLINE_SPACE;

	/* construct DetachedSong in the slot (default — empty) */
	auto *song = ::new (slot) DetachedSong();

	if (inline_strings) [[likely]] {
		/* copy strings into the slot after the DetachedSong */
		char *uri_buf = (char *)slot + sizeof(DetachedSong);
		std::memcpy(uri_buf, uri_sv.data(), uri_len + 1);

		char *real_buf = nullptr;
		if (real_len > 0) {
			real_buf = uri_buf + uri_len + 1;
			std::memcpy(real_buf, real_sv.data(), real_len + 1);
		}

		/* tell DetachedSong to use the arena memory */
		song->SetUriFromArena(uri_buf, real_buf);
	} else {
		/* fallback: strdup onto the heap, owns_uri=true */
		song->SetURI(uri_sv);
		song->SetRealURI(real_sv);
	}

	/* copy other metadata */
	song->SetTag(source.GetTag());
	song->SetLastModified(source.GetLastModified());
	song->SetAdded(source.GetAdded());
	song->SetStartTime(source.GetStartTime());
	song->SetEndTime(source.GetEndTime());
	song->SetAudioFormat(source.GetAudioFormat());

	return song;
}

void
SongArena::Destroy(DetachedSong *song) noexcept
{
	if (song == nullptr)
		return;

	/* call the destructor.  If owns_uri is true (fallback
	   path in Construct), the strings are freed here.
	   If owns_uri is false (inline strings in arena),
	   the destructor skips string deallocation. */
	song->~DetachedSong();

	/* release the slot back to the arena */
	Free(static_cast<void *>(song));
}

SongArena::Block *
SongArena::FindBlock(const void *ptr) noexcept
{
	/* linear scan over blocks — typically < 20 entries, fast enough */
	for (auto &b : blocks_) {
		const char *start = (const char *)b.header;
		const char *end = start + b.map_size;
		if (ptr >= start && ptr < end)
			return &b;
	}
	return nullptr;
}

const SongArena::Block *
SongArena::FindBlock(const void *ptr) const noexcept
{
	for (const auto &b : blocks_) {
		const char *start = (const char *)b.header;
		const char *end = start + b.map_size;
		if (ptr >= start && ptr < end)
			return &b;
	}
	return nullptr;
}

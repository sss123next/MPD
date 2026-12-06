// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "SongArena.hxx"
#include "DetachedSong.hxx"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>
#endif

#include <cassert>
#include <cstring>
#include <utility>

/* One block is one anonymous read/write mapping, released in one go when
   its last song goes away; #UnmapBlock() ignores @a size on Windows
   because MEM_RELEASE returns the whole mapping. */
#ifdef _WIN32
static void *
MapBlock(size_t size) noexcept {
	return ::VirtualAlloc(nullptr, size, MEM_COMMIT|MEM_RESERVE,
			      PAGE_READWRITE);
}

static void
UnmapBlock(void *address, size_t size) noexcept {
	(void)size;
	::VirtualFree(address, 0, MEM_RELEASE);
}
#else
static void *
MapBlock(size_t size) noexcept {
	void *mem = ::mmap(nullptr, size, PROT_READ | PROT_WRITE,
			   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	return mem == MAP_FAILED ? nullptr : mem;
}

static void
UnmapBlock(void *address, size_t size) noexcept {
	::munmap(address, size);
}
#endif

SongArena::~SongArena() noexcept
{
	for (auto &block : blocks_) {
		if (block.header != nullptr)
			UnmapBlock(block.header, block.map_size);
	}
	blocks_.clear();
}

SongArena::Block *
SongArena::AddBlock() noexcept
{
	const size_t header_size = sizeof(BlockHeader);
	const size_t map_size = BLOCK_SIZE;

	void *mem = MapBlock(map_size);
	if (mem == nullptr)
		return nullptr;

	auto *header = static_cast<BlockHeader *>(mem);
	header->live_count.store(0, std::memory_order_relaxed);
	header->bump = (char *)mem + header_size;
	header->end = (char *)mem + map_size;

	Block block;
	block.header = header;
	block.map_size = map_size;

	blocks_.push_back(std::move(block));
	return &blocks_.back();
}

void *
SongArena::Allocate(size_t size) noexcept
{
	/* align to 8 bytes */
	size = (size + 7) & ~(size_t)7;

	/* try to find a block with enough space */
	for (auto &b : blocks_) {
		if (b.header->bump + size <= b.header->end) {
			void *ptr = b.header->bump;
			b.header->bump += size;
			b.header->live_count.fetch_add(1,
						       std::memory_order_relaxed);
			total_live_.fetch_add(1, std::memory_order_relaxed);
			return ptr;
		}
	}

	/* no room — add a new block */
	auto *block = AddBlock();
	if (block == nullptr)
		return nullptr;

	void *ptr = block->header->bump;
	block->header->bump += size;
	block->header->live_count.store(1, std::memory_order_relaxed);
	total_live_.fetch_add(1, std::memory_order_relaxed);
	return ptr;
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
		UnmapBlock(hdr, map_sz);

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
	/* calculate total size needed: struct + URI + real_URI */
	const auto uri_sv = source.GetURI();
	const size_t uri_len = uri_sv.size();

	const bool has_real = source.HasRealURI();
	const auto real_sv = has_real ? source.GetRealURI() : std::string_view{};
	const size_t real_len = real_sv.size();

	const size_t total = sizeof(DetachedSong)
		+ uri_len + 1
		+ (real_len > 0 ? real_len + 1 : 0);

	void *slot = Allocate(total);
	if (slot == nullptr)
		return nullptr;

	/* construct DetachedSong in the slot (default — empty) */
	auto *song = ::new (slot) DetachedSong();

	/* copy URI strings into the slot right after the struct */
	char *uri_buf = (char *)slot + sizeof(DetachedSong);
	std::memcpy(uri_buf, uri_sv.data(), uri_len + 1);

	char *real_buf = nullptr;
	if (real_len > 0) {
		real_buf = uri_buf + uri_len + 1;
		std::memcpy(real_buf, real_sv.data(), real_len + 1);
	}

	/* tell DetachedSong to use the arena memory */
	song->SetUriFromArena(*this, uri_buf, real_buf);

	/* copy other metadata */
	song->SetTag(source.GetTag());
	song->SetLastModified(source.GetLastModified());
	song->SetAdded(source.GetAdded());
	song->SetStartTime(source.GetStartTime());
	song->SetEndTime(source.GetEndTime());
	song->SetAudioFormat(source.GetAudioFormat());

	return song;
}

SongArena::Block *
SongArena::FindBlock(const void *ptr) noexcept
{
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

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_SONG_ARENA_HXX
#define MPD_SONG_ARENA_HXX

#include "DetachedSong.hxx"

#include <atomic>
#include <cstddef>
#include <vector>

/**
 * A bump-pointer memory arena for #DetachedSong objects backed by
 * mmap'd blocks.
 *
 * Each allocation stores one DetachedSong with its URI/real_URI
 * strings inline, placed contiguously in the block.  Individual
 * frees only decrement a block-level live counter; when it reaches
 * zero the entire block is munmap'd and its memory returned to the
 * OS atomically.
 *
 * This design avoids the fragmentation that occurs when thousands
 * of small heap allocations (one per song) are freed individually
 * — glibc's tcache/fastbins and the interleaving of struct/string/tag
 * allocations prevent coalescing and make malloc_trim() powerless.
 * With SongArena, bulk song loading uses a handful of mmap'd blocks
 * that are freed in their entirety via a single munmap call.
 */
class SongArena {
public:
	/** Size of each mmap'd block. */
	static constexpr size_t BLOCK_SIZE = 1024 * 1024 * 2; // 2 MB

private:
	struct BlockHeader {
		/** Number of live (allocated + not-yet-freed) songs
		    in this block. */
		std::atomic<unsigned> live_count{0};

		/** Current bump-allocation pointer (starts right
		    after this header). */
		char *bump;

		/** End of the block (one-past-last addressable
		    byte). */
		char *end;
	};

	struct Block {
		BlockHeader *header;
		size_t map_size;
	};

	std::vector<Block> blocks_;

	/** Total number of live songs across all blocks. */
	std::atomic<unsigned> total_live_{0};

public:
	SongArena() noexcept = default;

	~SongArena() noexcept;

	SongArena(const SongArena &) = delete;
	SongArena &operator=(const SongArena &) = delete;

	unsigned GetTotalLive() const noexcept {
		return total_live_.load(std::memory_order_relaxed);
	}

	/**
	 * Allocate \a size bytes from the arena.  Returns nullptr
	 * on failure (mmap failure or out of address space).
	 */
	[[nodiscard]]
	void *Allocate(size_t size) noexcept;

	/**
	 * Release a pointer previously returned by Allocate().
	 * If the containing block becomes empty, it is munmap'd.
	 * Does nothing if \a ptr is nullptr.
	 */
	void Free(void *ptr) noexcept;

	/**
	 * Check if \a ptr was allocated by this arena.
	 */
	[[nodiscard]]
	bool Owns(const void *ptr) const noexcept;

	/**
	 * Allocate space and construct a DetachedSong inside it,
	 * copying metadata from \a source.  URI/real_URI strings
	 * are stored inline in the allocated memory.
	 *
	 * The returned DetachedSong has owns_uri=false; it must
	 * be freed via Destroy(), not via the regular delete
	 * operator.
	 */
	[[nodiscard]]
	DetachedSong *Construct(const DetachedSong &source) noexcept;

	/**
	 * Destroy a DetachedSong previously returned by Construct()
	 * and release its arena slot.
	 */
	void Destroy(DetachedSong *song) noexcept;

private:
	[[nodiscard]]
	Block *AddBlock() noexcept;

	[[nodiscard]]
	Block *FindBlock(const void *ptr) noexcept;

	[[nodiscard]]
	const Block *FindBlock(const void *ptr) const noexcept;
};

#endif

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_SONG_ARENA_HXX
#define MPD_SONG_ARENA_HXX

#include "DetachedSong.hxx"

#include <atomic>
#include <cstddef>
#include <vector>

class DetachedSong;

/**
 * A memory arena that allocates #DetachedSong objects in fixed-size
 * slots inside mmap'd blocks.  When all slots in a block are freed,
 * the block is unmapped and its memory is returned to the OS
 * immediately (munmap).
 *
 * This avoids the problem where thousands of small heap allocations
 * (one per song) fragment the glibc heap and prevent malloc_trim()
 * from returning memory.  Instead, entire blocks of 500+ songs are
 * freed atomically via a single munmap call.
 *
 * \section Layout
 *
 * Each block is BLOCK_SIZE bytes.  The first bytes contain a
 * BlockHeader, followed by \c capacity fixed-size slots.
 * Each slot is SLOT_SIZE bytes and can hold one DetachedSong
 * with inline URI/real_URI strings stored after the struct.
 *
 * String data that does not fit in the slot is allocated via
 * strdup (regular heap); such songs still benefit from the
 * struct being in the arena, but their string memory is not
 * returned on block-level munmap.
 */
class SongArena {
public:
	/** Size of each mmap'd block. */
	static constexpr size_t BLOCK_SIZE = 1024 * 1024 * 2; // 2 MB

	/** Fixed size of each slot (big enough for a DetachedSong
	    plus typical URI/real_URI strings). */
	static constexpr size_t SLOT_SIZE = 512;

	/** Reserve this many bytes after the DetachedSong struct
	    within each slot for inline URI/real_URI data. */
	static constexpr size_t INLINE_SPACE =
		SLOT_SIZE - sizeof(DetachedSong);

private:
	struct BlockHeader {
		/** Number of live (occupied) slots in this block. */
		std::atomic<unsigned> live_count{0};
	};

	struct alignas(64) Block {
		BlockHeader *header;
		size_t capacity;
		unsigned next_slot; /**< next slot index (bump allocator) */
		size_t map_size;    /**< total mmap size */

		[[nodiscard]]
		void *GetSlot(unsigned idx) const noexcept {
			return (char *)header + sizeof(BlockHeader)
				+ idx * SLOT_SIZE;
		}

		[[nodiscard]]
		unsigned SlotIndex(const void *ptr) const noexcept {
			const auto *base = (const char *)header
				+ sizeof(BlockHeader);
			ptrdiff_t offset = (const char *)ptr - base;
			if (offset < 0 || offset % (ptrdiff_t)SLOT_SIZE != 0)
				return (unsigned)-1;
			unsigned idx = (unsigned)(offset / SLOT_SIZE);
			return idx < capacity ? idx : (unsigned)-1;
		}
	};

	std::vector<Block> blocks_;

	/** Total number of live songs across all blocks (debug/stat). */
	std::atomic<unsigned> total_live_{0};

public:
	SongArena() noexcept = default;

	~SongArena() noexcept;

	SongArena(const SongArena &) = delete;
	SongArena &operator=(const SongArena &) = delete;

	/** Number of live songs across all blocks. */
	unsigned GetTotalLive() const noexcept {
		return total_live_.load(std::memory_order_relaxed);
	}

	/**
	 * Allocate a slot.  Returns a pointer to SLOT_SIZE bytes
	 * of zeroed memory, or nullptr on failure.
	 */
	[[nodiscard]]
	void *Allocate() noexcept;

	/**
	 * Release a slot previously obtained from Allocate().
	 * If the containing block becomes empty, it is munmap'd.
	 * Does nothing if @a ptr is nullptr.
	 */
	void Free(void *ptr) noexcept;

	/**
	 * Check if @a ptr was allocated by this arena
	 * (i.e. falls within any managed block).
	 */
	[[nodiscard]]
	bool Owns(const void *ptr) const noexcept;

	/**
	 * Allocate a slot and construct a DetachedSong inside it,
	 * copying metadata from @a source.  URI/real_URI strings
	 * are stored inline in the arena slot whenever they fit;
	 * otherwise they are strdup'd onto the regular heap and
	 * the DetachedSong owns them.
	 *
	 * The returned DetachedSong must be freed via Destroy(),
	 * not via the regular delete operator.
	 */
	[[nodiscard]]
	DetachedSong *Construct(const DetachedSong &source) noexcept;

	/**
	 * Destroy a DetachedSong previously returned by Construct()
	 * and release its arena slot.
	 */
	void Destroy(DetachedSong *song) noexcept;

private:
	/**
	 * Add a new block (mmap).  Returns pointer to the new Block
	 * or nullptr on failure.
	 */
	[[nodiscard]]
	Block *AddBlock() noexcept;

	/**
	 * Find the block that contains @a ptr.
	 */
	[[nodiscard]]
	Block *FindBlock(const void *ptr) noexcept;

	[[nodiscard]]
	const Block *FindBlock(const void *ptr) const noexcept;
};

#endif

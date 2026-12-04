// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_TAG_ARENA_HXX
#define MPD_TAG_ARENA_HXX

#include <cstddef>
#include <cstdlib>
#include <exception>
#include <new>

/**
 * A simple bump-pointer arena allocator for #TagPoolItem objects.
 *
 * Allocates large blocks (1 MB) and serves allocations from them,
 * eliminating the per-allocation overhead and fragmentation of
 * individual malloc() calls.  Memory is freed only when the arena
 * is destroyed (at process exit), which matches the access pattern
 * of the tag pool: items are inserted during startup and persist
 * for the lifetime of the process.
 */
class TagPoolArena {
	static constexpr std::size_t BLOCK_SIZE = 1024 * 1024;
	static constexpr std::size_t DATA_OFFSET = sizeof(void *);

	struct Block {
		Block *next;
	};

	Block *head = nullptr;

	/** Current allocation position within the current block. */
	std::byte *current_ptr = nullptr;

	/** End of the current block. */
	std::byte *current_end = nullptr;

public:
	TagPoolArena() noexcept = default;

	TagPoolArena(const TagPoolArena &) = delete;
	TagPoolArena &operator=(const TagPoolArena &) = delete;

	~TagPoolArena() noexcept {
		while (head != nullptr) {
			Block *next = head->next;
			std::free(head);
			head = next;
		}
	}

	/**
	 * Allocate memory from the arena.  The returned memory is
	 * suitably aligned for any object and remains valid until
	 * the arena is destroyed.
	 */
	[[gnu::malloc]] [[gnu::returns_nonnull]]
	void *Allocate(std::size_t size) noexcept {
		/* round up to maximum alignment */
		static constexpr std::size_t ALIGNMENT =
			alignof(std::max_align_t);
		size = (size + ALIGNMENT - 1) & ~(ALIGNMENT - 1);

		if (current_ptr + size > current_end) [[unlikely]] {
			auto *mem = static_cast<Block *>(
				std::malloc(BLOCK_SIZE));
			if (mem == nullptr)
				std::terminate();

			mem->next = head;
			head = mem;
			current_ptr = reinterpret_cast<std::byte *>(mem) +
				DATA_OFFSET;
			current_end = reinterpret_cast<std::byte *>(mem) +
				BLOCK_SIZE;
		}

		void *ptr = current_ptr;
		current_ptr += size;
		return ptr;
	}
};

#endif

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_URI_POOL_HXX
#define MPD_URI_POOL_HXX

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

/**
 * Interns URIs, handing out #std::string_view instances which stay
 * valid until #Clear() is called.
 *
 * The strings are copied into one contiguous arena which is committed
 * lazily from a large reserved (but untouched) virtual range, so that
 * a 32-bit byte offset addresses any pooled string.  The hash table is
 * a flat open-addressed array of those offsets, so neither a string nor
 * a lookup entry needs a heap allocation of its own.  This keeps the
 * pool to a handful of mappings, which is what makes #Clear() able to
 * return all of its memory at once, and keeps its pages from being
 * interleaved with (and thus pinned by) unrelated heap allocations.
 *
 * URIs are not released individually: the pool only grows until
 * #Clear() drops everything.  Intended for single-threaded use.
 */
class UriPool {
	/** The virtual address space reserved for the arena; commits
	    beyond this are refused.  Reserved as \c PROT_NONE, so it
	    costs address space only, no memory. */
	static constexpr size_t RESERVE = 256u * 1024 * 1024;

	/** Granularity of committing arena memory. */
	static constexpr size_t CHUNK = 256u * 1024;

	/** Hash table slot value meaning "empty". */
	static constexpr uint32_t EMPTY = 0;

	/** Start of the reserved range; null until the first string is
	    pooled. */
	char *base = nullptr;

	/** Bytes mapped at #base. */
	size_t committed = 0;

	/** Bump offset of the next string within the committed range. */
	uint32_t offset = 0;

	/**
	 * Open-addressed hash table of arena offsets, each stored plus
	 * one so that #EMPTY means "free slot".  The size is a power of
	 * two.
	 */
	std::vector<uint32_t> table;

	unsigned count = 0;

	/** Sum of the lengths of all pooled strings. */
	size_t bytes = 0;

	void Reserve() noexcept;

	/** Map enough memory so that offsets below @a end are writable. */
	bool Commit(uint32_t end) noexcept;

	/** Replace the hash table with one twice as big and re-insert all
	    offsets. */
	void Grow();

	[[gnu::pure]]
	const char *At(uint32_t slot_value) const noexcept {
		return base + slot_value - 1;
	}

public:
	UriPool() noexcept = default;
	~UriPool() noexcept;

	UriPool(const UriPool &) = delete;
	UriPool &operator=(const UriPool &) = delete;

	/**
	 * Copy @a uri into the pool and return a view of the pooled
	 * copy, or of the copy which is already in the pool.
	 *
	 * Returns an empty view if @a uri is empty or if the pool is
	 * exhausted (which requires more URIs than fit in #RESERVE).
	 */
	[[nodiscard]]
	std::string_view Intern(std::string_view uri) noexcept;

	/**
	 * Release all strings and the hash table.  Every view handed out
	 * so far becomes invalid, so the caller must make sure that
	 * nothing refers to them any more, i.e. that the queue which uses
	 * this pool is empty.
	 */
	void Clear() noexcept;

	/** The number of distinct pooled URIs. */
	[[gnu::pure]]
	size_t size() const noexcept {
		return count;
	}

	/** The total length of the pooled strings, excluding their
	    terminating zero bytes. */
	[[gnu::pure]]
	size_t total_bytes() const noexcept {
		return bytes;
	}
};

#endif

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_TAG_ITEMS_HXX
#define MPD_TAG_ITEMS_HXX

#include "Item.hxx"
#include "Pool.hxx"

#include <atomic>
#include <cstddef>
#include <cstdlib>

/**
 * A reference-counted array of #TagItem pointers.
 *
 * Multiple #Tag objects can share the same #TagItems instance,
 * avoiding redundant allocations and tag_pool refcount operations
 * when copying tags.
 */
struct TagItems {
	/**
	 * Reference counter.  When it reaches zero, the array and
	 * all referenced #TagPoolItem instances are freed.
	 */
	std::atomic<unsigned> refcount;

	/** Number of items in the flexible array below. */
	unsigned num_items;

	/** The actual tag item pointers (flexible array member). */
	TagItem *items[];

	TagItems() = delete;
	TagItems(const TagItems &) = delete;
	TagItems &operator=(const TagItems &) = delete;

	static TagItems *Create(unsigned n) noexcept {
		auto *p = (TagItems *)std::malloc(sizeof(TagItems) +
						   n * sizeof(TagItem *));
		p->refcount.store(1, std::memory_order_relaxed);
		p->num_items = n;
		return p;
	}

	void Ref() noexcept {
		refcount.fetch_add(1, std::memory_order_relaxed);
	}

	void Unref() noexcept {
		if (refcount.fetch_sub(1, std::memory_order_acq_rel) == 1) {
			const unsigned n = num_items;
			{
				const std::lock_guard protect{tag_pool_lock};
				for (unsigned i = 0; i < n; ++i)
					tag_pool_put_item(items[i]);
			}
			std::free(this);
		}
	}
};

#endif

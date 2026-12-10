// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_QUEUE_HXX
#define MPD_QUEUE_HXX

#include "config.h"
#include "IdTable.hxx"
#include "SingleMode.hxx"
#include "ConsumeMode.hxx"
#include "song/DetachedSong.hxx"
#include "song/SongArena.hxx"
#include "util/LazyRandomEngine.hxx"
#include "util/UriPool.hxx"

#include <cassert>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

struct LightSong;
class Database;
class DetachedSong;
class Storage;

/**
 * A queue of songs.  This is the backend of the playlist: it contains
 * an ordered list of songs.
 *
 * Songs can be addressed in three possible ways:
 *
 * - the position in the queue
 * - the unique id (which stays the same, regardless of moves)
 * - the order number (which only differs from "position" in random mode)
 */
struct Queue {
	/**
	 * reserve max_length * HASH_MULT elements in the id
	 * number space
	 */
	static constexpr unsigned HASH_MULT = 4;

	/**
	 * One element of the queue: basically a song plus some queue specific
	 * information attached.
	 */
	struct Item {
		/**
		 * The song metadata, or nullptr if not yet loaded
		 * (lazy mode).  When nullptr, #uri contains the
		 * song's URI and Get() will load on demand.
		 *
		 * Marked mutable so that Get() can load on demand
		 * even on const Queue references.
		 */
		mutable DetachedSong *song = nullptr;

		/**
		 * The URI of the song.  Always set, even in
		 * non-lazy mode (mirrors DetachedSong::GetURI()).
		 * Used for lazy loading and for fast URI checks
		 * without loading the full song.
		 *
		 * Points into a #UriPool for stable storage.
		 */
		std::string_view uri;

		/** the unique id of this item in the queue */
		unsigned id;

		/** when was this item last changed? */
		uint32_t version;

		/**
		 * The priority of this item, between 0 and 255.  High
		 * priority value means that this song gets played first in
		 * "random" mode.
		 */
		uint8_t priority;

		Item() noexcept = default;
		Item(const Item &) = delete;
		Item &operator=(const Item &) = delete;

		Item(Item &&other) noexcept
			:song(std::exchange(other.song, nullptr)),
			 uri(other.uri),
			 id(other.id),
			 version(other.version),
			 priority(other.priority) {}

		Item &operator=(Item &&other) noexcept; // defined in Queue.cxx

		~Item() noexcept; // defined in Queue.cxx
	};

	/** configured maximum length of the queue */
	const unsigned max_length;

	/** number of songs in the queue */
	unsigned length = 0;

	/** the current version number */
	uint32_t version = 1;

	/** all songs in "position" order */
	std::vector<Item> items;

	/** map order numbers to positions */
	std::vector<unsigned> order;

	/** map song ids to positions */
	IdTable id_table;

	/** repeat playback when the end of the queue has been
	    reached? */
	bool repeat = false;

	/** play only current song. */
	SingleMode single = SingleMode::OFF;

	/** remove each played files. */
	ConsumeMode consume = ConsumeMode::OFF;

	/** play back songs in random order? */
	bool random = false;

	/** Last loaded playlist */
	std::string last_loaded_playlist;

	/** random number generator for shuffle and random mode */
	LazyRandomEngine rand;

	/**
	 * If true, the queue stores only URIs and loads full
	 * metadata on demand via #lazy_db and #lazy_storage.
	 */
	bool lazy = false;

	/**
	 * Optional pool for interning URI strings.  When set,
	 * Append() stores only a #string_view into this pool
	 * instead of duplicating the URI string.
	 */
	UriPool *uri_pool = nullptr;

	/**
	 * When lazy loading is active, maximum number of songs
	 * *before* the current playing position (the tail) that
	 * may hold a loaded DetachedSong at any time.
	 * 0 means unlimited.
	 *
	 * Current and queued songs are always protected from
	 * eviction regardless of these limits.
	 *
	 * This is a soft limit enforced by EvictExcess(),
	 * not during LoadLazy(), to avoid slowing down
	 * bulk playlist queries.
	 */
	unsigned max_loaded_tail = 0;

	/**
	 * When lazy loading is active, maximum number of songs
	 * *after* the current playing position (the lookahead)
	 * that may hold a loaded DetachedSong at any time.
	 * 0 means unlimited.
	 *
	 * Current and queued songs are always protected from
	 * eviction regardless of these limits.
	 *
	 * This is a soft limit enforced by EvictExcess(),
	 * not during LoadLazy(), to avoid slowing down
	 * bulk playlist queries.
	 */
	unsigned max_loaded_lookahead = 0;

	/**
	 * Arena for allocating DetachedSong objects in mmap'd blocks.
	 * When lazy loading is active, all song allocations use this
	 * arena instead of operator new, allowing bulk munmap when
	 * blocks become empty.
	 *
	 * Marked mutable because lazy loading happens in the const
	 * method Get().
	 */
	mutable SongArena arena;

#ifdef ENABLE_DATABASE
	/**
	 * Database and storage used for lazy loading of songs.
	 * Set via SetLazyLoader().
	 */
	const Database *lazy_db = nullptr;
	Storage *lazy_storage = nullptr;
#endif

	explicit Queue(unsigned max_length) noexcept;
	~Queue() noexcept;

	Queue(const Queue &) = delete;
	Queue &operator=(const Queue &) = delete;

	/**
	 * Enable URI string interning.  When set, Append() stores
	 * a #string_view into the pool instead of duplicating the
	 * URI string.  The pool must outlive this queue.
	 *
	 * Deliberately outside #ifdef ENABLE_DATABASE: UriPool and the
	 * #uri_pool member do not touch the database, and Partition owns
	 * its pool unconditionally (src/Partition.hxx), so both call sites
	 * in src/Partition.cxx are unconditional too.
	 */
	void SetUriPool(UriPool &pool) noexcept {
		uri_pool = &pool;
	}

#ifdef ENABLE_DATABASE
	/**
	 * Enable lazy loading mode.  In this mode, songs are not
	 * fully loaded into memory; the queue stores only URIs
	 * and loads DetachedSong on demand via Get().
	 *
	 * @param _max_loaded_tail maximum number of tail (before
	 * current) songs to keep loaded; 0 = unlimited.
	 * @param _max_loaded_lookahead maximum number of
	 * lookahead (after current) songs to keep loaded;
	 * 0 = unlimited.  These are soft limits enforced by
	 * EvictExcess(), not during Get(), to avoid slowing
	 * down bulk playlist queries.
	 */
	void SetLazyLoader(const Database &db, Storage &storage,
			   unsigned _max_loaded_tail = 0,
			   unsigned _max_loaded_lookahead = 0) noexcept {
		lazy = true;
		max_loaded_tail = _max_loaded_tail;
		max_loaded_lookahead = _max_loaded_lookahead;
		lazy_db = &db;
		lazy_storage = &storage;
	}
#endif

	unsigned GetLength() const noexcept {
		assert(length <= max_length);

		return length;
	}

	/**
	 * Determine if the queue is empty, i.e. there are no songs.
	 */
	bool IsEmpty() const noexcept {
		return length == 0;
	}

	/**
	 * Determine if the maximum number of songs has been reached.
	 */
	bool IsFull() const noexcept {
		assert(length <= max_length);

		return length >= max_length;
	}

	/**
	 * Is lazy loading active?  When true, items initially store
	 * only URIs and load DetachedSong on demand via Get().
	 */
	bool IsLazy() const noexcept {
		return lazy;
	}

	/**
	 * Has the song at the given position already been loaded?
	 * In lazy mode, a return value of false means only the URI
	 * is available; loading via Get() would trigger a database
	 * access.
	 */
	bool IsLoaded(unsigned position) const noexcept {
		assert(position < length);

		return items[position].song != nullptr;
	}

	/**
	 * Returns the URI of the song at the specified position
	 * without loading the full DetachedSong.  Works in both
	 * lazy and non-lazy modes (the URI is always set).
	 */
	std::string_view GetItemURI(unsigned position) const noexcept {
		assert(position < length);

		return items[position].uri;
	}

	/**
	 * Is that a valid position number?
	 */
	bool IsValidPosition(unsigned position) const noexcept {
		return position < length;
	}

	/**
	 * Is that a valid order number?
	 */
	bool IsValidOrder(unsigned _order) const noexcept {
		return _order < length;
	}

	int IdToPosition(unsigned id) const noexcept {
		return id_table.IdToPosition(id);
	}

	int PositionToId(unsigned position) const noexcept {
		assert(position < length);

		return items[position].id;
	}

	[[gnu::pure]]
	unsigned OrderToPosition(unsigned _order) const noexcept {
		assert(_order < length);

		return order[_order];
	}

	[[gnu::pure]]
	unsigned PositionToOrder(unsigned position) const noexcept {
		assert(position < length);

		for (unsigned i = 0;; ++i) {
			assert(i < length);

			if (order[i] == position)
				return i;
		}
	}

	[[gnu::pure]]
	uint8_t GetPriorityAtPosition(unsigned position) const noexcept {
		assert(position < length);

		return items[position].priority;
	}

	const Item &GetOrderItem(unsigned i) const noexcept {
		assert(IsValidOrder(i));

		return items[OrderToPosition(i)];
	}

	uint8_t GetOrderPriority(unsigned i) const noexcept {
		return GetOrderItem(i).priority;
	}

	/**
	 * Returns the song at the specified position.
	 */
	DetachedSong &Get(unsigned position) const noexcept {
		assert(position < length);

#ifdef ENABLE_DATABASE
		LoadLazy(position);
		if (items[position].song == nullptr) [[unlikely]] {
			/* lazy loading failed — create a minimal
			   placeholder so callers don't crash on
			   nullptr dereference */
			auto &item = items[position];
			void *slot = arena.Allocate(sizeof(DetachedSong));
			if (slot) [[likely]] {
				auto *song = ::new (slot) DetachedSong();
				/* the pooled URI is NUL-terminated */
				song->SetUriFromArena(
					arena, item.uri.data(), nullptr);
				item.song = song;
			} else {
				/* fallback if arena allocation fails */
				item.song =
					new DetachedSong(item.uri);
			}
		}
#endif
		return *items[position].song;
	}

	/**
	 * Like Get(), but return a #LightSong instance.
	 */
	LightSong GetLight(unsigned position) const noexcept;

	/**
	 * Returns the song at the specified order number.
	 */
	DetachedSong &GetOrder(unsigned _order) const noexcept {
		return Get(OrderToPosition(_order));
	}

	/**
	 * Is the song at the specified position newer than the specified
	 * version?
	 */
	bool IsNewerAtPosition(unsigned position,
			       uint32_t _version) const noexcept {
		assert(position < length);

		return _version > version ||
			items[position].version >= _version ||
			items[position].version == 0;
	}

	/**
	 * Returns the order number following the specified one.  This takes
	 * end of queue and "repeat" mode into account.
	 *
	 * @return the next order number, or -1 to stop playback
	 */
	[[gnu::pure]]
	int GetNextOrder(unsigned order) const noexcept;

	/**
	 * Increments the queue's version number.  This handles integer
	 * overflow well.
	 */
	void IncrementVersion() noexcept;

	/**
	 * Marks the specified song as "modified".  Call
	 * IncrementVersion() after all modifications have been made.
	 * number.
	 */
	void ModifyAtPosition(unsigned position) noexcept {
		assert(position < length);

		items[position].version = version;
	}

	/**
	 * Marks the specified song as "modified".  Call
	 * IncrementVersion() after all modifications have been made.
	 * number.
	 */
	void ModifyAtOrder(unsigned order) noexcept;

	/**
	 * Appends a song to the queue and returns its position.  Prior to
	 * that, the caller must check if the queue is already full.
	 *
	 * If a song is not in the database (determined by
	 * Song::IsInDatabase()), it is freed when removed from the
	 * queue.
	 *
	 * @param priority the priority of this new queue item
	 */
	unsigned Append(DetachedSong &&song, uint8_t priority) noexcept;

	/**
	 * Swaps two songs, addressed by their position.
	 */
	void SwapPositions(unsigned position1, unsigned position2) noexcept;

	/**
	 * Swaps two songs, addressed by their order number.
	 */
	void SwapOrders(unsigned order1, unsigned order2) noexcept {
		std::swap(order[order1], order[order2]);
	}

	/**
	 * Moves a song to a new position in the "order" list.
	 *
	 * @return to_order
	 */
	unsigned MoveOrder(unsigned from_order, unsigned to_order) noexcept;

	/**
	 * Moves a song to a new position in the "order" list before
	 * the given one.
	 *
	 * @return the new order number of the given "from" song
	 */
	unsigned MoveOrderBefore(unsigned from_order,
				 unsigned to_order) noexcept;

	/**
	 * Moves a song to a new position in the "order" list after
	 * the given one.
	 *
	 * @return the new order number of the given "from" song
	 */
	unsigned MoveOrderAfter(unsigned from_order,
				unsigned to_order) noexcept;

	/**
	 * Moves a song to a new position.
	 */
	void MovePostion(unsigned from, unsigned to) noexcept;

	/**
	 * Moves a range of songs to a new position.
	 */
	void MoveRange(unsigned start, unsigned end, unsigned to) noexcept;

	/**
	 * Removes a song from the playlist.
	 */
	void DeletePosition(unsigned position) noexcept;

	/**
	 * Removes all songs from the playlist.
	 */
	void Clear() noexcept;

	/**
	 * Evict loaded songs in excess of #max_loaded_tail and
	 * #max_loaded_lookahead.
	 *
	 * Tail zone: positions 0 up to (but not including) the
	 * current playing position.  Songs in excess of
	 * #max_loaded_tail are evicted from the front, keeping
	 * the most recent tail songs loaded.
	 *
	 * Lookahead zone: positions after the current playing
	 * position.  Songs in excess of #max_loaded_lookahead
	 * are evicted from the far end (deepest lookahead first).
	 *
	 * Does nothing if both limits are 0 (unlimited).
	 *
	 * Positions listed in @a protect will not be evicted
	 * even if they are loaded (e.g. the currently playing
	 * song and the queued song).
	 *
	 * This is intended to be called after a bulk client
	 * request (e.g. playlistinfo) has finished sending
	 * its response, to avoid slowing down the request
	 * with per-item evictions.
	 */
	void EvictExcess(std::span<const unsigned> protect = {}) noexcept;

	/**
	 * Initializes the "order" array, and restores "normal" order.
	 */
	void RestoreOrder() noexcept {
		order.resize(length);
		for (unsigned i = 0; i < length; ++i)
			order[i] = i;
	}

	/**
	 * Shuffle the order of items in the specified range, ignoring
	 * their priorities.
	 */
	void ShuffleOrderRange(unsigned start, unsigned end) noexcept;

	/**
	 * Shuffle the order of items in the specified range, taking their
	 * priorities into account.
	 */
	void ShuffleOrderRangeWithPriority(unsigned start,
					   unsigned end) noexcept;

	/**
	 * Shuffles the virtual order of songs, but does not move them
	 * physically.  This is used in random mode.
	 *
	 * @param avoid_position the queue position whose entry must not
	 * be first if another entry has the same priority
	 */
	void ShuffleOrder(std::optional<unsigned> avoid_position =
			  std::nullopt) noexcept;

	void ShuffleOrderFirst(unsigned start, unsigned end) noexcept;

	/**
	 * Shuffles the virtual order of the last song in the
	 * specified (order) range; only songs which match this song's
	 * priority are considered.  This is used in random mode after
	 * a song has been appended by Append().
	 */
	void ShuffleOrderLastWithPriority(unsigned start, unsigned end) noexcept;

	/**
	 * Shuffles a (position) range in the queue.  The songs are physically
	 * shuffled, not by using the "order" mapping.
	 */
	void ShuffleRange(unsigned start, unsigned end) noexcept;

	bool SetPriority(unsigned position, uint8_t priority, int after_order,
			 bool reorder=true) noexcept;

	bool SetPriorityRange(unsigned start_position, unsigned end_position,
			      uint8_t priority, int after_order) noexcept;

private:
	void MoveItemTo(unsigned from, unsigned to) noexcept {
		unsigned from_id = items[from].id;

		items[to] = std::move(items[from]);
		items[to].version = version;
		id_table.Move(from_id, to);
	}

#ifdef ENABLE_DATABASE
	/**
	 * Lazy-load the song at the given position if it hasn't
	 * been loaded yet.  Has no effect in non-lazy mode.
	 */
	void LoadLazy(unsigned position) const noexcept;
#endif

	/**
	 * Find the first item that has this specified priority or
	 * higher.
	 */
	[[gnu::pure]]
	unsigned FindPriorityOrder(unsigned start_order, uint8_t priority,
				   unsigned exclude_order) const noexcept;

	[[gnu::pure]]
	unsigned CountSamePriority(unsigned start_order,
				   uint8_t priority) const noexcept;
};

#endif

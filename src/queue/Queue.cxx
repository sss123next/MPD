// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "Queue.hxx"
#include "song/DetachedSong.hxx"
#include "song/LightSong.hxx"
#include "db/DatabaseSong.hxx" // for DatabaseDetachSong (lazy loading)
#include "Log.hxx"
#include "util/Domain.hxx"

#include <algorithm>

#ifdef __linux__
#include <malloc.h>
#endif

static constexpr Domain queue_domain("queue");

Queue::Item::~Item() noexcept
{
	DetachedSong::Destroy(song);
}

Queue::Item &
Queue::Item::operator=(Item &&other) noexcept
{
	DetachedSong::Destroy(song);
	song = std::exchange(other.song, nullptr);
	uri = other.uri;
	id = other.id;
	version = other.version;
	priority = other.priority;
	return *this;
}

Queue::Queue(unsigned _max_length) noexcept
	:max_length(_max_length),
	 id_table(max_length * HASH_MULT)
{
}

Queue::~Queue() noexcept
{
	Clear();
}

#ifdef ENABLE_DATABASE

void
Queue::LoadLazy(unsigned position) const noexcept
{
	assert(position < length);

	auto &item = items[position];
	if (item.song != nullptr) [[likely]]
		return;

	assert(lazy);
	assert(lazy_db != nullptr);

	/* construct via arena (strings stored inline) */
	try {
		auto temp = DatabaseDetachSong(
			*lazy_db, lazy_storage,
			items[position].uri);
		item.song = arena.Construct(temp);
	} catch (...) {
		FmtWarning(queue_domain,
			   "Failed to lazy-load {:?}",
			   items[position].uri);
	}
}

#endif

/* EvictExcess() is deliberately outside #ifdef ENABLE_DATABASE above: it
 * reads max_loaded_tail/max_loaded_lookahead and DetachedSong::Destroy()
 * only, no database or storage, while its declaration (src/queue/Queue.hxx)
 * and both call sites (src/Partition.cxx) are unconditional.  Without a
 * lazy loader both limits stay 0 and the function returns on its first line.
 */
void
Queue::EvictExcess(std::span<const unsigned> protect) noexcept
{
	if (max_loaded_tail == 0 && max_loaded_lookahead == 0)
		return;

	/* The first protected position (if any) marks the boundary
	   between the tail zone (already played) and the lookahead
	   zone (upcoming).  If there is no current position (protect
	   is empty), the whole queue is lookahead. */
	const unsigned boundary = protect.empty()
		? length
		: protect.front();

	/* ---- tail zone: positions before current, evict from front ---- */
	if (max_loaded_tail > 0 && boundary > 0) {
		unsigned tail_loaded = 0;
		for (unsigned i = 0; i < boundary; ++i)
			if (items[i].song != nullptr)
				++tail_loaded;

		if (tail_loaded > max_loaded_tail) [[unlikely]] {
			unsigned excess = tail_loaded - max_loaded_tail;
			for (unsigned i = 0; i < boundary && excess > 0; ++i) {
				if (items[i].song == nullptr)
					continue;

				/* skip protected positions */
				bool is_protected = false;
				for (auto p : protect) {
					if (p == i) {
						is_protected = true;
						break;
					}
				}
				if (is_protected)
					continue;

				DetachedSong::Destroy(items[i].song);
				items[i].song = nullptr;
				--excess;
			}
		}
	}

	/* ---- lookahead zone: positions from current onward,
	   evict from far end (deepest lookahead first) ---- */
	if (max_loaded_lookahead > 0 && boundary < length) {
		unsigned lookahead_loaded = 0;
		for (unsigned i = boundary; i < length; ++i)
			if (items[i].song != nullptr)
				++lookahead_loaded;

		if (lookahead_loaded > max_loaded_lookahead) [[unlikely]] {
			unsigned excess = lookahead_loaded - max_loaded_lookahead;
			/* walk backwards so freed blocks sit at top of heap */
			for (unsigned i = length; i > boundary && excess > 0; ) {
				--i;
				if (items[i].song == nullptr)
					continue;

				bool is_protected = false;
				for (auto p : protect) {
					if (p == i) {
						is_protected = true;
						break;
					}
				}
				if (is_protected)
					continue;

				DetachedSong::Destroy(items[i].song);
				items[i].song = nullptr;
				--excess;
			}
		}
	}
}

LightSong
Queue::GetLight(unsigned position) const noexcept
{
	assert(position < length);

	LightSong song{Get(position)};
	song.priority = GetPriorityAtPosition(position);
	return song;
}

int
Queue::GetNextOrder(unsigned _order) const noexcept
{
	assert(_order < length);

	if (single != SingleMode::OFF && repeat && consume == ConsumeMode::OFF )
		return _order;
	else if (_order + 1 < length)
		return _order + 1;
	else if (repeat && (_order > 0 || consume == ConsumeMode::OFF))
		/* restart at first song */
		return 0;
	else
		/* end of queue */
		return -1;
}

void
Queue::IncrementVersion() noexcept
{
	static unsigned long max = ((uint32_t) 1 << 31) - 1;

	version++;

	if (version >= max) {
		for (unsigned i = 0; i < length; i++)
			items[i].version = 0;

		version = 1;
	}
}

void
Queue::ModifyAtOrder(unsigned _order) noexcept
{
	assert(_order < length);

	unsigned position = order[_order];
	ModifyAtPosition(position);
}

unsigned
Queue::Append(DetachedSong &&song, uint8_t priority) noexcept
{
	assert(!IsFull());

	const unsigned position = length++;

	items.emplace_back();
	auto &item = items.back();
	assert(uri_pool != nullptr);
	item.uri = uri_pool->Intern(song.GetURI());
	if (!lazy || !song.IsInDatabase()) {
		/* normal mode, or non-database song: store the
		   full song.  We need the full song for remote
		   URIs and absolute paths because they can't be
		   re-loaded from database. */
		item.song = arena.Construct(song);
		if (item.song == nullptr) [[unlikely]]
			/* fallback if arena allocation fails */
			item.song = new DetachedSong(std::move(song));
	} else {
		/* lazy mode for database songs: store only the
		   URI; the song will be loaded on demand via
		   Get() */
		item.song = nullptr;
	}
	const unsigned id = id_table.Insert(position);
	item.id = id;
	item.version = version;
	item.priority = priority;

	order.push_back(position);

	return id;
}

void
Queue::SwapPositions(unsigned position1, unsigned position2) noexcept
{
	unsigned id1 = items[position1].id;
	unsigned id2 = items[position2].id;

	std::swap(items[position1], items[position2]);

	items[position1].version = version;
	items[position2].version = version;

	id_table.Move(id1, position2);
	id_table.Move(id2, position1);
}

void
Queue::MovePostion(unsigned from, unsigned to) noexcept
{
	/* take ownership of the song pointer at 'from' */
	DetachedSong *tmp_song = items[from].song;
	const std::string_view tmp_uri = items[from].uri;
	const unsigned tmp_id = items[from].id;

	/* clear the source item so it doesn't get double-freed */
	items[from].song = nullptr;

	/* move songs to one less in from->to */

	for (unsigned i = from; i < to; i++)
		MoveItemTo(i + 1, i);

	/* move songs to one more in to->from */

	for (unsigned i = from; i > to; i--)
		MoveItemTo(i - 1, i);

	/* put song at _to_ */

	id_table.Move(tmp_id, to);
	items[to].song = tmp_song;
	items[to].uri = tmp_uri;
	items[to].id = tmp_id;
	items[to].version = version;

	/* now deal with order */

	if (random) {
		for (unsigned i = 0; i < length; i++) {
			if (order[i] > from && order[i] <= to)
				order[i]--;
			else if (order[i] < from &&
				 order[i] >= to)
				order[i]++;
			else if (from == order[i])
				order[i] = to;
		}
	}
}

void
Queue::MoveRange(unsigned start, unsigned end, unsigned to) noexcept
{
	auto tmp = std::vector<Item>(end - start);

	// Move the original block [start,end-1] into tmp
	for (unsigned i = start; i < end; i++)
		tmp[i - start] = std::move(items[i]);

	// If to > start, we need to move to-start items to start, starting from end
	for (unsigned i = end; i < end + to - start; i++)
		MoveItemTo(i, start + i - end);

	// If to < start, we need to move start-to items to newend (= end + to - start), starting from to
	// This is the same as moving items from start-1 to to (decreasing), with start-1 going to end-1
	// We have to iterate in this order to avoid writing over something we haven't yet moved
	for (int i = start - 1; i >= int(to); i--)
		MoveItemTo(i, i + end - start);

	// Move the original block back in, starting at to.
	for (unsigned i = start; i< end; i++)
	{
		id_table.Move(tmp[i - start].id, to + i - start);
		items[to + i - start] = std::move(tmp[i-start]);
		items[to + i - start].version = version;
	}

	if (random) {
		// Update the positions in the queue.
		// Note that the ranges for these cases are the same as the ranges of
		// the loops above.
		for (unsigned i = 0; i < length; i++) {
			if (order[i] >= end && order[i] < to + end - start)
				order[i] -= end - start;
			else if (order[i] < start &&
				 order[i] >= to)
				order[i] += end - start;
			else if (start <= order[i] && order[i] < end)
				order[i] += to - start;
		}
	}
}

unsigned
Queue::MoveOrder(unsigned from_order, unsigned to_order) noexcept
{
	assert(from_order < length);
	assert(to_order <= length);

	const unsigned from_position = OrderToPosition(from_order);

	if (from_order < to_order) {
		for (unsigned i = from_order; i < to_order; ++i)
			order[i] = order[i + 1];
	} else {
		for (unsigned i = from_order; i > to_order; --i)
			order[i] = order[i - 1];
	}

	order[to_order] = from_position;
	return to_order;
}

unsigned
Queue::MoveOrderBefore(unsigned from_order, unsigned to_order) noexcept
{
	/* if "from_order" comes before "to_order", then the new
	   position is "to_order-1"; otherwise the "to_order" song is
	   moved one ahead */
	return MoveOrder(from_order, to_order - (from_order < to_order));
}

unsigned
Queue::MoveOrderAfter(unsigned from_order, unsigned to_order) noexcept
{
	/* if "from_order" comes after "to_order", then the new
	   position is "to_order+1"; otherwise the "to_order" song is
	   moved one back */
	return MoveOrder(from_order, to_order + (from_order > to_order));
}

void
Queue::DeletePosition(unsigned position) noexcept
{
	assert(position < length);

	DetachedSong::Destroy(items[position].song);
	items[position].song = nullptr;

	const unsigned id = PositionToId(position);
	const unsigned _order = PositionToOrder(position);

	--length;

	/* release the song id */
	id_table.Erase(id);

	/* delete song from songs array and the entry from
	   the order array; with std::vector the erasure
	   handles the shifting for us */
	items.erase(items.begin() + position);
	order.erase(order.begin() + _order);

	/* readjust values in the order array */
	for (unsigned i = 0; i < length; i++)
		if (order[i] > position)
			--order[i];
}

void
Queue::Clear() noexcept
{
	for (auto &item : items) {
		DetachedSong::Destroy(item.song);
		item.song = nullptr;

		id_table.Erase(item.id);
	}

	items.clear();
	order.clear();
	length = 0;
	last_loaded_playlist.clear();

	/* No item refers to a pooled URI any more, so the pool can be
	   released as a whole.  (URIs are never released one at a time:
	   the pool has no way to reuse the slot of an item which was
	   merely deleted from the middle of the queue.) */
	if (uri_pool != nullptr)
		uri_pool->Clear();

	/* Release vector capacity so the backing buffers
	   are freed.  Without this, the items vector
	   retains capacity for max_length entries (e.g.,
	   3.2 MB for 64000 songs) after a clear. */
	items.shrink_to_fit();
	order.shrink_to_fit();

	/* Reset the id table */
	id_table.Clear();

#ifdef __linux__
	/* After releasing all queue-related heap memory (items,
	   order, uri_pool, id_table), encourage glibc to return
	   any now-unused heap pages to the OS.  Without this,
	   freed vector backing buffers and pool memory may remain
	   resident in glibc's per-thread cache or malloc arenas,
	   inflating RSS long after the queue is cleared. */
	malloc_trim(0);
#endif
}

static void
queue_sort_order_by_priority(Queue *queue,
			     unsigned start, unsigned end) noexcept
{
	assert(queue != nullptr);
	assert(queue->random);
	assert(start <= end);
	assert(end <= queue->length);

	auto cmp = [queue](unsigned a_pos, unsigned b_pos){
		const Queue::Item &a = queue->items[a_pos];
		const Queue::Item &b = queue->items[b_pos];

		return a.priority > b.priority;
	};

	std::stable_sort(queue->order.data() + start, queue->order.data() + end, cmp);
}

void
Queue::ShuffleOrderRange(unsigned start, unsigned end) noexcept
{
	assert(random);
	assert(start <= end);
	assert(end <= length);

	rand.AutoCreate();
	std::shuffle(order.data() + start, order.data() + end, rand);
}

/**
 * Sort the "order" of items by priority, and then shuffle each
 * priority group.
 */
void
Queue::ShuffleOrderRangeWithPriority(unsigned start, unsigned end) noexcept
{
	assert(random);
	assert(start <= end);
	assert(end <= length);

	if (start == end)
		return;

	/* first group the range by priority */
	queue_sort_order_by_priority(this, start, end);

	/* now shuffle each priority group */
	unsigned group_start = start;
	uint8_t group_priority = GetOrderPriority(start);

	for (unsigned i = start + 1; i < end; ++i) {
		const uint8_t priority = GetOrderPriority(i);
		assert(priority <= group_priority);

		if (priority != group_priority) {
			/* start of a new group - shuffle the one that
			   has just ended */
			ShuffleOrderRange(group_start, i);
			group_start = i;
			group_priority = priority;
		}
	}

	/* shuffle the last group */
	ShuffleOrderRange(group_start, end);
}

void
Queue::ShuffleOrder(std::optional<unsigned> avoid_position) noexcept
{
	assert(!avoid_position || IsValidPosition(*avoid_position));

	ShuffleOrderRangeWithPriority(0, length);
	if (!avoid_position || OrderToPosition(0) != *avoid_position)
		return;

	const unsigned group_end = CountSamePriority(0, GetOrderPriority(0));
	if (group_end > 1) {
		/* Choose a different first entry from the same priority group. */
		std::uniform_int_distribution<unsigned> distribution(1, group_end - 1);
		SwapOrders(0, distribution(rand));
	}
}

void
Queue::ShuffleOrderFirst(unsigned start, unsigned end) noexcept
{
	rand.AutoCreate();

	std::uniform_int_distribution<unsigned> distribution(start, end - 1);
	SwapOrders(start, distribution(rand));
}

void
Queue::ShuffleOrderLastWithPriority(unsigned start, unsigned end) noexcept
{
	assert(end <= length);
	assert(start < end);

	/* skip all items at the start which have a higher priority,
	   because the last item shall only be shuffled within its
	   priority group */
	const auto last_priority = items[OrderToPosition(end - 1)].priority;
	while (items[OrderToPosition(start)].priority != last_priority) {
		++start;
		assert(start < end);
	}

	rand.AutoCreate();

	std::uniform_int_distribution<unsigned> distribution(start, end - 1);
	SwapOrders(end - 1, distribution(rand));
}

void
Queue::ShuffleRange(unsigned start, unsigned end) noexcept
{
	assert(start <= end);
	assert(end <= length);

	rand.AutoCreate();

	for (unsigned i = start; i < end; i++) {
		std::uniform_int_distribution<unsigned> distribution(start,
								     end - 1);
		unsigned ri = distribution(rand);
		SwapPositions(i, ri);
	}
}

unsigned
Queue::FindPriorityOrder(unsigned start_order, uint8_t priority,
			 unsigned exclude_order) const noexcept
{
	assert(random);
	assert(start_order <= length);

	for (unsigned i = start_order; i < length; ++i) {
		const unsigned position = OrderToPosition(i);
		const Item *item = &items[position];
		if (item->priority <= priority && i != exclude_order)
			return i;
	}

	return length;
}

unsigned
Queue::CountSamePriority(unsigned start_order, uint8_t priority) const noexcept
{
	assert(random);
	assert(start_order <= length);

	for (unsigned i = start_order; i < length; ++i) {
		const unsigned position = OrderToPosition(i);
		const Item *item = &items[position];
		if (item->priority != priority)
			return i - start_order;
	}

	return length - start_order;
}

bool
Queue::SetPriority(unsigned position, uint8_t priority, int after_order,
		   bool reorder) noexcept
{
	assert(position < length);

	Item *item = &items[position];
	uint8_t old_priority = item->priority;
	if (old_priority == priority)
		return false;

	item->version = version;
	item->priority = priority;

	if (!random || !reorder)
		/* don't reorder if not in random mode */
		return true;

	unsigned _order = PositionToOrder(position);
	if (after_order >= 0) {
		if (_order == (unsigned)after_order)
			/* don't reorder the current song */
			return true;

		if (_order < (unsigned)after_order) {
			/* the specified song has been played already
			   - enqueue it only if its priority has been
			   increased and is now bigger than the
			   current one's */

			const unsigned after_position =
				OrderToPosition(after_order);
			const Item *after_item =
				&items[after_position];
			if (priority <= old_priority ||
			    priority <= after_item->priority)
				/* priority hasn't become bigger */
				return true;
		}
	}

	/* move the item to the beginning of the priority group (or
	   create a new priority group) */

	const unsigned before_order =
		FindPriorityOrder(after_order + 1, priority, _order);
	const unsigned new_order = before_order > _order
		? before_order - 1
		: before_order;
	MoveOrder(_order, new_order);

	/* shuffle the song within that priority group */

	const unsigned priority_count = CountSamePriority(new_order, priority);
	assert(priority_count >= 1);
	ShuffleOrderFirst(new_order, new_order + priority_count);

	return true;
}

bool
Queue::SetPriorityRange(unsigned start_position, unsigned end_position,
			uint8_t priority, int after_order) noexcept
{
	assert(start_position <= end_position);
	assert(end_position <= length);

	bool modified = false;
	int after_position = after_order >= 0
		? (int)OrderToPosition(after_order)
		: -1;
	for (unsigned i = start_position; i < end_position; ++i) {
		after_order = after_position >= 0
			? (int)PositionToOrder(after_position)
			: -1;

		modified |= SetPriority(i, priority, after_order);
	}

	return modified;
}

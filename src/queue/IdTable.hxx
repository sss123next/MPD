// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_ID_TABLE_HXX
#define MPD_ID_TABLE_HXX

#include <cassert>
#include <vector>

/**
 * A table that maps id numbers to position numbers.
 *
 * The id space is circular with #size entries.  The backing
 * storage grows on demand and is never larger than #size.
 */
class IdTable {
	/**
	 * The total number of ids in the circular space.
	 * Determines when #next wraps around.
	 */
	const unsigned size;

	/**
	 * How many members of "data" are initialized?
	 *
	 * The initial value is 1 and not 0 because the first element
	 * of the array is never used, because 0 is not a valid song
	 * id.
	 */
	unsigned initialized = 1;

	/**
	 * An incrementing counter helping GenerateId() to generate
	 * the next id.
	 */
	unsigned next = 1;

	/**
	 * A lookup table: the index is the id number and the value is
	 * the position; -1 means this id is unassigned.
	 *
	 * Grows on demand.  Its size is always at least
	 * #initialized entries.
	 */
	std::vector<int> data;

public:
	explicit IdTable(unsigned _size) noexcept
		:size(_size) {}

	~IdTable() noexcept = default;

	IdTable(const IdTable &) = delete;
	IdTable &operator=(const IdTable &) = delete;

	int IdToPosition(unsigned id) const noexcept {
		return id > 0 && id < initialized
			? data[id]
			: -1;
	}

	unsigned GenerateId() noexcept {
		assert(next > 0);
		assert(next <= initialized);

		/* make room in the data vector for at least
		   'initialized' entries */
		if (initialized >= data.size()) [[unlikely]]
			Grow();

		while (true) {
			unsigned id = next;

			++next;
			if (next == size)
				next = 1;

			if (id == initialized) {
				/* the caller will initialize
				   data[id] */
				++initialized;
				return id;
			}

			assert(id < initialized);

			if (data[id] < 0)
				return id;
		}
	}

	unsigned Insert(unsigned position) noexcept {
		unsigned id = GenerateId();
		assert(id < data.size());
		data[id] = position;
		return id;
	}

	void Move(unsigned id, unsigned position) noexcept {
		assert(id < initialized);
		assert(id < data.size());
		assert(data[id] >= 0);

		data[id] = position;
	}

	void Erase(unsigned id) noexcept {
		assert(id < initialized);
		assert(id < data.size());
		assert(data[id] >= 0);

		data[id] = -1;
	}

	/**
	 * Reset the table to empty state, releasing all
	 * allocated memory.
	 */
	void Clear() noexcept {
		data.clear();
		initialized = 1;
		next = 1;
	}

private:
	/**
	 * Grow the data vector so it can hold at least
	 * #initialized entries.  Never exceeds #size.
	 */
	void Grow() noexcept {
		unsigned new_size = data.empty()
			? 64u
			: data.size() * 2;
		if (new_size > size)
			new_size = size;
		/* defensive: should never happen because
		   #size is always >= #initialized */
		if (new_size < initialized)
			new_size = initialized;
		data.resize(new_size, -1);
	}
};

#endif

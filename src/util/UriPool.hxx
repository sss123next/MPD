// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_URI_POOL_HXX
#define MPD_URI_POOL_HXX

#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <unordered_map>

/**
 * A pool of interned URI strings.  Provides stable #std::string_view
 * references that remain valid for the lifetime of this pool
 * (only grows, never shrinks).
 *
 * Thread-compatible: use from one thread only.
 */
class UriPool {
	/**
	 * Backing storage.  #std::deque guarantees that
	 * #push_back does not invalidate references to
	 * existing elements.
	 */
	std::deque<std::string> storage;

	/**
	 * Dedup lookup: string content → stable view into
	 * #storage.
	 */
	std::unordered_map<std::string_view,
			  std::string_view> map;

public:
	UriPool() noexcept = default;
	~UriPool() noexcept = default;

	UriPool(const UriPool &) = delete;
	UriPool &operator=(const UriPool &) = delete;

	/**
	 * Intern a URI string.  Returns a #string_view that
	 * points into the pool's stable storage.  The returned
	 * view remains valid for the lifetime of this pool.
	 */
	[[gnu::pure]]
	std::string_view Intern(std::string_view s) noexcept {
		auto it = map.find(s);
		if (it != map.end())
			return it->second;

		storage.emplace_back(s);
		auto sv = std::string_view(storage.back());
		map[sv] = sv;
		return sv;
	}

	/**
	 * Number of unique strings in the pool.
	 */
	[[gnu::pure]]
	std::size_t size() const noexcept {
		return storage.size();
	}

	/**
	 * Total bytes held by the pool (excluding per-string
	 * and container overhead).
	 */
	[[gnu::pure]]
	std::size_t total_bytes() const noexcept {
		std::size_t sum = 0;
		for (const auto &s : storage)
			sum += s.size();
		return sum;
	}
};

#endif

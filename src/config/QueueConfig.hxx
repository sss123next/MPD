// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#pragma once

struct QueueConfig {
	static constexpr unsigned DEFAULT_MAX_LENGTH = 16 * 1024;
	static constexpr unsigned MAX_MAX_LENGTH = 16 * 1024 * 1024;

	unsigned max_length = DEFAULT_MAX_LENGTH;

	/**
	 * If true, the queue stores only URIs and loads full
	 * metadata on demand from the database.  Saves ~15 MB
	 * for 65k tracks but adds latency on first access to
	 * each song's metadata.
	 */
	bool lazy_queue = false;

	/**
	 * When lazy_queue is enabled, maximum number of songs
	 * *before* the current playing position (the "tail",
	 * already played) to keep fully loaded.  0 means
	 * unlimited (keep all tail songs loaded).
	 *
	 * The current and queued songs are always protected
	 * from eviction regardless of these limits.
	 */
	unsigned max_loaded_tail = 0;

	/**
	 * When lazy_queue is enabled, maximum number of songs
	 * *after* the current playing position (the "lookahead",
	 * upcoming) to keep fully loaded.  0 means unlimited
	 * (keep all lookahead songs loaded).
	 *
	 * The current and queued songs are always protected
	 * from eviction regardless of these limits.
	 */
	unsigned max_loaded_lookahead = 0;
};

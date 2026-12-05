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
};

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "PartitionConfig.hxx"
#include "Registry.hxx"

#include <algorithm>

PartitionConfig::PartitionConfig()
	:player()
{
	queue.max_length =
		ConfigRegistry::Instance().GetPositive("max_playlist_length",
						       QueueConfig::DEFAULT_MAX_LENGTH);

	if (queue.max_length > QueueConfig::MAX_MAX_LENGTH)
		/* silently clip max_playlist_length to a resonable
		   limit to avoid out-of-memory during startup (or
		   worse, an integer overflow because the allocation
		   size is larger than SIZE_MAX) */
		queue.max_length = QueueConfig::MAX_MAX_LENGTH;

	queue.lazy_queue =
		ConfigRegistry::Instance().GetBool("lazy_queue", false);
	queue.max_loaded_songs =
		ConfigRegistry::Instance().GetUnsigned("max_loaded_songs", 0);

	/* When lazy_queue is enabled and max_loaded_songs was
	   not explicitly configured, default to a reasonable
	   limit instead of "unlimited" (0).  A queue with
	   65000 songs each holding ~550 bytes of metadata adds
	   35+ MB — evicting excess after a bulk request keeps
	   RSS under control. */
	if (queue.lazy_queue && queue.max_loaded_songs == 0) {
		static constexpr unsigned MIN_LOADED = 1024;
		queue.max_loaded_songs = std::max(MIN_LOADED,
						   queue.max_length / 16);
	}
}

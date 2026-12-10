// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "PartitionConfig.hxx"
#include "Registry.hxx"

#include <algorithm>

PartitionConfig::PartitionConfig()
	:player()
{
	const auto queue_block = ConfigRegistry::Instance().GetBlock("queue");

	if (queue_block.IsDefined()) {
		/* read from queue { } block */
		queue.max_length =
			queue_block.GetPositive("max_playlist_length",
						QueueConfig::DEFAULT_MAX_LENGTH);
		queue.lazy_queue =
			queue_block.GetBool("lazy_queue", false);
		queue.max_loaded_tail =
			queue_block.GetUnsigned("max_loaded_tail", 0);
		queue.max_loaded_lookahead =
			queue_block.GetUnsigned("max_loaded_lookahead", 0);
	} else {
		/* fallback to flat global options */
		queue.max_length =
			ConfigRegistry::Instance().GetPositive("max_playlist_length",
							       QueueConfig::DEFAULT_MAX_LENGTH);
		queue.lazy_queue =
			ConfigRegistry::Instance().GetBool("lazy_queue", false);
		queue.max_loaded_tail =
			ConfigRegistry::Instance().GetUnsigned("max_loaded_tail", 0);
		queue.max_loaded_lookahead =
			ConfigRegistry::Instance().GetUnsigned("max_loaded_lookahead", 0);
	}

	if (queue.max_length > QueueConfig::MAX_MAX_LENGTH)
		/* silently clip max_playlist_length to a resonable
		   limit to avoid out-of-memory during startup (or
		   worse, an integer overflow because the allocation
		   size is larger than SIZE_MAX) */
		queue.max_length = QueueConfig::MAX_MAX_LENGTH;

	/* When lazy_queue is enabled and neither limit was
	   explicitly configured, default to a reasonable
	   lookahead instead of "unlimited" (0), so that
	   bulk playlist requests don't blow RSS.  Tail
	   defaults to unlimited (keep played songs loaded
	   for instant back-skip). */
	if (queue.lazy_queue && queue.max_loaded_tail == 0 &&
	    queue.max_loaded_lookahead == 0) {
		static constexpr unsigned MIN_LOADED = 1024;
		queue.max_loaded_lookahead = std::max(MIN_LOADED,
						      queue.max_length / 16);
	}
}

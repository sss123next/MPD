// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "StateFileConfig.hxx"
#include "config/Registry.hxx"

#ifdef ANDROID
#include "fs/glue/StandardDirectory.hxx"
#endif

StateFileConfig::StateFileConfig()
	:path(ConfigRegistry::Instance().GetPath("state_file")),
	 interval(ConfigRegistry::Instance().GetDuration("state_file_interval",
							 std::chrono::seconds{1},
							 DEFAULT_INTERVAL)),
	 restore_paused(ConfigRegistry::Instance().GetBool("restore_paused", false))
{
#ifdef ANDROID
	if (path.IsNull()) {
		const auto cache_dir = GetAppCacheDir();
		if (cache_dir.IsNull())
			return;

		path = cache_dir / Path::FromFS("state");
	}
#endif
}

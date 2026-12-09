// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "config.h"
#include "Registry.hxx"
#include "DatabasePlugin.hxx"
#include "config/Registry.hxx"
#include "plugins/simple/SimpleDatabasePlugin.hxx"
#include "plugins/ProxyDatabasePlugin.hxx"
#include "plugins/upnp/UpnpDatabasePlugin.hxx"

#include <cstring>

constinit const DatabasePlugin *const database_plugins[] = {
	&simple_db_plugin,
#ifdef ENABLE_LIBMPDCLIENT
	&proxy_db_plugin,
#endif
#ifdef ENABLE_UPNP
	&upnp_db_plugin,
#endif
	nullptr
};

const DatabasePlugin *
GetDatabasePluginByName(const char *name) noexcept
{
	for (auto i = database_plugins; *i != nullptr; ++i)
		if (strcmp((*i)->name, name) == 0)
			return *i;

	return nullptr;
}

void
RegisterDatabasePluginParams() noexcept
{
	for (auto i = database_plugins; *i != nullptr; ++i) {
		const auto &plugin = **i;
		if (plugin.block_params != nullptr)
			ConfigRegistry::Instance().RegisterBlockParam(
				"database", plugin.name,
				plugin.block_params);
	}
}

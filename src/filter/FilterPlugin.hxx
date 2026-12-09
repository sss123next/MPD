// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/** \file
 *
 * This header declares the filter_plugin class.  It describes a
 * plugin API for objects which filter raw PCM data.
 */

#ifndef MPD_FILTER_PLUGIN_HXX
#define MPD_FILTER_PLUGIN_HXX

#include <memory>

struct ConfigBlock;
struct ConfigBlockParam;
class PreparedFilter;

struct FilterPlugin {
	const char *name;

	/**
         * Allocates and configures a filter.
	 */
	std::unique_ptr<PreparedFilter> (*init)(const ConfigBlock &block);

	/**
	 * Optional: a nullptr-terminated array of parameter
	 * descriptors for the ConfigBlock keys this plugin
	 * recognises.  Used by --example-config and param validation.
	 */
	const ConfigBlockParam *block_params = nullptr;
};

#endif

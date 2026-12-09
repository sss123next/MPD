// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "OutputPlugin.hxx"
#include "config/Registry.hxx"

#include <cassert>

std::unique_ptr<AudioOutput>
ao_plugin_init(EventLoop &event_loop,
	       const AudioOutputPlugin &plugin,
	       BlockView block)
{
	assert(plugin.init != nullptr);

	return plugin.init(event_loop, block);
}

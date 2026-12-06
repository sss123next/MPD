// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "CommandListBuilder.hxx"
#include "client/Config.hxx"

#include <cstring>

void
CommandListBuilder::Reset()
{
	list.clear();
	mode = Mode::DISABLED;
}

bool
CommandListBuilder::Add(std::string_view cmd) noexcept
{
	/* count the std::string object and its data; #list grows
	   geometrically, so its buffer is at most twice as large as
	   the items it holds — cheaper (and contiguous) compared to one
	   heap node per item */
	size += sizeof(std::string) + cmd.size() + 1;
	if (size > client_max_command_list_size)
		return false;

	list.emplace_back(cmd);
	return true;
}

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "DecoderPlugin.hxx"
#include "util/StringCompare.hxx"
#include "util/StringUtil.hxx"

#include <algorithm>
#include <cassert>

bool
DecoderPlugin::SupportsUri(const std::string_view uri) const noexcept
{
	if (protocols != nullptr) {
		const auto p = protocols();
		return std::any_of(p.begin(), p.end(), [uri](const auto &schema)
			{ return StringStartsWithIgnoreCase(uri, schema); } );
	}

	return false;
}

[[gnu::pure]]
static bool
SetContains(const auto &set, std::string_view key) noexcept
{
	/* use find() with an explicit std::string key because
	   unordered_set does not support heterogeneous lookup
	   (the hash is not transparent) */
	return set.find(std::string{key}) != set.end();
}

bool
DecoderPlugin::SupportsSuffix(std::string_view suffix) const noexcept
{
	return (suffixes != nullptr &&
		StringArrayContainsCase(suffixes, suffix)) ||
		(suffixes_function != nullptr &&
		 SetContains(suffixes_function(), suffix));
}

bool
DecoderPlugin::SupportsMimeType(std::string_view mime_type) const noexcept
{
	return mime_types != nullptr &&
		StringArrayContainsCase(mime_types, mime_type);
}

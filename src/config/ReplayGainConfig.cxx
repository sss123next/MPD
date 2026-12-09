// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "ReplayGainConfig.hxx"
#include "Registry.hxx"

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

static float
ParsePreamp(const char *s)
{
	assert(s != nullptr);

	char *endptr;
	float f = std::strtof(s, &endptr);
	if (endptr == s || *endptr != '\0')
		throw std::invalid_argument("Not a numeric value");

	if (f < -15.0f || f > 15.0f)
		throw std::invalid_argument("Number must be between -15 and 15");

	return std::pow(10.0f, f / 20.0f);
}

static float
ParsePreampOrDefault(const char *registry_name)
{
	const char *s = ConfigRegistry::Instance().GetString(registry_name);
	return s != nullptr ? ParsePreamp(s) : 1.0f;
}

ReplayGainConfig::ReplayGainConfig()
	:preamp(ParsePreampOrDefault("replaygain_preamp")),
	 missing_preamp(ParsePreampOrDefault("replaygain_missing_preamp")),
	 limit(ConfigRegistry::Instance().GetBool("replaygain_limit",
						   ReplayGainConfig::DEFAULT_LIMIT))
{
}

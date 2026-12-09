// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_CONFIG_TEMPLATES_HXX
#define MPD_CONFIG_TEMPLATES_HXX

#include "Option.hxx"

/**
 * Descriptor for a single parameter inside a config block (e.g. an
 * audio_output block).  Plugins optionally expose a nullptr-terminated
 * array of these to describe the parameters they accept.
 */
struct ConfigBlockParam {
	const char *const name;
	const ConfigType type;
	const char *const description;
	const char *const default_value; /**< nullptr if required */
};

/**
 * Descriptor for a single top-level config option (parameter or
 * block).
 */
struct ConfigTemplate {
	const char *const name;
	const ConfigType type;
	const bool repeatable;
	const bool deprecated;
	const char *const description;

	constexpr ConfigTemplate(const char *_name,
				 ConfigType _type,
				 const char *_description,
				 bool _repeatable=false,
				 bool _deprecated=false) noexcept
		:name(_name), type(_type), repeatable(_repeatable),
		 deprecated(_deprecated),
		 description(_description) {}
};

extern const ConfigTemplate config_param_templates[];
extern const ConfigTemplate config_block_templates[];

#endif

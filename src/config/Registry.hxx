// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_CONFIG_REGISTRY_HXX
#define MPD_CONFIG_REGISTRY_HXX

#include "Templates.hxx"
#include "Option.hxx"

#include <cstddef>
#include <stdio.h>

/**
 * Runtime registry of all available configuration options.
 *
 * Provides metadata (name, type, description, repeatable, deprecated)
 * for each #ConfigOption and #ConfigBlockOption, and can generate
 * a complete example configuration file.
 */
class ConfigRegistry {
public:
	ConfigRegistry() noexcept = default;

	/**
	 * Returns the singleton instance.
	 */
	static const ConfigRegistry &Instance() noexcept;

	constexpr ConfigType GetParamType(ConfigOption option) const noexcept {
		return config_param_templates[std::size_t(option)].type;
	}

	constexpr const char *GetParamName(ConfigOption option) const noexcept {
		return config_param_templates[std::size_t(option)].name;
	}

	constexpr const char *GetParamDescription(ConfigOption option) const noexcept {
		return config_param_templates[std::size_t(option)].description;
	}

	constexpr bool IsParamRepeatable(ConfigOption option) const noexcept {
		return config_param_templates[std::size_t(option)].repeatable;
	}

	constexpr bool IsParamDeprecated(ConfigOption option) const noexcept {
		return config_param_templates[std::size_t(option)].deprecated;
	}

	constexpr ConfigType GetBlockType(ConfigBlockOption option) const noexcept {
		return config_block_templates[std::size_t(option)].type;
	}

	constexpr const char *GetBlockName(ConfigBlockOption option) const noexcept {
		return config_block_templates[std::size_t(option)].name;
	}

	constexpr const char *GetBlockDescription(ConfigBlockOption option) const noexcept {
		return config_block_templates[std::size_t(option)].description;
	}

	constexpr bool IsBlockRepeatable(ConfigBlockOption option) const noexcept {
		return config_block_templates[std::size_t(option)].repeatable;
	}

	/**
	 * Number of parameter-type options (ConfigOption).
	 */
	static constexpr size_t GetParamCount() noexcept {
		return size_t(ConfigOption::MAX);
	}

	/**
	 * Number of block-type options (ConfigBlockOption).
	 */
	static constexpr size_t GetBlockCount() noexcept {
		return size_t(ConfigBlockOption::MAX);
	}

	/**
	 * Print a complete example configuration file with all
	 * available options, their types and descriptions, to the
	 * given file pointer.  All options are commented out.
	 */
	void DumpExampleConfig(FILE *fp) const noexcept;
};

#endif

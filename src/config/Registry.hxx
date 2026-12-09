// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_CONFIG_REGISTRY_HXX
#define MPD_CONFIG_REGISTRY_HXX

#include "Templates.hxx"
#include "Option.hxx"

#include <cstddef>
#include <map>
#include <span>
#include <stdio.h>
#include <string_view>
#include <vector>

/**
 * A registered parameter descriptor for a top-level option or a block
 * parameter.
 */
struct RegisteredParam {
	const char *name;
	ConfigType type;
	const char *description;
	const char *default_value; /**< nullptr if required */

	bool HasDefault() const noexcept {
		return default_value != nullptr;
	}
};

/**
 * A registered block type (e.g. "audio_output") with its list of
 * known plugin-name → params mappings.
 */
struct RegisteredBlock {
	ConfigType type;
	const char *description;
	bool repeatable;

	/**
	 * Map from plugin_name → RegisteredParam[].
	 * The top-level key "" (empty string) holds the base block
	 * params shared by all plugins of this type.
	 */
	std::map<std::string, std::span<const RegisteredParam>, std::less<>> plugins;

	explicit RegisteredBlock(ConfigType _type,
				 const char *_description,
				 bool _repeatable) noexcept
		:type(_type), description(_description),
		 repeatable(_repeatable) {}
};

/**
 * Runtime registry of all available configuration options and block
 * parameters.
 *
 * Provides metadata (name, type, description, repeatable, deprecated)
 * for each #ConfigOption and #ConfigBlockOption, and can generate
 * a complete example configuration file.
 *
 * The registry is the single point of validation for config loading
 * and the canonical access layer for reading parsed config values.
 */
class ConfigRegistry {
	std::map<std::string, RegisteredParam, std::less<>> params;
	std::map<std::string, RegisteredBlock, std::less<>> blocks;

public:
	ConfigRegistry() noexcept = default;

	/**
	 * Returns the singleton instance.
	 */
	static ConfigRegistry &Instance() noexcept;

	// ---- Registration ----

	/**
	 * Register a top-level parameter option.
	 */
	void RegisterParam(std::string_view name, ConfigType type,
			   std::string_view description,
			   bool repeatable = false,
			   bool deprecated = false) noexcept;

	/**
	 * Register a block type.
	 */
	void RegisterBlock(std::string_view name,
			   std::string_view description,
			   bool repeatable = false) noexcept;

	/**
	 * Register parameters for a specific plugin within a block
	 * type.  The array must be nullptr-terminated (last entry
	 * has name == nullptr).
	 */
	void RegisterBlockParam(std::string_view block_name,
				std::string_view plugin_name,
				const ConfigBlockParam *params) noexcept;

	// ---- Lookup ----

	/**
	 * Look up a top-level param by name.
	 * Returns nullptr if not found.
	 */
	[[gnu::pure]]
	const RegisteredParam *FindParam(std::string_view name) const noexcept;

	/**
	 * Look up a block type by name.
	 * Returns nullptr if not found.
	 */
	[[gnu::pure]]
	const RegisteredBlock *FindBlock(std::string_view name) const noexcept;

	/**
	 * Look up a plugin's registered params within a block type.
	 * Returns empty span if not found.
	 */
	[[gnu::pure]]
	std::span<const RegisteredParam>
	FindBlockPluginParams(std::string_view block_name,
			      std::string_view plugin_name) const noexcept;

	/**
	 * Number of registered param options.
	 */
	[[gnu::pure]]
	std::size_t GetParamCount() const noexcept {
		return params.size();
	}

	/**
	 * Number of registered block types.
	 */
	[[gnu::pure]]
	std::size_t GetBlockCount() const noexcept {
		return blocks.size();
	}

	// ---- Output ----

	/**
	 * Print a complete example configuration file with all
	 * available options, their types and descriptions, to the
	 * given file pointer.  All options are commented out.
	 */
	void DumpExampleConfig(FILE *fp) const noexcept;

private:
	void DumpParamOption(FILE *fp, std::string_view name,
			     const RegisteredParam &rp,
			     bool deprecated) const noexcept;
	void DumpBlockOption(FILE *fp, std::string_view name,
			     const RegisteredBlock &rb) const noexcept;
};

#endif

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_CONFIG_REGISTRY_HXX
#define MPD_CONFIG_REGISTRY_HXX

#include "Templates.hxx"
#include "Option.hxx"

#include <chrono>
#include <cstddef>
#include <map>
#include <span>
#include <stdio.h>
#include <string>
#include <string_view>
#include <vector>

struct ConfigData;
struct ConfigBlock;

// ---- Forward declarations for access API ----

class AllocatedPath;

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

// ---- Forward declaration ----

/**
 * A validated view of a single config block (e.g. an audio_output
 * block).  All param reads are checked against the registry.
 */
class BlockView {
	const RegisteredBlock *reg_block;
	const ConfigBlock *block;
	std::string_view plugin_name;

public:
	BlockView() noexcept
		:reg_block(nullptr), block(nullptr) {}

	BlockView(const RegisteredBlock &_reg_block,
		  const ConfigBlock &_block,
		  std::string_view _plugin_name) noexcept
		:reg_block(&_reg_block), block(&_block),
		 plugin_name(_plugin_name) {}

	bool IsDefined() const noexcept {
		return block != nullptr;
	}

	/**
	 * Read a string parameter from this block.
	 * Returns default_value if the param is not set.
	 * Unknown param names produce a warning.
	 */
	[[gnu::pure]]
	const char *GetValue(std::string_view param_name,
			     const char *default_value=nullptr) const noexcept;

	[[gnu::pure]]
	bool GetBool(std::string_view param_name,
		     bool default_value=false) const noexcept;

	[[gnu::pure]]
	int GetInt(std::string_view param_name,
		   int default_value=0) const noexcept;

	[[gnu::pure]]
	unsigned GetUnsigned(std::string_view param_name,
			     unsigned default_value=0) const noexcept;

	[[gnu::pure]]
	unsigned GetPositive(std::string_view param_name,
			     unsigned default_value=0) const noexcept;

	[[gnu::pure]]
	double GetDouble(std::string_view param_name,
			double default_value=0.0) const noexcept;

	/**
	 * Throws #std::runtime_error on error.
	 */
	AllocatedPath GetPath(std::string_view param_name,
			      const char *default_value=nullptr) const;

	[[gnu::pure]]
	std::chrono::steady_clock::duration
	GetDuration(std::string_view param_name,
		    std::chrono::steady_clock::duration min_value,
		    std::chrono::steady_clock::duration default_value) const noexcept;

	/**
	 * Get the underlying ConfigBlock pointer.
	 * Returns nullptr if this view is invalid.
	 * Temporary accessor for transitional code (mixer, etc.).
	 */
	const ConfigBlock *GetRawBlock() const noexcept {
		return block;
	}

	/**
	 * Get the config file line number for this block.
	 * Returns 0 if unknown or view is invalid.
	 */
	[[gnu::pure]]
	int GetLineNumber() const noexcept;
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

	/** The loaded config data (may be nullptr before Load()). */
	const ConfigData *config_data = nullptr;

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

	// ---- Load & validate ----

	/**
	 * Load and validate config data against the registry.
	 * After this call, the registry owns the config data and
	 * provides typed access.
	 */
	void Load(const ConfigData &data);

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

	// ---- Typed access: top-level params ----

	/**
	 * Get a string-typed top-level option.
	 * Returns default_value if the option is not set or
	 * not registered.
	 */
	[[gnu::pure]]
	const char *GetString(std::string_view name,
			      const char *default_value=nullptr) const noexcept;

	[[gnu::pure]]
	bool GetBool(std::string_view name,
		     bool default_value=false) const noexcept;

	[[gnu::pure]]
	unsigned GetUnsigned(std::string_view name,
			     unsigned default_value=0) const noexcept;

	[[gnu::pure]]
	unsigned GetPositive(std::string_view name,
			     unsigned default_value=0) const noexcept;

	[[gnu::pure]]
	std::chrono::steady_clock::duration
	GetDuration(std::string_view name,
		    std::chrono::steady_clock::duration min_value,
		    std::chrono::steady_clock::duration default_value) const noexcept;

	/**
	 * Throws #std::runtime_error on error.
	 */
	AllocatedPath GetPath(std::string_view name) const;

	/**
	 * Get all string values for a repeatable top-level option
	 * (e.g. "bind_to_address", "password").  Returns an empty
	 * vector if the option is not set or not registered.
	 */
	[[gnu::pure]]
	std::vector<std::string> GetStringList(std::string_view name) const noexcept;

	// ---- Block access ----

	/**
	 * Get a block view for the first block of the given type.
	 * Returns an invalid BlockView if not found.
	 */
	[[gnu::pure]]
	BlockView GetBlock(std::string_view block_name) const noexcept;

	/**
	 * Get all blocks of the given type.
	 */
	[[gnu::pure]]
	std::vector<BlockView> GetBlocks(std::string_view block_name) const noexcept;

	/**
	 * Create a BlockView for a given block type and ConfigBlock.
	 * Tries to detect the plugin name from the block's
	 * "type"/"plugin" key.  Returns an invalid BlockView if the
	 * block type is not registered.
	 */
	[[gnu::pure]]
	BlockView MakeBlockView(std::string_view block_type,
				const ConfigBlock &block) const noexcept;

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

	/**
	 * Look up the ConfigBlockOption enum for a registered block
	 * name.  Returns ConfigBlockOption::MAX if not found (block
	 * might be registered by name only).
	 */
	static ConfigBlockOption LookupBlockEnum(std::string_view name) noexcept;
};

#endif

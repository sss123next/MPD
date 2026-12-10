// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "Registry.hxx"
#include "Data.hxx"
#include "Block.hxx"
#include "Param.hxx"
#include "Parser.hxx"
#include "Templates.hxx"
#include "Option.hxx"
#include "fs/AllocatedPath.hxx"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <string>
#include <utility>
#include <fmt/core.h>

const char *
ToString(ConfigType type) noexcept
{
	switch (type) {
	case ConfigType::STRING:
		return "STRING";
	case ConfigType::PATH:
		return "PATH";
	case ConfigType::BOOL:
		return "BOOL";
	case ConfigType::UNSIGNED:
		return "UNSIGNED";
	case ConfigType::POSITIVE:
		return "POSITIVE";
	case ConfigType::SIZE:
		return "SIZE";
	case ConfigType::DURATION:
		return "DURATION";
	case ConfigType::BLOCK:
		return "BLOCK";
	}

	assert(false);
	return "UNKNOWN";
}

ConfigRegistry &
ConfigRegistry::Instance() noexcept
{
	static ConfigRegistry instance;
	return instance;
}

// ---- Registration ----

void
ConfigRegistry::RegisterParam(std::string_view name, ConfigType type,
			      std::string_view description,
			      bool repeatable,
			      bool deprecated) noexcept
{
	/* repeatable and deprecated are not stored in RegisteredParam
	   yet; they are tracked separately via the templates for now */
	(void)repeatable;
	(void)deprecated;

	/* we need a persistent C-string for the name and description;
	   allocate copies on the heap */
	auto *name_s = new char[name.size() + 1];
	std::copy(name.begin(), name.end(), name_s);
	name_s[name.size()] = '\0';

	auto *desc_s = new char[description.size() + 1];
	std::copy(description.begin(), description.end(), desc_s);
	desc_s[description.size()] = '\0';

	params.emplace(std::string{name},
		       RegisteredParam{name_s, type, desc_s, nullptr});
}

void
ConfigRegistry::RegisterBlock(std::string_view name,
			      std::string_view description,
			      bool repeatable) noexcept
{
	auto *desc_s = new char[description.size() + 1];
	std::copy(description.begin(), description.end(), desc_s);
	desc_s[description.size()] = '\0';

	blocks.emplace(std::string{name},
		       RegisteredBlock{ConfigType::BLOCK, desc_s,
				       repeatable});
}

void
ConfigRegistry::RegisterBlockParam(std::string_view block_name,
				   std::string_view plugin_name,
				   const ConfigBlockParam *c_params) noexcept
{
	auto it = blocks.find(block_name);
	if (it == blocks.end())
		return;

	auto &rb = it->second;

	if (rb.plugins.find(plugin_name) != rb.plugins.end())
		/* already registered */
		return;

	/* count entries */
	std::size_t n = 0;
	for (auto p = c_params; p != nullptr && p->name != nullptr; ++p)
		++n;

	if (n == 0) {
		/* register an empty span to mark this plugin as known */
		rb.plugins.emplace(std::string{plugin_name}, std::span<const RegisteredParam>{});
		return;
	}

	/* allocate + copy into the registry */
	auto *stored = new RegisteredParam[n];
	for (std::size_t i = 0; i < n; ++i) {
		stored[i] = RegisteredParam{
			c_params[i].name,
			c_params[i].type,
			c_params[i].description,
			c_params[i].default_value,
		};
	}

	rb.plugins[std::string{plugin_name}] =
		std::span<const RegisteredParam>(stored, n);
}

// ---- Load & validate ----

void
ConfigRegistry::Load(const ConfigData &data)
{
	config_data = &data;
}

// ---- Typed access: top-level params ----

ConfigBlockOption
ConfigRegistry::LookupBlockEnum(std::string_view name) noexcept
{
	/* linear scan over the config_block_templates array, matching
	   by name */
	for (std::size_t i = 0; i < std::size_t(ConfigBlockOption::MAX); ++i) {
		if (config_block_templates[i].name == name)
			return ConfigBlockOption(i);
	}
	return ConfigBlockOption::MAX;
}

const char *
ConfigRegistry::GetString(std::string_view name,
			   const char *default_value) const noexcept
{
	if (config_data == nullptr)
		return default_value;

	/* try as a top-level option first */
	for (std::size_t i = 0; i < std::size_t(ConfigOption::MAX); ++i) {
		if (config_param_templates[i].name == name) {
			const auto &list = config_data->GetParamList(ConfigOption(i));
			return list.empty() ? default_value : list.front().value.c_str();
		}
	}

	return default_value;
}

bool
ConfigRegistry::GetBool(std::string_view name, bool default_value) const noexcept
{
	const char *s = GetString(name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		return ParseBool(s);
	} catch (...) {
		return default_value;
	}
}

unsigned
ConfigRegistry::GetUnsigned(std::string_view name,
			     unsigned default_value) const noexcept
{
	const char *s = GetString(name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		return ParseUnsigned(s);
	} catch (...) {
		return default_value;
	}
}

unsigned
ConfigRegistry::GetPositive(std::string_view name,
			     unsigned default_value) const noexcept
{
	const char *s = GetString(name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		return ParsePositive(s);
	} catch (...) {
		return default_value;
	}
}

std::chrono::steady_clock::duration
ConfigRegistry::GetDuration(std::string_view name,
			    std::chrono::steady_clock::duration min_value,
			    std::chrono::steady_clock::duration default_value) const noexcept
{
	const char *s = GetString(name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		auto value = ParseDuration(s);
		if (value < min_value)
			return default_value;
		return value;
	} catch (...) {
		return default_value;
	}
}

AllocatedPath
ConfigRegistry::GetPath(std::string_view name) const
{
	if (config_data == nullptr)
		return nullptr;

	for (std::size_t i = 0; i < std::size_t(ConfigOption::MAX); ++i) {
		if (config_param_templates[i].name == name) {
			const auto *param = config_data->GetParam(ConfigOption(i));
			if (param == nullptr)
				return nullptr;
			return param->GetPath();
		}
	}

	return nullptr;
}

std::vector<std::string>
ConfigRegistry::GetStringList(std::string_view name) const noexcept
{
	std::vector<std::string> result;

	if (config_data == nullptr)
		return result;

	for (std::size_t i = 0; i < std::size_t(ConfigOption::MAX); ++i) {
		if (config_param_templates[i].name == name) {
			for (const auto &p : config_data->GetParamList(ConfigOption(i)))
				result.emplace_back(p.value);
			return result;
		}
	}

	return result;
}

// ---- Block access ----

BlockView
ConfigRegistry::GetBlock(std::string_view block_name) const noexcept
{
	if (config_data == nullptr)
		return {};

	const auto *rb = FindBlock(block_name);
	if (rb == nullptr)
		return {};

	auto bo = LookupBlockEnum(block_name);
	if (bo >= ConfigBlockOption::MAX)
		return {};

	const auto *cb = config_data->GetBlock(bo);
	if (cb == nullptr)
		return {};

	/* try to detect the plugin name */
	std::string_view plugin_name;
	for (const auto &key : {"type", "plugin", "name"}) {
		const char *val = cb->GetBlockValue(key);
		if (val != nullptr) {
			plugin_name = val;
			break;
		}
	}

	return BlockView(*rb, *cb, plugin_name);
}

std::vector<BlockView>
ConfigRegistry::GetBlocks(std::string_view block_name) const noexcept
{
	std::vector<BlockView> result;

	if (config_data == nullptr)
		return result;

	const auto *rb = FindBlock(block_name);
	if (rb == nullptr)
		return result;

	auto bo = LookupBlockEnum(block_name);
	if (bo >= ConfigBlockOption::MAX)
		return result;

	for (const auto &cb : config_data->GetBlockList(bo)) {
		/* try to detect the plugin name */
		std::string_view plugin_name;
		for (const auto &key : {"type", "plugin", "name"}) {
			const char *val = cb.GetBlockValue(key);
			if (val != nullptr) {
				plugin_name = val;
				break;
			}
		}

		result.emplace_back(*rb, cb, plugin_name);
	}

	return result;
}

BlockView
ConfigRegistry::MakeBlockView(std::string_view block_type,
			       const ConfigBlock &block) const noexcept
{
	const auto *rb = FindBlock(block_type);
	if (rb == nullptr)
		return {};

	/* detect the plugin name */
	std::string_view plugin_name;
	for (const auto &key : {"type", "plugin", "name"}) {
		const char *val = block.GetBlockValue(key);
		if (val != nullptr) {
			plugin_name = val;
			break;
		}
	}

	return BlockView(*rb, block, plugin_name);
}

// ---- BlockView methods ----

const char *
BlockView::GetValue(std::string_view param_name,
		    const char *default_value) const noexcept
{
	if (block == nullptr)
		return default_value;

	const auto *bp = block->GetBlockParam(param_name.data());
	if (bp == nullptr)
		return default_value;

	return bp->value.c_str();
}

bool
BlockView::GetBool(std::string_view param_name,
		   bool default_value) const noexcept
{
	const char *s = GetValue(param_name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		return ParseBool(s);
	} catch (...) {
		return default_value;
	}
}

int
BlockView::GetInt(std::string_view param_name,
		  int default_value) const noexcept
{
	const char *s = GetValue(param_name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		return ParseUnsigned(s);
	} catch (...) {
		return default_value;
	}
}

unsigned
BlockView::GetUnsigned(std::string_view param_name,
		       unsigned default_value) const noexcept
{
	const char *s = GetValue(param_name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		return ParseUnsigned(s);
	} catch (...) {
		return default_value;
	}
}

unsigned
BlockView::GetPositive(std::string_view param_name,
		       unsigned default_value) const noexcept
{
	const char *s = GetValue(param_name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		return ParsePositive(s);
	} catch (...) {
		return default_value;
	}
}

double
BlockView::GetDouble(std::string_view param_name,
		     double default_value) const noexcept
{
	const char *s = GetValue(param_name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		return ParseDouble(s);
	} catch (...) {
		return default_value;
	}
}

AllocatedPath
BlockView::GetPath(std::string_view param_name,
		   const char *default_value) const
{
	const char *s = GetValue(param_name, default_value);
	if (s == nullptr)
		return nullptr;

	return AllocatedPath::FromUTF8Throw(s);
}

std::chrono::steady_clock::duration
BlockView::GetDuration(std::string_view param_name,
		       std::chrono::steady_clock::duration min_value,
		       std::chrono::steady_clock::duration default_value) const noexcept
{
	const char *s = GetValue(param_name, nullptr);
	if (s == nullptr)
		return default_value;

	try {
		auto value = ParseDuration(s);
		if (value < min_value)
			return default_value;
		return value;
	} catch (...) {
		return default_value;
	}
}

int
BlockView::GetLineNumber() const noexcept
{
	return block != nullptr ? block->line : 0;
}

const RegisteredParam *
ConfigRegistry::FindParam(std::string_view name) const noexcept
{
	auto it = params.find(name);
	if (it == params.end())
		return nullptr;
	return &it->second;
}

const RegisteredBlock *
ConfigRegistry::FindBlock(std::string_view name) const noexcept
{
	auto it = blocks.find(name);
	if (it == blocks.end())
		return nullptr;
	return &it->second;
}

std::span<const RegisteredParam>
ConfigRegistry::FindBlockPluginParams(std::string_view block_name,
				      std::string_view plugin_name) const noexcept
{
	auto *rb = FindBlock(block_name);
	if (rb == nullptr)
		return {};

	auto it = rb->plugins.find(plugin_name);
	if (it == rb->plugins.end())
		return {};

	return it->second;
}

// ---- DumpExampleConfig ----

static void
DumpBlockExample(FILE *fp, std::string_view block_name,
		 const RegisteredBlock &rb,
		 std::string_view plugin_name) noexcept
{
	fmt::print(fp, "#{} {{\n", block_name);

	if (!plugin_name.empty())
		fmt::print(fp, "#\ttype \"{}\"\n", plugin_name);

	/* find params for this plugin (or empty span for core blocks) */
	auto it = rb.plugins.find(std::string{plugin_name});
	if (it != rb.plugins.end() && !it->second.empty()) {
		for (const auto &p : it->second) {
			const bool required = !p.HasDefault();
			const char *prefix = required ? "#\t" : "#\t# ";
			const char *val;
			if (required) {
				val = "\"\"";
			} else if (p.default_value != nullptr &&
				   p.default_value[0] != '\0') {
				val = p.default_value;
			} else {
				val = "\"\"";
			}
			fmt::print(fp, "{}{:<20} {:<12} # {}, {}\n",
				   prefix, p.name, val,
				   ToString(p.type),
				   required ? "required" : "optional");
		}
	} else {
		fmt::print(fp, "#\t...\n");
	}

	fmt::print(fp, "#}}\n");
}

void
ConfigRegistry::DumpParamOption(FILE *fp, std::string_view name,
				const RegisteredParam &rp,
				bool deprecated) const noexcept
{
	std::string type_str = ToString(rp.type);
	if (deprecated)
		type_str += " (deprecated)";

	fmt::print(fp, "# {}: {}\n", type_str, rp.description);

	/* example value based on type */
	if (rp.type == ConfigType::BOOL) {
		fmt::print(fp, "#{} \"yes\"\n", name);
	} else if (rp.type == ConfigType::PATH) {
		fmt::print(fp, "#{} \"~/{}\"\n", name, name);
	} else if (rp.type == ConfigType::UNSIGNED ||
		   rp.type == ConfigType::POSITIVE) {
		fmt::print(fp, "#{} \"0\"\n", name);
	} else if (rp.type == ConfigType::SIZE) {
		fmt::print(fp, "#{} \"\"\n", name);
	} else if (rp.type == ConfigType::DURATION) {
		fmt::print(fp, "#{} \"0\"\n", name);
	} else {
		fmt::print(fp, "#{} \"value\"\n", name);
	}

	fmt::print(fp, "\n");
}

void
ConfigRegistry::DumpBlockOption(FILE *fp, std::string_view name,
				const RegisteredBlock &rb) const noexcept
{
	std::string type_str = "BLOCK";
	if (rb.repeatable)
		type_str += " (repeatable)";

	fmt::print(fp, "# {}: {} — {}\n", type_str, name, rb.description);

	/* collect non-empty plugin entries */
	std::vector<std::pair<std::string,
			      std::span<const RegisteredParam>>> plugin_entries;
	for (const auto &[pname, pparams] : rb.plugins)
		if (!pname.empty())
			plugin_entries.emplace_back(pname, pparams);

	if (plugin_entries.empty()) {
		/* core block without plugins (input_cache, partition,
		   resampler, …) — dump a single example */
		DumpBlockExample(fp, name, rb, "");
		fmt::print(fp, "\n");
		return;
	}

	/* plugin-based block — dump one example per plugin */
	bool first = true;
	for (const auto &[plugin_name, _params] : plugin_entries) {
		if (!first)
			fmt::print(fp, "\n");
		first = false;

		fmt::print(fp, "##\t# --- {} ---\n", plugin_name);
		DumpBlockExample(fp, name, rb, plugin_name);
	}

	fmt::print(fp, "\n");
}

void
ConfigRegistry::DumpExampleConfig(FILE *fp) const noexcept
{
	fmt::print(fp,
		   "# ============================================================================\n"
		   "# MPD Configuration Reference\n"
		   "# ============================================================================\n"
		   "#\n"
		   "# This file was auto-generated by \"mpd --example-config\".\n"
		   "# All options are commented out.  Uncomment and adjust as needed.\n"
		   "# ============================================================================\n"
		   "\n");

	/* ---- Parameter options ---- */

	fmt::print(fp,
		   "# ============================================================================\n"
		   "# PARAMETER OPTIONS\n"
		   "# ============================================================================\n"
		   "\n");

	/* output non-deprecated params first, then deprecated at the
	   end.  Use config_param_templates[] for the authoritative
	   deprecated flag since we don't store it in RegisteredParam
	   yet. */
	for (bool show_deprecated : {false, true}) {
		if (show_deprecated)
			fmt::print(fp,
				   "# --- Deprecated options ---\n"
				   "#\n");

		for (const auto &[name, rp] : params) {
			bool is_dep = false;
			for (std::size_t i = 0; i < std::size_t(ConfigOption::MAX); ++i) {
				if (strcmp(config_param_templates[i].name,
					   name.data()) == 0 &&
				    config_param_templates[i].deprecated) {
					is_dep = true;
					break;
				}
			}

			if (is_dep != show_deprecated)
				continue;

			DumpParamOption(fp, name, rp, is_dep);
		}
	}

	/* ---- Block options ---- */

	fmt::print(fp,
		   "# ============================================================================\n"
		   "# BLOCK OPTIONS\n"
		   "# ============================================================================\n"
		   "#\n"
		   "# Block options group related settings under a {{ }} block.\n"
		   "# Some blocks are repeatable (e.g. multiple audio_output blocks).\n"
		   "# ============================================================================\n"
		   "\n");

	for (const auto &[name, rb] : blocks) {
		DumpBlockOption(fp, name, rb);
	}
}

// ---- Initialisation: register built-in templates ----

struct ConfigRegistryInit {
	ConfigRegistryInit() noexcept {
		auto &r = ConfigRegistry::Instance();

		/* register top-level parameter options */
		for (std::size_t i = 0; i < std::size_t(ConfigOption::MAX); ++i) {
			const auto &t = config_param_templates[i];
			r.RegisterParam(t.name, t.type, t.description,
					t.repeatable, t.deprecated);
		}

		/* register block types */
		for (std::size_t i = 0; i < std::size_t(ConfigBlockOption::MAX); ++i) {
			const auto &t = config_block_templates[i];
			r.RegisterBlock(t.name, t.description, t.repeatable);
		}

		/* core block params (non-plugin blocks) */
		{
			static constexpr ConfigBlockParam input_cache_params[] = {
				{ "size", ConfigType::SIZE,
				  "Maximum size of the input cache",
				  "256M" },
				{ nullptr, ConfigType::STRING,
				  nullptr, nullptr },
			};
			r.RegisterBlockParam("input_cache", "",
					     input_cache_params);
		}

		{
			static constexpr ConfigBlockParam partition_params[] = {
				{ "name", ConfigType::STRING,
				  "Partition name",
				  nullptr },
				{ nullptr, ConfigType::STRING,
				  nullptr, nullptr },
			};
			r.RegisterBlockParam("partition", "",
					     partition_params);
		}

		{
			static constexpr ConfigBlockParam queue_params[] = {
				{ "max_playlist_length", ConfigType::POSITIVE,
				  "Maximum playlist length (number of songs)",
				  nullptr },
				{ "lazy_queue", ConfigType::BOOL,
				  "Enable lazy queue loading from database",
				  nullptr },
				{ "max_loaded_tail", ConfigType::UNSIGNED,
				  "Maximum tail songs (before current) to keep loaded with lazy_queue",
				  nullptr },
				{ "max_loaded_lookahead", ConfigType::UNSIGNED,
				  "Maximum lookahead songs (after current) to keep loaded with lazy_queue",
				  nullptr },
				{ nullptr, ConfigType::STRING,
				  nullptr, nullptr },
			};
			r.RegisterBlockParam("queue", "",
					     queue_params);
		}

		{
			static constexpr ConfigBlockParam resampler_params[] = {
				{ "plugin", ConfigType::STRING,
				  "Resampler plugin: internal, soxr, libsamplerate",
				  nullptr },
				{ "quality", ConfigType::STRING,
				  "Resampler quality (soxr: quick, medium, high, very high; "
				  "use 'custom' to tweak individual parameters)",
				  "" },
				{ "type", ConfigType::STRING,
				  "Resampler type (libsamplerate: Best, Medium, Fast, Linear, Zero Order, Sinc)",
				  "" },
				{ "precision", ConfigType::UNSIGNED,
				  "SoXr custom precision in bits (0 = automatic)",
				  "20" },
				{ "phase_response", ConfigType::UNSIGNED,
				  "SoXr custom phase response in percent (0-100)",
				  "50" },
				{ "passband_end", ConfigType::STRING,
				  "SoXr custom passband end in percent",
				  "95.0" },
				{ "stopband_begin", ConfigType::STRING,
				  "SoXr custom stopband begin in percent",
				  "100.0" },
				{ "flags", ConfigType::UNSIGNED,
				  "SoXr custom internal flags (bitmask)",
				  "0" },
				{ "attenuation", ConfigType::STRING,
				  "SoXr custom attenuation in dB (0-30)",
				  "0" },
				{ "threads", ConfigType::UNSIGNED,
				  "SoXr number of worker threads (0 = automatic)",
				  "1" },
				{ nullptr, ConfigType::STRING,
				  nullptr, nullptr },
			};
			r.RegisterBlockParam("resampler", "",
					     resampler_params);
		}

		/* per-plugin block params are registered at runtime
		   by each subsystem before ConfigRegistry::Load() */
	}
};

static const ConfigRegistryInit registry_init;

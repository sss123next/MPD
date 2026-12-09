// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "Registry.hxx"
#include "Templates.hxx"
#include "Option.hxx"
#include "ExampleParams.hxx"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstring>
#include <string>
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

// ---- Lookup ----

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

	fmt::print(fp, "# {}: {}\n", type_str, rb.description);

	/* iterate plugins registered for this block type */
	bool any_plugin = false;
	for (const auto &[plugin_name, plugin_params] : rb.plugins) {
		if (plugin_params.empty())
			continue;

		if (!any_plugin) {
			any_plugin = true;
		} else {
			fmt::print(fp, "##\n");
		}

		fmt::print(fp, "##\t# --- {} ---\n", plugin_name);

		for (const auto &p : plugin_params) {
			const bool required = !p.HasDefault();
			const char *prefix = required ? "#" : "##";
			const char *val = p.default_value ? p.default_value : "";

			fmt::print(fp, "{}\t{:<20} {:<12} # {}, {}\n",
				   prefix, p.name, val,
				   ToString(p.type),
				   required ? "required" : "optional");
		}
	}

	if (!any_plugin)
		fmt::print(fp, "##\t...\n");

	fmt::print(fp, "#}}\n");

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

		/* register per-plugin block params from ExampleParams */
		for (const auto *map = example_block_params;
		     map->block_type != nullptr; ++map) {
			r.RegisterBlockParam(map->block_type,
					     map->plugin_name,
					     map->params);
		}
	}
};

static const ConfigRegistryInit registry_init;

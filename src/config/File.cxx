// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "File.hxx"
#include "Data.hxx"
#include "Param.hxx"
#include "Block.hxx"
#include "Registry.hxx"
#include "Templates.hxx"
#include "lib/fmt/PathFormatter.hxx"
#include "lib/fmt/RuntimeError.hxx"
#include "system/Error.hxx"
#include "util/Tokenizer.hxx"
#include "util/StringStrip.hxx"
#include "util/StringAPI.hxx"
#include "util/Domain.hxx"
#include "fs/FileSystem.hxx"
#include "fs/List.hxx"
#include "fs/AllocatedPath.hxx"
#include "io/FileReader.hxx"
#include "io/BufferedReader.hxx"
#include "Log.hxx"

#include <cassert>

static constexpr char CONF_COMMENT = '#';

static constexpr Domain config_file_domain("config_file");

/**
 * Read a string value as the last token of a line.  Throws on error.
 */
static auto
ExpectValueAndEnd(Tokenizer &tokenizer, bool repeatable)
{
	auto value = tokenizer.NextString();
	if (!repeatable && !value)
		throw std::runtime_error("Value missing");

	if (!tokenizer.IsEnd() && tokenizer.CurrentChar() != CONF_COMMENT)
		throw std::runtime_error("Unknown tokens after value");

	return value;
}

static void
config_read_name_value(ConfigBlock &block, char *input, unsigned line)
{
	Tokenizer tokenizer(input);

	const char *name = tokenizer.NextWord();
	assert(name != nullptr);

	auto value = ExpectValueAndEnd(tokenizer, false);

	const BlockParam *bp = block.GetBlockParam(name);
	if (bp != nullptr)
		throw FmtRuntimeError("{:?} is duplicate, first defined on line {}",
				      name, bp->line);

	block.AddBlockParam(name, value, line);
}

/**
 * Validate block params against the registry.
 * Called after the entire block has been parsed.
 */
static void
ValidateBlockParams(const ConfigBlock &block,
		    const char *block_type_name) noexcept
{
	const auto &registry = ConfigRegistry::Instance();

	/* try to determine the plugin name from the block's params */
	std::string_view plugin_name;
	for (const auto &key : {"type", "plugin", "name"}) {
		const char *val = block.GetBlockValue(key);
		if (val != nullptr) {
			plugin_name = val;
			break;
		}
	}

	/* get valid params for this block type+plugin */
	auto valid_params = registry.FindBlockPluginParams(block_type_name,
							   plugin_name);

	/* if no plugin-specific params found, try the generic block-level
	   lookup (no plugin filter) */
	if (valid_params.empty() && !plugin_name.empty()) {
		/* maybe a block with a "type" key that doesn't have
		   plugin-specific params registered; use base block
		   params only */
		valid_params = registry.FindBlockPluginParams(block_type_name,
							      "");
	}

	for (const auto &bp : block.block_params) {
		if (bp.used)
			continue;

		/* check if this param is registered */
		bool found = false;

		/* check plugin-specific params */
		for (const auto &rp : valid_params) {
			if (bp.name == rp.name) {
				found = true;
				break;
			}
		}

		if (!found && !plugin_name.empty()) {
			/* also check if the param is a "well-known" key
			   that applies to all block types */
			if (bp.name == "type" || bp.name == "plugin" ||
			    bp.name == "name" || bp.name == "enabled")
				found = true;
		}

		if (!found) {
			FmtWarning(config_file_domain,
				   "option {:?} on line {} was not recognized "
				   "for block type {:?}",
				   bp.name, bp.line, block_type_name);
		}
	}
}

static ConfigBlock
config_read_block(BufferedReader &reader, const char *block_type_name)
{
	ConfigBlock block(reader.GetLineNumber());

	while (true) {
		char *line = reader.ReadLine();
		if (line == nullptr)
			throw std::runtime_error("Expected '}' before end-of-file");

		line = StripLeft(line);
		if (*line == 0 || *line == CONF_COMMENT)
			continue;

		if (*line == '}') {
			/* end of this block; validate before
			   returning */
			line = StripLeft(line + 1);
			if (*line != 0 && *line != CONF_COMMENT)
				throw std::runtime_error("Unknown tokens after '}'");

			ValidateBlockParams(block, block_type_name);
			return block;
		}

		/* parse name and value */

		config_read_name_value(block, line,
				       reader.GetLineNumber());
	}
}

static void
ReadConfigBlock(ConfigData &config_data, BufferedReader &reader,
		const char *name, ConfigBlockOption o,
		Tokenizer &tokenizer)
{
	const auto i = unsigned(o);
	const ConfigTemplate &option = config_block_templates[i];

	if (option.deprecated)
		FmtWarning(config_file_domain,
			   "config parameter {:?} on line {} is deprecated. {}",
			   name, reader.GetLineNumber(),
			   option.description);

	if (!option.repeatable)
		if (const auto *block = config_data.GetBlock(o))
			throw FmtRuntimeError("config parameter {:?} is first defined "
					      "on line {} and redefined on line {}",
					      name, block->line,
					      reader.GetLineNumber());

	/* now parse the block or the value */

	if (tokenizer.CurrentChar() != '{')
		throw std::runtime_error("'{' expected");

	char *line = StripLeft(tokenizer.Rest() + 1);
	if (*line != 0 && *line != CONF_COMMENT)
		throw std::runtime_error("Unknown tokens after '{'");

	config_data.AddBlock(o, config_read_block(reader, name));
}

static void
ReadConfigParam(ConfigData &config_data, BufferedReader &reader,
		const char *name, ConfigOption o,
		Tokenizer &tokenizer)
{
	const auto i = unsigned(o);
	const ConfigTemplate &option = config_param_templates[i];

	if (option.deprecated)
		FmtWarning(config_file_domain,
			   "config parameter {:?} on line {} is deprecated. {}",
			   name, reader.GetLineNumber(),
			   option.description);

	auto value = ExpectValueAndEnd(tokenizer, option.repeatable);

	if (!option.repeatable)
		/* if the option is not repeatable, override the old
		   value by removing it first */
		config_data.GetParamList(o).clear();
	else if(!value)
	{
		/* if it is a repeatable param and the value is empty
		   clear the old values to allow resetting it */
		config_data.GetParamList(o).clear();
		return;
	}

	/* now parse the block or the value */

	config_data.AddParam(o, ConfigParam(value,
					    reader.GetLineNumber()));
}

/**
 * @param directory the directory used to resolve relative paths
 */
static void
ReadConfigFile(ConfigData &config_data, BufferedReader &reader, Path directory)
{
	while (true) {
		char *line = reader.ReadLine();
		if (line == nullptr)
			return;

		line = StripLeft(line);
		if (*line == 0 || *line == CONF_COMMENT)
			continue;

		/* the first token in each line is the name, followed
		   by either the value or '{' */

		Tokenizer tokenizer(line);
		const char *name = tokenizer.NextWord();
		assert(name != nullptr);

		if (StringIsEqual(name, "include")) {
			// TODO: detect recursion
			// TODO: Config{Block,Param} have only line number but no file name
			const auto pattern = AllocatedPath::Apply(directory,
								  AllocatedPath::FromUTF8Throw(ExpectValueAndEnd(tokenizer, false)));
			for (const auto &path : ListWildcard(pattern))
				ReadConfigFile(config_data, path);
			continue;
		}

		if (StringIsEqual(name, "include_optional")) {
			const auto pattern = AllocatedPath::Apply(directory,
								  AllocatedPath::FromUTF8Throw(ExpectValueAndEnd(tokenizer, false)));

			std::forward_list<AllocatedPath> l;
			try {
				l = ListWildcard(pattern);
			} catch (const std::system_error &e) {
				/* ignore "file not found */
				if (!IsFileNotFound(e) && !IsPathNotFound(e))
					throw;
			}

			for (const auto &path : l)
				if (PathExists(path))
					ReadConfigFile(config_data, path);
			continue;
		}

		/* get the definition of that option, and check the
		   "repeatable" flag */

		const ConfigOption o = ParseConfigOptionName(name);
		ConfigBlockOption bo;
		if (o != ConfigOption::MAX) {
			ReadConfigParam(config_data, reader, name, o,
					tokenizer);
		} else if ((bo = ParseConfigBlockOptionName(name)) != ConfigBlockOption::MAX) {
			ReadConfigBlock(config_data, reader, name, bo,
					tokenizer);
		} else {
			throw FmtRuntimeError("unrecognized parameter: {:?}",
					      name);
		}
	}
}

void
ReadConfigFile(ConfigData &config_data, Path path)
{
	assert(!path.IsNull());

	FmtDebug(config_file_domain, "loading file {:?}", path);

	FileReader file(path);

	BufferedReader reader(file);

	try {
		ReadConfigFile(config_data, reader, path.GetDirectoryName());
	} catch (...) {
		std::throw_with_nested(FmtRuntimeError("Error in {:?} line {}",
						       path,
						       reader.GetLineNumber()));
	}
}

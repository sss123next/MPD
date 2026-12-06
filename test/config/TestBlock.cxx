// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * The layer above the value parsers: how a setting that is present but
 * broken reaches the user.  The meson reference (test/config/meson.build
 * before 174a842f^) built TestConfig from TestParser.cxx alone, so
 * nothing here was covered before: Block.cxx is what turns
 * "ParseBool() rejected the string" into
 * 'Error in setting "auto_update" on line 12'.
 */

#include "config/Block.hxx"
#include "fs/AllocatedPath.hxx"

#include <doctest/doctest.h>

#include <chrono>
#include <exception>
#include <string>
#include <string_view>
#include <utility>

using namespace std::chrono_literals;

namespace {

/* a line number used by most cases below; the messages must quote it
   back, which is the whole point of ThrowWithNested() */
static constexpr int TEST_LINE = 42;

static bool
Contains(std::string_view haystack, std::string_view needle) noexcept
{
	return haystack.find(needle) != std::string_view::npos;
}

} // anonymous namespace

TEST_CASE("ConfigBlock: a synthesized block is a null block")
{
	const ConfigBlock null;
	CHECK(null.IsNull());
	CHECK(null.IsEmpty());

	ConfigBlock block{TEST_LINE};
	CHECK_FALSE(block.IsNull());
	CHECK(block.IsEmpty());

	block.AddBlockParam("a", "1");
	CHECK_FALSE(block.IsEmpty());
	CHECK_FALSE(block.IsNull());
}

TEST_CASE("ConfigBlock: parameter lookup is exact-match and first-wins")
{
	ConfigBlock block{TEST_LINE};
	block.AddBlockParam("repeat", "1");
	block.AddBlockParam("repeat", "2");
	block.AddBlockParam("Random", "yes");

	/* the first setting of that name wins, which is what makes a
	   duplicated setting in mpd.conf silently half-effective */
	CHECK(std::string_view{block.GetBlockValue("repeat",
						   static_cast<const char *>(nullptr))}
	      == "1");

	/* names are compared case-sensitively */
	CHECK(block.GetBlockParam("random") == nullptr);
	CHECK(block.GetBlockParam("RANDOM") == nullptr);
	CHECK(block.GetBlockParam("Random") != nullptr);
	CHECK(block.GetBlockParam("Repeat") == nullptr);

	/* an unknown name yields the caller's default */
	CHECK(std::string_view{block.GetBlockValue("nope", "fallback")}
	      == "fallback");
	CHECK(block.GetBlockValue("nope", static_cast<const char *>(nullptr))
	      == nullptr);
}

TEST_CASE("ConfigBlock: values reach the same parsers as bare strings")
{
	ConfigBlock block{TEST_LINE};
	block.AddBlockParam("flag", "yes");
	block.AddBlockParam("count", "42");
	block.AddBlockParam("positive", "7");
	block.AddBlockParam("ratio", "1.5");
	block.AddBlockParam("timeout", "60");
	block.AddBlockParam("number", "42");

	CHECK(block.GetBlockValue("flag", false));
	CHECK(block.GetBlockValue("count", 0U) == 42U);
	CHECK(block.GetPositiveValue("positive", 0U) == 7U);
	CHECK(block.GetBlockValue("ratio", 0.0) == 1.5);
	CHECK(block.GetDuration("timeout", 1s, 0s) == 60s);
	CHECK(block.GetBlockValue("number", 0) == 42);
}

TEST_CASE("ConfigBlock: absent settings fall back to the default")
{
	const ConfigBlock block{TEST_LINE};

	/* "true" as the default, not "false": asserting a returned false
	   would not tell the fallback apart from a parsed false */
	CHECK(block.GetBlockValue("nope", true));
	CHECK(block.GetBlockValue("nope", 7) == 7);
	CHECK(block.GetBlockValue("nope", 9U) == 9U);
	CHECK(block.GetPositiveValue("nope", 11U) == 11U);
	CHECK(block.GetBlockValue("nope", 2.5) == 2.5);
	CHECK(block.GetDuration("nope", 1s, 3s) == 3s);
}

/**
 * strtol() with base 0 - which is what GetIntValue() uses - understands
 * hexadecimal, octal and leading whitespace, none of which the
 * unsigned path (std::from_chars via ParseUnsigned) accepts.  Both
 * accessors live in the same class, so the difference is invisible to
 * whoever writes the config.
 */
TEST_CASE("ConfigBlock: the signed and unsigned paths accept different syntax")
{
	const auto signed_value = [](std::string_view value){
		ConfigBlock block{TEST_LINE};
		block.AddBlockParam("n", std::string{value}, TEST_LINE);
		return block.GetBlockValue("n", -1);
	};

	const auto unsigned_throws = [](std::string_view value){
		ConfigBlock block{TEST_LINE};
		block.AddBlockParam("n", std::string{value}, TEST_LINE);
		try {
			block.GetBlockValue("n", 0U);
		} catch (const std::exception &) {
			return true;
		}

		return false;
	};

	CHECK(signed_value("0x10") == 16);
	CHECK(signed_value("010") == 8);
	CHECK(signed_value(" 10") == 10);
	CHECK(signed_value("-5") == -5);

	CHECK(unsigned_throws("0x10"));
	CHECK(unsigned_throws("010x"));
	CHECK(unsigned_throws(" 10"));
	CHECK(unsigned_throws("-5"));

	/* and the signed path still rejects what no base can read - but
	   GetIntValue() throws instead of quietly handing back the
	   caller's default, which is the other way in which the two
	   accessors differ */
	bool signed_rejected = false;
	try {
		ConfigBlock block{TEST_LINE};
		block.AddBlockParam("n", "abc", TEST_LINE);
		block.GetBlockValue("n", -1);
	} catch (const std::exception &e) {
		signed_rejected = true;
		CHECK(std::string_view{e.what()}
		      == "Not a valid number in line 42");
	}

	CHECK(signed_rejected);
	CHECK(unsigned_throws("abc"));
}

TEST_CASE("ConfigBlock: a broken value reports setting name and line")
{
	ConfigBlock block{TEST_LINE};
	block.AddBlockParam("buffer_size", "wat", TEST_LINE);

	bool failed = false;
	try {
		block.GetBlockValue("buffer_size", 0U);
	} catch (const std::exception &e) {
		failed = true;
		CHECK(std::string_view{e.what()}
		      == "Error in setting \"buffer_size\" on line 42");
	}

	CHECK(failed);

	/* The line in that message belongs to the parameter, not to the
	   block - AddBlockParam() defaults it to -1 even when the block
	   itself knows its line.  A caller which forgets the third
	   argument therefore reports "on line -1", which is what this
	   case pins down: the default is visible in the user's error
	   message, not merely internal. */
	ConfigBlock unlabelled{TEST_LINE};
	unlabelled.AddBlockParam("buffer_size", "wat");

	bool default_line_seen = false;
	try {
		unlabelled.GetBlockValue("buffer_size", 0U);
	} catch (const std::exception &e) {
		default_line_seen = true;
		CHECK(std::string_view{e.what()}
		      == "Error in setting \"buffer_size\" on line -1");
	}

	CHECK(default_line_seen);
}

TEST_CASE("ConfigBlock: GetIntValue reports the line but not the setting name")
{
	/* unlike the parsers reached through With(), GetIntValue()
	   builds its own message and leaves the name out */
	ConfigBlock block{TEST_LINE};
	block.AddBlockParam("offset", "wat", TEST_LINE);

	bool failed = false;
	try {
		block.GetBlockValue("offset", 0);
	} catch (const std::exception &e) {
		failed = true;
		CHECK(std::string_view{e.what()}
		      == "Not a valid number in line 42");
	}

	CHECK(failed);
}

TEST_CASE("ConfigBlock: GetDuration enforces the minimum below the value")
{
	ConfigBlock block{TEST_LINE};
	block.AddBlockParam("reconnect_delay", "0", TEST_LINE);

	bool outer_seen = false, inner_seen = false;
	try {
		block.GetDuration("reconnect_delay", 10s, 1s);
	} catch (const std::exception &e) {
		outer_seen = Contains(std::string_view{e.what()},
				      "Error in setting \"reconnect_delay\"");

		/* the location is the outer exception, the parser's own
		   complaint is what it nests.  rethrow_if_nested() is
		   used instead of get_nested_exception(), which this
		   libstdc++ does not have */
		try {
			std::rethrow_if_nested(e);
		} catch (const std::invalid_argument &inner) {
			inner_seen = std::string_view{inner.what()}
				== "Value is too small";
		}
	}

	CHECK(outer_seen);
	CHECK(inner_seen);
}

TEST_CASE("ConfigBlock: a path setting falls back like the others")
{
	ConfigBlock block{TEST_LINE};
	block.AddBlockParam("music_directory", "/srv/music");

	const auto explicit_path = block.GetPath("music_directory",
						 "/fallback");
	CHECK_FALSE(explicit_path.IsNull());

	const auto defaulted_path = block.GetPath("missing", "/fallback");
	CHECK_FALSE(defaulted_path.IsNull());

	const auto absent_path = block.GetPath("missing",
					       static_cast<const char *>(nullptr));
	CHECK(absent_path.IsNull());
}

/* The malformed-block sweep: whatever the string is, a rejection must
   arrive labelled.  An unlabelled parse error is what users see as a
   bare "not a valid number" with no hint which of the 200 settings is
   at fault. */
TEST_CASE("ConfigBlock: broken values never escape without a location")
{
	static constexpr std::string_view values[] = {
		"", " ", "abc", "-", "-1", "0", "1x", "1.5", " 1", "\t7",
		"1e999", "99999999999999999999", "yes ", "0x10", "0",
		"9223372036854775807", "-9223372036854775808",
	};

	unsigned checked = 0;

	static constexpr int SWEEP_LINE = 7;

	for (const auto value : values) {
		ConfigBlock block{SWEEP_LINE};
		block.AddBlockParam("setting", std::string{value}, SWEEP_LINE);

		static constexpr std::string_view accessors[] = {
			"bool", "unsigned", "positive", "double", "duration",
			"int",
		};

		for (const auto which : accessors) {
			INFO("value=\"" << value << "\" accessor=" << which);

			bool failed = false;
			try {
				if (which == "bool")
					block.GetBlockValue("setting", false);
				else if (which == "unsigned")
					block.GetBlockValue("setting", 0U);
				else if (which == "positive")
					block.GetPositiveValue("setting", 0U);
				else if (which == "double")
					block.GetBlockValue("setting", 0.0);
				else if (which == "duration")
					block.GetDuration("setting", 0s, 0s);
				else
					block.GetBlockValue("setting", 0);
			} catch (const std::exception &e) {
				/* the accepted outcome: a std::exception
				   naming the line it happened on */
				failed = true;
				++checked;
				const bool labelled =
					Contains(e.what(), "line 7");
				CHECK(labelled);
			} catch (...) {
				FAIL_CHECK("an accessor escaped with a type "
					   "outside std::exception");
				++checked;
			}

			/* a value that is silently accepted is not a
			   failure of this property, it is simply not
			   checked here */
			(void)failed;
		}
	}

	/* the sweep must actually have rejected something, otherwise it
	   proves nothing */
	CHECK(checked > 0U);
}

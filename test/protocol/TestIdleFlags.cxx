// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Tests for the idle subsystem names of src/protocol/IdleFlags.cxx.
 *
 * Both halves of the contract matter: the bit a name parses to is what a
 * client subscribes to, and the name list is what "idle" prints in its
 * command list.  The names are positional - a flag is 1 << its index in
 * the table - so the expected pairs below pin the wire values, and a new
 * subsystem which shifts the later bits must fail here rather than
 * silently deliver a different mask to every client.
 */

#include "protocol/IdleFlags.hxx"

#include <doctest/doctest.h>

#include <array>
#include <string>

namespace {

/** The table of src/protocol/IdleFlags.cxx, in its own order. */
constexpr std::array<std::pair<const char *, unsigned>, 14> expected = {{
	{"database", IDLE_DATABASE},
	{"stored_playlist", IDLE_STORED_PLAYLIST},
	{"playlist", IDLE_PLAYLIST},
	{"player", IDLE_PLAYER},
	{"mixer", IDLE_MIXER},
	{"output", IDLE_OUTPUT},
	{"options", IDLE_OPTIONS},
	{"sticker", IDLE_STICKER},
	{"update", IDLE_UPDATE},
	{"subscription", IDLE_SUBSCRIPTION},
	{"message", IDLE_MESSAGE},
	{"neighbor", IDLE_NEIGHBOR},
	{"mount", IDLE_MOUNT},
	{"partition", IDLE_PARTITION},
}};

} // namespace

TEST_CASE("[protocol] idle flag values")
{
	for (unsigned i = 0; i < std::size(expected); ++i) {
		INFO("name=" << expected[i].first);
		/* positional: the flag is the bit at the table index */
		CHECK(expected[i].second == (1U << i));
		CHECK(idle_parse_name(expected[i].first) == expected[i].second);
	}

	/* the highest flag is the last bit of the table, nothing above it is
	   defined */
	CHECK(IDLE_PARTITION == 0x2000U);

	/* every flag is a single distinct bit */
	unsigned seen = 0;
	for (const auto &[name, flag] : expected) {
		INFO("name=" << name);
		CHECK(flag != 0U);
		CHECK((flag & (flag - 1)) == 0U);
		CHECK((seen & flag) == 0U);
		seen |= flag;
	}
	CHECK(seen == 0x3fffU);
}

TEST_CASE("[protocol] idle_parse_name is case-insensitive and exact")
{
	CHECK(idle_parse_name("player") == IDLE_PLAYER);
	CHECK(idle_parse_name("PLAYER") == IDLE_PLAYER);
	CHECK(idle_parse_name("Player") == IDLE_PLAYER);
	CHECK(idle_parse_name("PlAyLiSt") == IDLE_PLAYLIST);
	CHECK(idle_parse_name("STORED_PLAYLIST") == IDLE_STORED_PLAYLIST);

	/* unknown names parse to no flags at all, which the "idle" command
	   turns into an error */
	CHECK(idle_parse_name("") == 0U);
	CHECK(idle_parse_name("nope") == 0U);
	CHECK(idle_parse_name("all") == 0U);
	CHECK(idle_parse_name("database ") == 0U);
	CHECK(idle_parse_name(" database") == 0U);
	CHECK(idle_parse_name("playlistx") == 0U);
	CHECK(idle_parse_name("play") == 0U);
	/* "playlist" is a prefix of "stored_playlist", not a match for it */
	CHECK(idle_parse_name("stored") == 0U);
	CHECK(idle_parse_name("\t") == 0U);
}

TEST_CASE("[protocol] idle_get_names")
{
	const char *const *names = idle_get_names();
	CHECK(names != nullptr);

	unsigned i = 0;
	for (; names[i] != nullptr; ++i) {
		INFO("index=" << i);
		REQUIRE(i < std::size(expected));
		CHECK(std::string{names[i]} == std::string{expected[i].first});
	}

	/* the list is NUL-terminated and holds exactly the known subsystems */
	CHECK(i == std::size(expected));

	/* the two halves agree: whatever idle_get_names() offers,
	   idle_parse_name() understands as the matching single bit */
	for (i = 0; names[i] != nullptr; ++i)
		CHECK(idle_parse_name(names[i]) == (1U << i));
}

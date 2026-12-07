// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "sticker/AllowedTags.hxx"
#include "sticker/TagSticker.hxx"
#include "db/DatabasePlugin.hxx"
#include "db/Interface.hxx"
#include "db/Selection.hxx"
#include "db/Stats.hxx"
#include "db/Visitor.hxx"
#include "song/Filter.hxx"
#include "song/LightSong.hxx"
#include "tag/Mask.hxx"
#include "tag/Names.hxx"
#include "tag/Tag.hxx"
#include "tag/Type.hxx"
#include "util/RecursiveMap.hxx"

#include "MakeTag.hxx"

#include <doctest/doctest.h>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/*
 * The four MakeSongFilter() overloads, TagExists() and FilterMatches() of
 * src/sticker/TagSticker.cxx -- the place where a "sticker set artist ..."
 * command turns into a SongFilter and where that filter is then run over the
 * database.
 *
 * Two of these functions are load-bearing beyond this file, which is why they
 * are worth a fake Database:
 *
 * - MakeSongFilter(const char *, const char *) returns an *empty* filter rather
 *   than throwing for a type it does not know (src/sticker/TagSticker.cxx:52),
 *   and src/sticker/CleanupService.cxx:70 reads an empty filter as "this
 *   sticker matches nothing" and erases it.  An empty filter is therefore a
 *   return value with a side effect somewhere else.
 * - FilterMatches() is noexcept and decides by itself whether the database is
 *   touched at all: the empty check comes first (ibid.:74), before the visit
 *   which is the only thing that can report a match.
 */

namespace {

constexpr DatabasePlugin fake_database_plugin{"fake", 0, nullptr};

struct FakeSong {
	std::string uri;
	Tag tag;
};

/**
 * A Database which holds its songs in memory and answers the one query
 * FilterMatches() asks: Visit() with a selection.  Matching is left to
 * DatabaseSelection::Match() so that the production filter is what decides.
 */
class FakeDatabase final : public Database {
	std::vector<std::unique_ptr<FakeSong>> songs;

	mutable unsigned visit_count = 0;
	mutable unsigned examined_count = 0;
	mutable std::string last_uri;
	mutable bool last_recursive = false;

	[[noreturn]]
	static void Unused() {
		throw std::logic_error{"FakeDatabase: not used by these cases"};
	}

public:
	FakeDatabase() noexcept : Database{fake_database_plugin} {}

	void Add(std::string uri, Tag tag) {
		songs.push_back(std::make_unique<FakeSong>(
			FakeSong{std::move(uri), std::move(tag)}));
	}

	void ResetCounters() const noexcept {
		visit_count = examined_count = 0;
		last_uri.clear();
		last_recursive = false;
	}

	unsigned GetVisitCount() const noexcept { return visit_count; }
	unsigned GetExaminedCount() const noexcept { return examined_count; }
	std::string_view GetLastUri() const noexcept { return last_uri; }
	bool GetLastRecursive() const noexcept { return last_recursive; }

	/* virtual methods from Database */
	const LightSong *GetSong(std::string_view) const override { Unused(); }

	void ReturnSong(const LightSong *) const noexcept override {}

	void Visit(const DatabaseSelection &selection, VisitDirectory,
		   VisitSong visit_song, VisitPlaylist) const override {
		++visit_count;
		last_uri = selection.uri;
		last_recursive = selection.recursive;

		for (const auto &s : songs) {
			++examined_count;
			const LightSong light{s->uri.c_str(), s->tag};
			if (selection.Match(light))
				visit_song(light);
		}
	}

	RecursiveMap<std::string>
	CollectUniqueTags(const DatabaseSelection &,
			  std::span<const TagType>) const override { Unused(); }

	DatabaseStats GetStats(const DatabaseSelection &) const override { Unused(); }

	std::chrono::system_clock::time_point
	GetUpdateStamp() const noexcept override {
		return std::chrono::system_clock::time_point::min();
	}
};

/** The expression a full-string tag filter on this tag name is printed as. */
std::string
ExpectedExpression(std::string_view name, std::string_view value) noexcept {
	std::string e{"("};
	e += name;
	e += " == \"";
	e += value;
	e += "\")";
	return e;
}

} // namespace

/*
 * The whitelist enforced at the one place a client can actually reach through
 * it, one tag type at a time: allowed types must produce a filter on that very
 * tag, refused types must throw.  The expected text is spelled from
 * tag_item_names, so what is pinned here is that the name round-trips through
 * the filter parser (MakeSongFilter hands tag_item_names[type] to
 * SongFilter::Parse(), src/sticker/TagSticker.cxx:35, which maps it back with
 * tag_name_parse_i) -- a tag name the filter parser cannot read back would
 * make "sticker set" fail for that one tag, and the tag names are printed
 * with INFO so a change is attributable.
 */
TEST_CASE("[sticker] every allowed tag type builds a filter on that tag, the rest throw")
{
	for (unsigned i = 0; i < TAG_NUM_OF_ITEM_TYPES; ++i) {
		const TagType type = (TagType)i;
		INFO("tag type #" << i << " = " << tag_item_names[i]);

		if (sticker_allowed_tags.Test(type)) {
			const auto filter = MakeSongFilter(type, "v");
			CHECK_FALSE(filter.IsEmpty());
			CHECK(filter.ToExpression()
			      == ExpectedExpression(tag_item_names[i], "v"));
		} else
			CHECK_THROWS_AS(MakeSongFilter(type, "v"), std::runtime_error);
	}
}

/*
 * The round trip a client depends on.  "sticker filters" prints
 * SongFilter::ToExpression() (src/command/StickerCommands.cxx:274) and
 * CleanupService.cxx:68 re-parses what is stored in the sticker table, so a
 * value which cannot survive print-and-reparse is a sticker that stops
 * matching its own songs after a restart.  Quote and backslash are the only
 * characters EscapeFilterString() escapes (src/song/Escape.cxx:9), hence these
 * three values.
 */
TEST_CASE("[sticker] a tag value survives being printed as an expression and parsed back")
{
	FakeDatabase database;

	for (const char *const value : {"Killers", "Say \"Hello\"", "back\\slash"}) {
		INFO("tag value = " << value);

		const auto filter = MakeSongFilter(TAG_ARTIST, value);
		const auto printed = filter.ToExpression();

		const auto reparsed = MakeSongFilter("filter", printed.c_str());
		CHECK(reparsed.ToExpression() == printed);

		/* and both halves of that round trip still find the song which
		   carries the original value */
		database.ResetCounters();
		database.Add("a.flac", MakeTag(TAG_ARTIST, value));
		CHECK(FilterMatches(database, filter));
		database.ResetCounters();
		CHECK(FilterMatches(database, reparsed));
	}
}

/*
 * The two forms of the "filter" sticker type and what their failures look
 * like.  Note the asymmetry: the tag-name branch goes through
 * tag_name_parse_i(), so "artist" and "ARTIST" both work, while "filter" is
 * compared by StringIsEqual() (src/sticker/TagSticker.cxx:46) and "Filter" is
 * therefore not the filter type -- and not a tag name either, so it comes back
 * as an empty filter rather than an error, which CleanupService.cxx:70 reads
 * as permission to delete the sticker.
 */
TEST_CASE("[sticker] the filter type takes a whole expression, unknown types take nothing")
{
	const char *const e = "(Artist == \"Killers\")";

	CHECK(MakeSongFilter("filter", e).ToExpression() == e);

	/* the one-argument form has no tag/value syntax at all: given a single
	   argument, SongFilter::Parse() only accepts an expression and needs
	   two for "tag value" (src/song/Filter.cxx:537-550) */
	CHECK_THROWS_AS(MakeSongFilter("filter", "Artist == \"Killers\""),
			std::runtime_error);

	/* a tag name is matched ignoring case, and printed in its canonical
	   spelling */
	CHECK(MakeSongFilter("artist", "Killers").ToExpression() == e);
	CHECK(MakeSongFilter("ARTIST", "Killers").ToExpression() == e);

	/* refused or unknown types: empty filter, no exception -- and no
	   exception from MakeSongFilterNoThrow() either */
	CHECK(MakeSongFilter("Filter", e).IsEmpty());
	CHECK(MakeSongFilter("bogus", "x").IsEmpty());
	CHECK_THROWS_AS(MakeSongFilter("Comment", "x"), std::runtime_error);
	CHECK(MakeSongFilterNoThrow("Comment", "x").IsEmpty());
	CHECK(MakeSongFilterNoThrow("filter", "(nope").IsEmpty());
	CHECK_FALSE(MakeSongFilterNoThrow("artist", "Killers").IsEmpty());
}

/*
 * FilterMatches() and its caller TagExists() against a database with two
 * songs.  The visit counts are the point of this case, not decoration:
 * FilterMatches() signals a match by throwing out of the visitor
 * (src/sticker/TagSticker.cxx:79-88, whose TODO says a visitor which can stop
 * by return value would be cleaner), so a hit stops the scan and a miss does
 * not -- and an empty filter must not reach the database at all, because
 * against a real database an empty filter matches everything and would report
 * a match for a sticker which asks for nothing.
 */
TEST_CASE("[sticker] FilterMatches stops at the first match, an empty filter never visits")
{
	FakeDatabase database;
	database.Add("01.flac", MakeTag(TAG_ARTIST, "Killers",
					TAG_TITLE, "The Gates of Honor"));
	database.Add("02.flac", MakeTag(TAG_ARTIST, "Iron Maiden",
					TAG_TITLE, "The Trooper"));

	database.ResetCounters();
	CHECK(TagExists(database, TAG_ARTIST, "Killers"));
	CHECK(database.GetVisitCount() == 1);
	CHECK(database.GetExaminedCount() == 1);
	/* a tag sticker is matched against the whole database: the selection
	   FilterMatches() builds is empty-base and recursive
	   (src/sticker/TagSticker.cxx:77) */
	CHECK(database.GetLastUri().empty());
	CHECK(database.GetLastRecursive());

	database.ResetCounters();
	CHECK_FALSE(TagExists(database, TAG_TITLE, "Hallowed to be This Way"));
	CHECK(database.GetVisitCount() == 1);
	/* the miss: no way to stop early, both songs are looked at */
	CHECK(database.GetExaminedCount() == 2);

	/* an album which is absent while the artist is present: the answer is
	   still no, i.e. the filter really is per-tag rather than "any of
	   these strings appears somewhere" */
	database.ResetCounters();
	CHECK_FALSE(TagExists(database, TAG_ALBUM, "Killers"));
	CHECK(database.GetExaminedCount() == 2);

	/* ... while "albumartist" does find it, because a tag sticker asks for
	   a SongFilter and SongFilter inherits the tag fallback rules
	   (src/tag/Fallback.hxx:29) -- so an albumartist sticker covers songs
	   which only carry the plain artist tag */
	database.ResetCounters();
	CHECK(TagExists(database, TAG_ALBUM_ARTIST, "Killers"));
	CHECK(database.GetExaminedCount() == 1);

	database.ResetCounters();
	CHECK_FALSE(FilterMatches(database, SongFilter{}));
	CHECK(database.GetVisitCount() == 0);

	/* the whitelist is consulted before the database */
	database.ResetCounters();
	CHECK_THROWS_AS(TagExists(database, TAG_TRACK, "1"), std::runtime_error);
	CHECK(database.GetVisitCount() == 0);
}

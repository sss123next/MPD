// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "db/plugins/simple/DatabaseSave.hxx"
#include "db/plugins/simple/Directory.hxx"
#include "io/LineReader.hxx"

#include <doctest/doctest.h>

#include <chrono>
#include <stdexcept>
#include <string>
#include <string_view>

/*
 * Port of the meson-era gtest suite (test/TestDatabaseLoad.cxx), moved here
 * next to the area it covers.  The original had four cases and all four
 * checked nothing but throw/no-throw, which is why the tree the parser
 * produced was never examined: a parser that attached a subdirectory to the
 * wrong parent, or dropped a tag, would have passed every one of them.  The
 * four cases are kept as they were, and the rest of the file adds what the
 * grammar in src/db/plugins/simple/{DatabaseSave,DirectorySave}.cxx actually
 * promises -- the header, the format range, duplicate names, and the two
 * per-directory attributes.
 *
 * Original differences: EXPECT_NO_THROW/EXPECT_THROW -> CHECK_NOTHROW /
 * CHECK_THROWS_AS, and the load helper takes the root directory as a
 * parameter so a case can look at the result instead of throwing it away.
 * StringLineReader is the original's, unchanged (it never used gtest).
 */

namespace {

class StringLineReader final : public LineReader {
	std::string buffer;
	std::size_t position = 0;

public:
	explicit StringLineReader(std::string_view _buffer) noexcept
		:buffer(_buffer) {}

	char *ReadLine() noexcept override {
		if (position >= buffer.size())
			return nullptr;

		char *line = buffer.data() + position;
		const auto newline = buffer.find('\n', position);
		if (newline == buffer.npos) {
			position = buffer.size();
		} else {
			buffer[newline] = 0;
			position = newline + 1;
		}

		return line;
	}
};

/* ignore_config_mismatches=true: the cases here are about the grammar, not
   about this build's charset or enabled-tag list */
void
Load(Directory &root, std::string_view text, bool ignore_mismatches = true) {
	StringLineReader reader{text};
	db_load_internal(reader, root, ignore_mismatches);
}

void
Load(std::string_view text, bool ignore_mismatches = true) {
	Directory root{{}, nullptr};
	Load(root, text, ignore_mismatches);
}

constexpr std::string_view header =
	"info_begin\n"
	"format: 2\n"
	"info_end\n";

constexpr std::string_view body =
	"song_begin: a.mp3\n"
	"Title: A\n"
	"song_end\n"
	"directory: sub\n"
	"begin: sub\n"
	"song_begin: b.mp3\n"
	"Title: B\n"
	"song_end\n"
	"end: sub\n";

} // namespace

TEST_CASE("[db] Load: complete database")
{
	CHECK_NOTHROW(Load(std::string{header} + std::string{body}));
}

TEST_CASE("[db] Load: truncated root")
{
	/* the root directory has no "end:" line, so the end of file
	   after a complete song is not an error */
	CHECK_NOTHROW(Load(std::string{header} +
			   "song_begin: a.mp3\n"
			   "song_end\n"));
}

TEST_CASE("[db] Load: truncated song")
{
	CHECK_THROWS_AS(Load(std::string{header} +
			     "song_begin: a.mp3\n"
			     "Title: A\n"),
			std::runtime_error);
}

TEST_CASE("[db] Load: truncated subdirectory")
{
	CHECK_THROWS_AS(Load(std::string{header} +
			     "directory: sub\n"
			     "begin: sub\n"
			     "song_begin: b.mp3\n"
			     "song_end\n"),
			std::runtime_error);
}

TEST_CASE("[db] Load: the parsed tree matches the text")
{
	Directory root{{}, nullptr};
	Load(root, std::string{header} + std::string{body});

	REQUIRE(root.songs.size() == 1);
	const Song &a = *root.songs.begin();
	CHECK(a.filename == "a.mp3");
	REQUIRE(a.tag.GetValue(TAG_TITLE) != nullptr);
	CHECK(std::string_view{a.tag.GetValue(TAG_TITLE)} == "A");

	REQUIRE(root.children.size() == 1);
	const Directory &sub = *root.children.begin();
	CHECK(sub.path == "sub");
	CHECK(sub.parent == &root);
	/* the child must not have swallowed the root's song */
	CHECK(sub.songs.size() == 1);

	REQUIRE(sub.songs.size() == 1);
	const Song &b = *sub.songs.begin();
	CHECK(b.filename == "b.mp3");
	REQUIRE(b.tag.GetValue(TAG_TITLE) != nullptr);
	CHECK(std::string_view{b.tag.GetValue(TAG_TITLE)} == "B");
}

TEST_CASE("[db] Load: missing info_begin")
{
	CHECK_THROWS_AS(Load("format: 2\ninfo_end\n"), std::runtime_error);
	CHECK_THROWS_AS(Load(""), std::runtime_error);
}

TEST_CASE("[db] Load: format outside the supported range")
{
	/* OLDEST_DB_FORMAT is 1 and DB_FORMAT is 2
	   (src/db/plugins/simple/DatabaseSave.cxx:28-33) */
	CHECK_THROWS_AS(Load("info_begin\nformat: 0\ninfo_end\n"),
			std::runtime_error);
	CHECK_THROWS_AS(Load("info_begin\nformat: 3\ninfo_end\n"),
			std::runtime_error);
	/* both ends of the supported range must be accepted */
	CHECK_NOTHROW(Load("info_begin\nformat: 1\ninfo_end\n"));
	CHECK_NOTHROW(Load(header));
}

TEST_CASE("[db] Load: duplicate names inside one directory")
{
	CHECK_THROWS_AS(Load(std::string{header} +
			     "song_begin: a.mp3\n"
			     "song_end\n"
			     "song_begin: a.mp3\n"
			     "song_end\n"),
			std::runtime_error);

	CHECK_THROWS_AS(Load(std::string{header} +
			     "directory: sub\n"
			     "begin: sub\n"
			     "end: sub\n"
			     "directory: sub\n"
			     "begin: sub\n"
			     "end: sub\n"),
			std::runtime_error);

	/* the same name in two different directories is fine */
	CHECK_NOTHROW(Load(std::string{header} +
			   "song_begin: a.mp3\n"
			   "song_end\n"
			   "directory: sub\n"
			   "begin: sub\n"
			   "song_begin: a.mp3\n"
			   "song_end\n"
			   "end: sub\n"));
}

TEST_CASE("[db] Load: malformed header line")
{
	CHECK_THROWS_AS(Load("info_begin\nnonsense\ninfo_end\n"),
			std::runtime_error);
	CHECK_THROWS_AS(Load(std::string{header} + "garbage\n"),
			std::runtime_error);
	/* a duplicated attribute is a corruption, not something to keep */
	CHECK_THROWS_AS(Load("info_begin\nformat: 2\nmpd_version: x\n"
			     "mpd_version: y\ninfo_end\n"),
			std::runtime_error);
}

TEST_CASE("[db] Load: tag list mismatch is only ignored on request")
{
	static constexpr std::string_view text =
		"info_begin\nformat: 2\ntag: Title\ninfo_end\n";

	CHECK_NOTHROW(Load(text, true));
	/* every tag type this build enables must be listed by the file,
	   and the default build enables more than just Title */
	CHECK_THROWS_AS(Load(text, false), std::runtime_error);
}

TEST_CASE("[db] Load: directory type and mtime")
{
	Directory root{{}, nullptr};
	Load(root, std::string{header} +
		   "directory: sub\n"
		   "type: archive\n"
		   "mtime: 1000\n"
		   "begin: sub\n"
		   "end: sub\n"
		   "directory: zero\n"
		   "mtime: 0\n"
		   "begin: zero\n"
		   "end: zero\n");

	REQUIRE(root.children.size() == 2);
	auto i = root.children.begin();
	const Directory &archive = *i;
	CHECK(archive.path == "sub");
	/* DEVICE_INARCHIVE, see Directory.hxx:20 */
	CHECK(archive.device == DEVICE_INARCHIVE);
	CHECK(archive.IsReallyAFile());
	CHECK(archive.mtime == std::chrono::system_clock::from_time_t(1000));

	const Directory &zero = *++i;
	CHECK(zero.path == "zero");
	/* "mtime: 0" is skipped by the parser (DirectorySave.cxx:99-101),
	   so the attribute keeps its "unknown" value */
	CHECK(zero.mtime == std::chrono::system_clock::time_point::min());
	CHECK(zero.device == 0);
}

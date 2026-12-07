// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "db/plugins/simple/DatabaseSave.hxx"
#include "db/plugins/simple/Directory.hxx"
#include "db/plugins/simple/Song.hxx"
#include "db/DatabaseLock.hxx"
#include "io/BufferedOutputStream.hxx"
#include "io/LineReader.hxx"
#include "io/StringOutputStream.hxx"
#include "pcm/AudioFormat.hxx"
#include "song/DetachedSong.hxx"
#include "tag/Builder.hxx"

#include <doctest/doctest.h>

#include <chrono>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

/*
 * The write half of the simple database: db_save_internal() with
 * directory_save(), song_save() and tag_save().
 *
 * It had no test at all.  TestDatabaseLoad.cxx hands the parser texts written
 * by hand, so the writer and the reader were never compared -- and that is
 * precisely the failure mode a writer-only test would miss too: every
 * attribute of this format is optional, the reader reads a missing one as
 * "unknown", so a writer that stops emitting an attribute loses it silently
 * and nothing anywhere complains.  Hence the round trip below.
 *
 * Two properties of the code decide the shape of these cases:
 *
 * - The grammar has no place for Directory::directory_tags, it knows only
 *   per-song tags.  SimpleDatabase::Save() therefore calls
 *   RestoreCommonTagsRecursive() before writing
 *   (src/db/plugins/simple/SimpleDatabasePlugin.cxx:550) and extracts them
 *   again afterwards (ibid.:596).  One case pins all three steps, because a
 *   save between the two drops every tag the songs of a directory share --
 *   in practice Artist/Album/Date, for the common case of one album per
 *   directory.
 *
 * - db_save_internal() is called with the database lock released (Save()
 *   drops it after PruneEmpty()/Sort()), while building a tree needs it:
 *   Directory::CreateChild() and Directory::AddSong() assert
 *   holding_db_lock().  The database mutex is explicitly not recursive
 *   (src/db/DatabaseLock.hxx:36) and db_load_internal() takes it itself
 *   (src/db/plugins/simple/DatabaseSave.cxx:122), so MusicTree::DropLock()
 *   has to run before a round trip.
 *
 * The "info_begin" block is checked structurally rather than byte-exactly:
 * its mpd_version: line comes from the generated Version.h and its "tag:"
 * list is whatever IsTagEnabled() says for this build
 * (src/tag/Settings.cxx:7), so both differ between configurations.  The
 * round trip checks it strictly though -- a header the reader would reject
 * means mpd discards its own cache file at the next start, which is the most
 * expensive mistake this writer can make.  Everything after "info_end" is
 * configuration-free and is compared exactly.
 *
 * Tag items come out in the order they were added: unlike the meson-era
 * assumption, this Tag has no canonical ordering (src/tag/Sort.cxx sorts
 * songs, not items), and the writer relies on it.
 */

namespace {

using namespace std::chrono;

/* TestDatabaseLoad.cxx's reader, duplicated rather than shared: it sits in an
   anonymous namespace there, and a round trip needs one here */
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

[[gnu::pure]]
bool
Contains(std::string_view haystack, std::string_view needle) noexcept {
	return haystack.find(needle) != haystack.npos;
}

/* Everything after the header: the part of the file which does not depend on
   this build's version or enabled-tag list. */
std::string_view
Body(std::string_view text) noexcept {
	static constexpr std::string_view end_marker = "info_end\n";
	const auto i = text.find(end_marker);
	REQUIRE(i != text.npos);
	return text.substr(i + end_marker.size());
}

/* The "song_begin" .. "song_end" block of the one song that was saved. */
std::string
SongBlock(std::string_view text) {
	static constexpr std::string_view begin_marker = "song_begin";
	static constexpr std::string_view end_marker = "song_end\n";

	const auto begin = text.find(begin_marker);
	REQUIRE(begin != text.npos);
	const auto end = text.find(end_marker, begin);
	REQUIRE(end != text.npos);
	return std::string{text.substr(begin,
				       end + end_marker.size() - begin)};
}

/* A missing value compares as "<missing>" so that a dropped tag shows up as a
   value mismatch instead of a null-dereference. */
[[gnu::pure]]
std::string_view
TagValue(const Tag &tag, TagType type) noexcept {
	const char *value = tag.GetValue(type);
	return value != nullptr ? std::string_view{value}
			       : std::string_view{"<missing>"};
}

/*
 * TagBuilder::AddItem() silently discards an empty value and a tag type this
 * build disabled, so the values here are non-empty and never TAG_COMMENT.
 */
Tag
MakeTag(std::initializer_list<std::pair<TagType, const char *>> items,
	SignedSongTime duration = SignedSongTime::Negative(),
	bool has_playlist = false) {
	TagBuilder builder;
	for (const auto [type, value] : items)
		builder.AddItem(type, value);

	builder.SetDuration(duration);
	builder.SetHasPlaylist(has_playlist);
	return builder.Commit();
}

/*
 * A database tree, saved to a string.  The database lock is held for the
 * lifetime of the object because the mutators it calls demand it; ~Directory()
 * neither requires nor forbids the lock, so it outlives the tree.
 */
class MusicTree {
	Directory root_directory{{}, nullptr};
	std::optional<ScopeDatabaseLock> lock{std::in_place};

public:
	Directory &root = root_directory;

	MusicTree() = default;
	MusicTree(const MusicTree &) = delete;

	/*
	 * Give up the lock: db_load_internal() takes it, and it is not
	 * recursive.
	 */
	void DropLock() noexcept {
		lock.reset();
	}

	Directory &
	MakeChild(Directory &parent, std::string_view name) noexcept {
		return *parent.CreateChild(name);
	}

	/*
	 * Goes through #Song's DetachedSong constructor, which is how the
	 * update path builds songs and the only way filename/mtime/added/
	 * start_time/end_time/audio_format get filled in.
	 */
	Song &
	AddSong(Directory &parent, DetachedSong &&song) noexcept {
		auto song_ptr = std::make_unique<Song>(std::move(song), parent);
		Song &reference = *song_ptr;
		parent.AddSong(std::move(song_ptr));
		return reference;
	}

	std::string
	Save() {
		StringOutputStream sos;
		{
			BufferedOutputStream bos{sos};
			db_save_internal(bos, root);
			/* the buffer holds the tail; without this the caller
			   would see a truncated file */
			bos.Flush();
		}
		return std::move(sos).GetValue();
	}

	/*
	 * Strict load: ignore_config_mismatches=false, i.e. the header must
	 * match this build's charset and enabled-tag list.
	 */
	void
	RoundTrip(Directory &loaded) {
		DropLock();
		StringLineReader reader{Save()};
		db_load_internal(reader, loaded, false);
	}
};

/* Save one song in an otherwise empty database and return its block. */
std::string
SaveOneSong(DetachedSong &&song) {
	MusicTree tree;
	tree.AddSong(tree.root, std::move(song));
	return SongBlock(tree.Save());
}

/* The song used by the attribute and round-trip cases: every field the format
   can carry is set. */
DetachedSong
FullSong() {
	DetachedSong song{std::string{"song.mp3"},
		MakeTag({{TAG_TITLE, "Third"},
			 {TAG_ALBUM, "Album"},
			 {TAG_TRACK, "3/10"},
			 {TAG_DATE, "1978"}},
			SignedSongTime::FromMS(65000), true)};

	song.SetLastModified(system_clock::from_time_t(1000));
	song.SetAdded(system_clock::from_time_t(500));
	song.SetStartTime(SongTime::FromMS(1000));
	song.SetEndTime(SongTime::FromMS(2500));
	song.SetAudioFormat(AudioFormat{44100, SampleFormat::S16, 2});
	return song;
}

} // namespace

TEST_CASE("[db] Save: an empty database is the header alone")
{
	MusicTree tree;
	const std::string saved = tree.Save();

	CHECK(saved.starts_with("info_begin\n"));
	CHECK(Contains(saved, "\nformat: 2\n"));
	CHECK(Contains(saved, "\nfs_charset: UTF-8\n"));
	CHECK(Contains(saved, "\nmpd_version: "));
	/* a version line which is there but empty would be read back as a
	   version, so it has to carry something */
	CHECK_FALSE(Contains(saved, "mpd_version: \n"));

	CHECK(Contains(saved, "\ntag: Title\n"));
	CHECK(Contains(saved, "\ntag: Album\n"));
	/* TAG_COMMENT is masked out of global_tag_mask (src/tag/Settings.cxx:7)
	   and must not be offered to the reader */
	CHECK_FALSE(Contains(saved, "\ntag: Comment\n"));

	/* An empty root writes nothing after the header -- in particular no
	   "end:", which only a non-root directory gets, and whose absence is
	   what makes the root's "no end marker" legal to the reader. */
	CHECK(saved.ends_with("info_end\n"));
}

TEST_CASE("[db] Save: every set Song attribute reaches the file")
{
	MusicTree tree;
	Song &song = tree.AddSong(tree.root, FullSong());
	/* both are plain Song fields which the DetachedSong constructor does
	   not carry, and directory_load() sets them the same way */
	song.target = "underlying.flac";
	song.in_playlist = true;

	CHECK(SongBlock(tree.Save()) ==
	      "song_begin: song.mp3\n"
	      "Target: underlying.flac\n"
	      "Range: 1000-2500\n"
	      "Time: 65\n"
	      "Playlist: yes\n"
	      "Title: Third\n"
	      "Album: Album\n"
	      "Track: 3/10\n"
	      "Date: 1978\n"
	      "Format: 44100:16:2\n"
	      "InPlaylist: yes\n"
	      "mtime: 1000\n"
	      "added: 500\n"
	      "song_end\n");
}

TEST_CASE("[db] Save: an unset attribute stays out of the file")
{
	/* no target, no range, no duration, no playlist flag, no audio
	   format, and both time stamps left at the "unknown"
	   std::chrono::system_clock::time_point::min() */
	CHECK(SaveOneSong(DetachedSong{std::string{"bare.mp3"},
				       MakeTag({{TAG_TITLE, "Bare"}})}) ==
	      "song_begin: bare.mp3\n"
	      "Title: Bare\n"
	      "song_end\n");
}

TEST_CASE("[db] Save: Range has two shapes")
{
	{
		DetachedSong song{std::string{"start.mp3"}, Tag{}};
		song.SetStartTime(SongTime::FromMS(1000));
		CHECK(Contains(SaveOneSong(std::move(song)), "Range: 1000-\n"));
	}

	{
		DetachedSong song{std::string{"end.mp3"}, Tag{}};
		song.SetEndTime(SongTime::FromMS(2500));
		/* range_save() has no way to say "start unknown": it prints
		   the pair it was handed, and the reader has no way to tell
		   that apart either */
		CHECK(Contains(SaveOneSong(std::move(song)), "Range: 0-2500\n"));
	}

	{
		/* A range which starts and ends at zero is not written at all,
		   so this is how "no range" and "the whole file" become the
		   same thing on disk. */
		DetachedSong song{std::string{"zero.mp3"}, Tag{}};
		song.SetStartTime(SongTime::FromMS(0));
		song.SetEndTime(SongTime::FromMS(0));
		CHECK_FALSE(Contains(SaveOneSong(std::move(song)), "Range:"));
	}
}

TEST_CASE("[db] Save: directory block")
{
	MusicTree tree;

	Directory &album = tree.MakeChild(tree.root, "album");
	album.device = DEVICE_INARCHIVE;
	album.mtime = system_clock::from_time_t(1000);
	tree.AddSong(album, DetachedSong{std::string{"b.flac"},
		MakeTag({{TAG_TITLE, "Two"}}, SignedSongTime::FromMS(200000))});
	album.playlists.push_back(
		PlaylistInfo{"best.m3p", system_clock::from_time_t(2000)});

	/* a plain directory has no type and an unknown mtime, so its block is
	   the bare minimum -- and it is still written out complete, empty as
	   it is */
	tree.MakeChild(tree.root, "empty");

	Directory &listless = tree.MakeChild(tree.root, "listless");
	listless.playlists.push_back(PlaylistInfo{"no-mtime.m3p"});

	/* children, then songs, then playlists, then the end marker; children
	   come first even for the root, which is why the round-trip case
	   checks the order once */
	CHECK(Body(tree.Save()) ==
	      "directory: album\n"
	      "type: archive\n"
	      "mtime: 1000\n"
	      "begin: album\n"
	      "song_begin: b.flac\n"
	      "Time: 200\n"
	      "Title: Two\n"
	      "song_end\n"
	      "playlist_begin: best.m3p\n"
	      "mtime: 2000\n"
	      "playlist_end\n"
	      "end: album\n"
	      "directory: empty\n"
	      "begin: empty\n"
	      "end: empty\n"
	      "directory: listless\n"
	      "begin: listless\n"
	      "playlist_begin: no-mtime.m3p\n"
	      "playlist_end\n"
	      "end: listless\n");

	/* A mounted child is skipped by directory_save() ("if
	   (child.IsMount()) continue;", src/db/plugins/simple/
	   DirectorySave.cxx:80), and that branch is not worth faking from
	   here: IsMount() means mounted_database != nullptr, and the parser has
	   no line which can set it -- ahead of "begin:" it takes "mtime:" and
	   "type:" only (ibid.:96-110) and rejects anything else as
	   "Malformed line".  Mounts come from the mount table, never from a
	   cache file, so a test of that skip would forge a field rather than
	   exercise the format. */
}

TEST_CASE("[db] Save: the reader takes the file back unchanged")
{
	MusicTree tree;

	Directory &album = tree.MakeChild(tree.root, "album");
	album.device = DEVICE_INARCHIVE;
	album.mtime = system_clock::from_time_t(1000);
	tree.AddSong(album, DetachedSong{std::string{"b.flac"},
		MakeTag({{TAG_TITLE, "Two"}}, SignedSongTime::FromMS(200000))});
	album.playlists.push_back(
		PlaylistInfo{"best.m3p", system_clock::from_time_t(2000)});
	tree.MakeChild(tree.root, "empty");

	Song &root_song = tree.AddSong(tree.root, FullSong());
	root_song.target = "underlying.flac";
	root_song.in_playlist = true;

	/* the writer's order, pinned once so that the tree comparisons below
	   cannot be accused of hiding it */
	CHECK(Body(tree.Save()).starts_with("directory: album\n"));

	Directory loaded{{}, nullptr};
	tree.RoundTrip(loaded);

	REQUIRE(loaded.songs.size() == 1);
	const Song &song = *loaded.songs.begin();
	CHECK(song.filename == "song.mp3");
	CHECK(song.target == "underlying.flac");
	CHECK(song.in_playlist);
	CHECK(TagValue(song.tag, TAG_TITLE) == "Third");
	CHECK(TagValue(song.tag, TAG_ALBUM) == "Album");
	CHECK(TagValue(song.tag, TAG_TRACK) == "3/10");
	CHECK(TagValue(song.tag, TAG_DATE) == "1978");
	CHECK(song.tag.duration == SignedSongTime::FromMS(65000));
	CHECK(song.tag.has_playlist);
	CHECK(song.mtime == system_clock::from_time_t(1000));
	CHECK(song.added == system_clock::from_time_t(500));
	CHECK(song.start_time == SongTime::FromMS(1000));
	CHECK(song.end_time == SongTime::FromMS(2500));
	CHECK(song.audio_format == AudioFormat{44100, SampleFormat::S16, 2});

	REQUIRE(loaded.children.size() == 2);
	auto i = loaded.children.begin();

	const Directory &child = *i;
	CHECK(child.path == "album");
	CHECK(child.parent == &loaded);
	/* DEVICE_INARCHIVE came back from "type: archive" */
	CHECK(child.device == DEVICE_INARCHIVE);
	CHECK(child.mtime == system_clock::from_time_t(1000));
	REQUIRE(child.songs.size() == 1);
	CHECK(child.songs.begin()->filename == "b.flac");
	CHECK(TagValue(child.songs.begin()->tag, TAG_TITLE) == "Two");
	REQUIRE_FALSE(child.playlists.empty());
	CHECK(child.playlists.begin()->name == "best.m3p");
	CHECK(child.playlists.begin()->mtime ==
	      system_clock::from_time_t(2000));

	const Directory &empty = *++i;
	CHECK(empty.path == "empty");
	CHECK(empty.IsEmpty());
	CHECK(empty.device == 0);
	CHECK(empty.mtime == system_clock::time_point::min());
}

TEST_CASE("[db] Save: directory common tags must be restored first")
{
	MusicTree tree;
	Directory &album = tree.MakeChild(tree.root, "album");
	tree.AddSong(album, DetachedSong{std::string{"a.flac"},
		MakeTag({{TAG_ARTIST, "X"},
			 {TAG_ALBUM, "Y"},
			 {TAG_TITLE, "One"}},
			SignedSongTime::FromMS(200000))});
	tree.AddSong(album, DetachedSong{std::string{"b.flac"},
		MakeTag({{TAG_ARTIST, "X"},
			 {TAG_ALBUM, "Y"},
			 {TAG_TITLE, "Two"}},
			SignedSongTime::FromMS(200000))});

	album.ExtractCommonTags();
	REQUIRE(album.directory_tags != nullptr);

	/* Through the tree the extraction is invisible: the songs no longer
	   own the shared items, but GetFullTag() merges them back, which is
	   why nothing complains here. */
	const Song &first = *album.songs.begin();
	CHECK(first.tag.GetValue(TAG_ALBUM) == nullptr);
	CHECK(TagValue(first.GetFullTag(), TAG_ALBUM) == "Y");

	/* The file format has no directory-level tags, so saving the tree in
	   this state drops Artist and Album from every song of the directory:
	   not corrupted, not an error -- just gone. */
	const std::string stripped = tree.Save();
	CHECK_FALSE(Contains(stripped, "Artist: X"));
	CHECK(Body(stripped) ==
	      "directory: album\n"
	      "begin: album\n"
	      "song_begin: a.flac\n"
	      "Time: 200\n"
	      "Title: One\n"
	      "song_end\n"
	      "song_begin: b.flac\n"
	      "Time: 200\n"
	      "Title: Two\n"
	      "song_end\n"
	      "end: album\n");

	/* Hence RestoreCommonTagsRecursive() in SimpleDatabase::Save() before
	   writing (src/db/plugins/simple/SimpleDatabasePlugin.cxx:550).  The
	   shared items come back ahead of each song's own, in the order the
	   first song had them. */
	album.RestoreCommonTagsRecursive();
	CHECK(album.directory_tags == nullptr);

	const std::string restored = tree.Save();
	CHECK(Body(restored) ==
	      "directory: album\n"
	      "begin: album\n"
	      "song_begin: a.flac\n"
	      "Time: 200\n"
	      "Artist: X\n"
	      "Album: Y\n"
	      "Title: One\n"
	      "song_end\n"
	      "song_begin: b.flac\n"
	      "Time: 200\n"
	      "Artist: X\n"
	      "Album: Y\n"
	      "Title: Two\n"
	      "song_end\n"
	      "end: album\n");

	/* And re-extracting after the write (ibid.:596) is stable: the next
	   save is the same file again, which is what lets Save() wrap every
	   write in this restore/extract pair. */
	album.ExtractCommonTagsRecursive();
	album.RestoreCommonTagsRecursive();
	CHECK(album.directory_tags == nullptr);
	CHECK(tree.Save() == restored);
}

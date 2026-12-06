// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Unit tests for playlist_check_translate_song().
 *
 * Ported from the meson-era test/test_translate_song.cxx, which had not
 * been compiled since the CMake conversion.  Four production symbols are
 * defined here instead of being linked, and each of them is a real system
 * boundary rather than logic under test:
 *
 *   uri_supported_scheme()   - defined in src/ls.cxx, which belongs to the
 *                              mpd executable's source list
 *                              (src/CMakeLists.txt:54), so no library
 *                              defines it and this cannot shadow anything;
 *   GetStoragePluginByUri()  - owned by the storage_glue target, which is
 *                              deliberately NOT linked (only
 *                              storage_plugins is, for
 *                              CreateLocalStorage); the storage plugin
 *                              lookup is irrelevant here because no case
 *                              touches a storage URI;
 *   DatabaseDetachSong()     - owned by db_glue, also not linked; this is
 *                              the song database boundary, and this fake is
 *                              what lets a case say "the database holds
 *                              exactly one song";
 *   DetachedSong::LoadFile() - owned by src/SongUpdate.cxx, again part of
 *                              the mpd executable and not of the song
 *                              library, so linking the real song library is
 *                              safe; this is the decoder/filesystem
 *                              boundary.
 *
 * Everything else - Tag, DetachedSong, LightSong, the URI helpers - is the
 * real code: the meson original linked neither song nor tag and got away
 * with it, which meant it could not notice damage in either.
 */

#include "MakeTag.hxx"
#include "playlist/PlaylistSong.hxx"
#include "song/DetachedSong.hxx"
#include "SongLoader.hxx"
#include "client/IClient.hxx"
#include "tag/Builder.hxx"
#include "tag/Names.hxx"
#include "tag/Tag.hxx"
#include "util/Domain.hxx"
#include "fs/AllocatedPath.hxx"
#include "fs/Traits.hxx"
#include "ls.hxx"
#include "db/Features.hxx" // for ENABLE_DATABASE
#include "db/DatabaseSong.hxx"
#include "storage/Registry.hxx"
#include "storage/StorageInterface.hxx"
#include "storage/plugins/LocalStorage.hxx"
#include "time/ChronoUtil.hxx"

#include <doctest/doctest.h>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

constexpr auto music_directory = PATH_LITERAL("/music");

/* Set by ScopeStorage for the duration of one test case; TestClient has to
   name a Storage from GetStorage() and it is constructed inside the case,
   after the storage already exists. */
Storage *current_storage;

constexpr std::string_view uri1 = "/foo/bar.ogg";
constexpr std::string_view uri2 = "foo/bar.ogg";

Tag
MakeTag1a()
{
	return MakeTag(TAG_ARTIST, "artist_a1", TAG_TITLE, "title_a1",
		       TAG_ALBUM, "album_a1");
}

Tag
MakeTag1b()
{
	return MakeTag(TAG_ARTIST, "artist_b1", TAG_TITLE, "title_b1",
		       TAG_COMMENT, "comment_b1");
}

Tag
MakeTag1c()
{
	return MakeTag(TAG_ARTIST, "artist_b1", TAG_TITLE, "title_b1",
		       TAG_COMMENT, "comment_b1", TAG_ALBUM, "album_a1");
}

Tag
MakeTag2a()
{
	return MakeTag(TAG_ARTIST, "artist_a2", TAG_TITLE, "title_a2",
		       TAG_ALBUM, "album_a2");
}

Tag
MakeTag2b()
{
	return MakeTag(TAG_ARTIST, "artist_b2", TAG_TITLE, "title_b2",
		       TAG_COMMENT, "comment_b2");
}

Tag
MakeTag2c()
{
	return MakeTag(TAG_ARTIST, "artist_b2", TAG_TITLE, "title_b2",
		       TAG_COMMENT, "comment_b2", TAG_ALBUM, "album_a2");
}

} // namespace

bool
uri_supported_scheme(std::string_view uri) noexcept
{
	return uri.starts_with("http://");
}

const StoragePlugin *
GetStoragePluginByUri(std::string_view) noexcept
{
	/* dummy symbol: no test case here resolves a storage URI */
	return nullptr;
}

DetachedSong
DatabaseDetachSong(const Database &, const Storage *,
		   const std::string_view uri)
{
	if (uri == uri2)
		return DetachedSong(uri, MakeTag2a());

	throw std::runtime_error("No such song");
}

bool
DetachedSong::LoadFile(Path path)
{
	if (path.ToUTF8() == uri1) {
		SetTag(MakeTag1a());
		return true;
	}

	return false;
}

namespace {

class TestClient final : public IClient {
public:
	/* virtual methods from class IClient */
	void AllowFile(Path) const override {
		/* always fail, so a SongLoader with a non-nullptr
		   Client pointer will be regarded "insecure", while one with
		   client==nullptr will allow all files */
		throw std::runtime_error{"foo"};
	}

#ifdef ENABLE_DATABASE
	const Database *GetDatabase() const noexcept override {
		return reinterpret_cast<const Database *>(this);
	}

	Storage *GetStorage() const noexcept override {
		return ::current_storage;
	}
#endif // ENABLE_DATABASE
};

/**
 * Replaces the gtest fixture's SetUp()/TearDown(): the storage exists for
 * exactly one test case, and an exception in a case cannot leak it.
 */
class ScopeStorage final {
	std::unique_ptr<Storage> storage;

public:
	ScopeStorage() {
		storage = CreateLocalStorage(Path::FromFS(music_directory));
		current_storage = storage.get();
	}

	~ScopeStorage() {
		current_storage = nullptr;
	}

	ScopeStorage(const ScopeStorage &) = delete;
	ScopeStorage &operator=(const ScopeStorage &) = delete;

	[[gnu::pure]]
	Storage *Get() const noexcept {
		return storage.get();
	}
};

std::string
ToString(const Tag &tag)
{
	std::string result;

	if (!tag.duration.IsNegative())
		result.append(std::to_string(tag.duration.ToMS()));

	for (const auto &item : tag) {
		result.push_back('|');
		result.append(tag_item_names[item.type]);
		result.push_back('=');
		result.append(item.value);
	}

	return result;
}

std::string
ToString(const DetachedSong &song)
{
	std::string result{song.GetURI()};
	result.push_back('|');

	if (!IsNegative(song.GetLastModified()))
		result.append(std::to_string(std::chrono::system_clock::to_time_t(song.GetLastModified())));

	result.push_back('|');

	if (song.GetStartTime().IsPositive())
		result.append(std::to_string(song.GetStartTime().ToMS()));

	result.push_back('-');

	if (song.GetEndTime().IsPositive())
		result.append(std::to_string(song.GetEndTime().ToMS()));

	result.push_back('|');

	result.append(ToString(song.GetTag()));

	return result;
}

} // namespace

TEST_CASE("[playlist] TranslateSong: AbsoluteURI")
{
	ScopeStorage scope;

	DetachedSong song1("http://example.com/foo.ogg");
	auto se = ToString(song1);
	const SongLoader loader(nullptr, nullptr);
	CHECK(playlist_check_translate_song(song1, "/ignored", loader));
	CHECK_EQ(se, ToString(song1));
}

TEST_CASE("[playlist] TranslateSong: Insecure")
{
	ScopeStorage scope;

	/* illegal because secure=false */
	DetachedSong song1(uri1);
	TestClient client;
	const SongLoader loader{client};
	CHECK(!playlist_check_translate_song(song1, {}, loader));
}

TEST_CASE("[playlist] TranslateSong: Secure")
{
	ScopeStorage scope;

	DetachedSong song1(uri1, MakeTag1b());
	auto se = ToString(DetachedSong(uri1, MakeTag1c()));

	const SongLoader loader(nullptr, nullptr);
	CHECK(playlist_check_translate_song(song1, "/ignored", loader));
	CHECK_EQ(se, ToString(song1));
}

TEST_CASE("[playlist] TranslateSong: InDatabase")
{
	ScopeStorage scope;

	const SongLoader loader(reinterpret_cast<const Database *>(1),
				scope.Get());

	DetachedSong song1("doesntexist");
	CHECK(!playlist_check_translate_song(song1, {}, loader));

	DetachedSong song2(uri2, MakeTag2b());
	auto se = ToString(DetachedSong(uri2, MakeTag2c()));
	CHECK(playlist_check_translate_song(song2, {}, loader));
	CHECK_EQ(se, ToString(song2));

	DetachedSong song3("/music/foo/bar.ogg", MakeTag2b());
	se = ToString(DetachedSong(uri2, MakeTag2c()));
	CHECK(playlist_check_translate_song(song3, {}, loader));
	CHECK_EQ(se, ToString(song3));
}

TEST_CASE("[playlist] TranslateSong: Relative")
{
	ScopeStorage scope;

	const Database &db = *reinterpret_cast<const Database *>(1);
	const SongLoader secure_loader(&db, scope.Get());

	TestClient client;
	const SongLoader insecure_loader{client, &db, scope.Get()};

	/* map to music_directory */
	DetachedSong song1("bar.ogg", MakeTag2b());
	auto se = ToString(DetachedSong(uri2, MakeTag2c()));
	CHECK(playlist_check_translate_song(song1, "/music/foo",
					    insecure_loader));
	CHECK_EQ(se, ToString(song1));

	/* illegal because secure=false */
	DetachedSong song2("bar.ogg", MakeTag2b());
	CHECK(!playlist_check_translate_song(song2, "/foo",
					     insecure_loader));

	/* legal because secure=true */
	DetachedSong song3("bar.ogg", MakeTag1b());
	se = ToString(DetachedSong(uri1, MakeTag1c()));
	CHECK(playlist_check_translate_song(song3, "/foo", secure_loader));
	CHECK_EQ(se, ToString(song3));

	/* relative to http:// */
	DetachedSong song4("bar.ogg", MakeTag2a());
	se = ToString(DetachedSong("http://example.com/foo/bar.ogg",
				   MakeTag2a()));
	CHECK(playlist_check_translate_song(song4, "http://example.com/foo",
					    insecure_loader));
	CHECK_EQ(se, ToString(song4));
}

TEST_CASE("[playlist] TranslateSong: DotSegments")
{
	ScopeStorage scope;

	/* New case: the meson original never joined a base URI with a
	   path containing "..", so UriSquashDotSegments() was not covered
	   here at all.  The joined URI has to come out as
	   /music/foo/bar.ogg, which the storage then maps back to the
	   relative URI the fake database actually holds. */
	const SongLoader loader(reinterpret_cast<const Database *>(1),
				scope.Get());

	DetachedSong song1("x/../foo/bar.ogg", MakeTag2b());
	auto se = ToString(DetachedSong(uri2, MakeTag2c()));
	CHECK(playlist_check_translate_song(song1, "/music", loader));
	CHECK_EQ(se, ToString(song1));
}

TEST_CASE("[playlist] TranslateSong: Backslash")
{
	ScopeStorage scope;

	const SongLoader loader(reinterpret_cast<const Database *>(1),
				scope.Get());

	DetachedSong song1("foo\\bar.ogg", MakeTag2b());
#ifdef _WIN32
	/* on Windows, all backslashes are converted to slashes in
	   relative paths from playlists */
	auto se = ToString(DetachedSong(uri2, MakeTag2c()));
	CHECK(playlist_check_translate_song(song1, {}, loader));
	CHECK_EQ(se, ToString(song1));
#else
	/* backslash only supported on Windows */
	CHECK(!playlist_check_translate_song(song1, {}, loader));
#endif
}

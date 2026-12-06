// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_DETACHED_SONG_HXX
#define MPD_DETACHED_SONG_HXX

#include "tag/Tag.hxx"
#include "pcm/AudioFormat.hxx"
#include "Chrono.hxx"
#include "time/ChronoUtil.hxx"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>

struct LightSong;
class Path;
class SongArena;

/**
 * A stand-alone description of a song, that is, it manages all
 * pointers.  It is called "detached" because it is usually a copy of
 * a #Song (or #LightSong) instance that was detached from the
 * database.
 *
 * URI strings are stored as \c const\ char* and may be either
 * heap-owned (duplicated via \c strdup) or owned by a \c SongArena.
 * The #arena member says which one it is, so that the destructor
 * frees only heap-owned strings and #Destroy() returns arena objects
 * to their arena.  This design allows placement-new into contiguous
 * mmap'd blocks for bulk operations without per-song heap
 * fragmentation.
 */
class DetachedSong {
	/**
	 * An UTF-8-encoded URI referring to the song file.  This can
	 * be one of:
	 *
	 * - an absolute URL with a scheme
	 *   (e.g. "http://example.com/foo.mp3")
	 *
	 * - an absolute file name
	 *
	 * - a file name relative to the music directory
	 *
	 * When not owned by an arena, this points to a \c malloc'd
	 * buffer owned by this object (freed in the destructor).
	 * When owned by an arena, it points into the arena's mmap'd
	 * block which outlives this object.
	 *
	 * May be \c nullptr only if the object was moved-from.
	 */
	const char *uri;

	/**
	 * The "real" URI, the one to be used for opening the
	 * resource.  If \c nullptr or empty, then #uri shall be
	 * used.
	 *
	 * Same ownership semantics as #uri.
	 */
	const char *real_uri;

	/**
	 * The #SongArena whose memory this object occupies, or null if
	 * it was allocated by \c new.  #Destroy() returns the object to
	 * whoever gave it to us, which spares its owner the guesswork
	 * about where it came from.
	 */
	SongArena *arena = nullptr;

	/**
	 * If true, the destructor frees #uri and #real_uri via
	 * \c std::free.  When false, the strings are owned by a
	 * #SongArena and must not be freed.
	 */
	bool owns_uri;

	Tag tag;

	/**
	 * The time stamp of the last file modification.  A negative
	 * value means that this is unknown/unavailable.
	 */
	std::chrono::system_clock::time_point mtime =
		std::chrono::system_clock::time_point::min();

	/**
	 * The time stamp when the file was added to db. A negative
	 * value means that this is unknown/unavailable.
	 */
	std::chrono::system_clock::time_point added =
		std::chrono::system_clock::time_point::min();

	/**
	 * Start of this sub-song within the file.
	 */
	SongTime start_time = SongTime::zero();

	/**
	 * End of this sub-song within the file.
	 * Unused if zero.
	 */
	SongTime end_time = SongTime::zero();

	/**
	 * The audio format of the song, if given by the decoder
	 * plugin.  May be undefined if unknown.
	 */
	AudioFormat audio_format = AudioFormat::Undefined();

	/**
	 * Duplicate a string via \c strdup.  Returns \c nullptr if
	 * the input is \c nullptr or empty.
	 */
	[[gnu::malloc]]
	static const char *StrDup(const char *src) noexcept {
		if (src == nullptr || *src == '\0')
			return nullptr;
		return strdup(src);
	}

	/**
	 * Duplicate a \c std::string_view into a malloc'd buffer.
	 * Returns \c nullptr for empty input.
	 */
	[[gnu::malloc]]
	static const char *StrDup(std::string_view src) noexcept {
		if (src.empty())
			return nullptr;
		auto *p = (char *)std::malloc(src.size() + 1);
		if (p) [[likely]] {
			std::memcpy(p, src.data(), src.size());
			p[src.size()] = '\0';
		}
		return p;
	}

public:
	/**
	 * Construct from a C string.  The string is duplicated
	 * internally.
	 */
	explicit DetachedSong(const char *_uri) noexcept
		:uri(StrDup(_uri)),
		 real_uri(nullptr),
		 owns_uri(true) {}

	/**
	 * Construct from a string view.  The string is duplicated
	 * internally.
	 */
	explicit DetachedSong(std::string_view _uri) noexcept
		:uri(StrDup(_uri)),
		 real_uri(nullptr),
		 owns_uri(true) {}

	/**
	 * Default constructor.  Creates a minimal DetachedSong with
	 * no URI (null pointers, owns_uri=false).  This is intended
	 * for use by SongArena: after default-constructing in an
	 * arena slot via placement new, call SetUriFromArena() and
	 * the various setters to populate the object.
	 */
	DetachedSong() noexcept
		:uri(nullptr), real_uri(nullptr), owns_uri(false) {}

	/**
	 * Construct from an rvalue std::string.  The string is
	 * duplicated internally (the original is not modified).
	 */
	explicit DetachedSong(std::string &&_uri) noexcept
		:uri(StrDup(_uri)),
		 real_uri(nullptr),
		 owns_uri(true) {}

	template<typename U>
	DetachedSong(U &&_uri, Tag &&_tag) noexcept
		:uri(StrDup(std::string_view(std::forward<U>(_uri)))),
		 real_uri(nullptr),
		 owns_uri(true),
		 tag(std::move(_tag)) {}

	/**
	 * Copy data from a #LightSong instance.  Usually, you should
	 * call DatabaseDetachSong() instead, which initializes
	 * #real_uri properly using Storage::MapUTF8().
	 */
	explicit DetachedSong(const LightSong &other) noexcept;

	/**
	 * Destructor.  Frees #uri and #real_uri if owned.
	 */
	~DetachedSong() noexcept {
		if (owns_uri) {
			std::free(const_cast<char *>(uri));
			std::free(const_cast<char *>(real_uri));
		}
	}

	/**
	 * Release a song which was created by \c new or by
	 * #SongArena::Construct(), running its destructor and returning
	 * its memory to whoever provided it.  Does nothing if \a song is
	 * null.
	 */
	static void Destroy(DetachedSong *song) noexcept;

	// ---- copy and move ----

	/**
	 * Copy constructor.  Duplicates all strings.
	 */
	explicit DetachedSong(const DetachedSong &other) noexcept
		:uri(StrDup(other.uri)),
		 real_uri(StrDup(other.real_uri)),
		 owns_uri(true),
		 tag(other.tag),
		 mtime(other.mtime),
		 added(other.added),
		 start_time(other.start_time),
		 end_time(other.end_time),
		 audio_format(other.audio_format) {}

	/**
	 * Move constructor.  Transfers string ownership; the source
	 * is left with null pointers and owns_uri=false.
	 */
	DetachedSong(DetachedSong &&other) noexcept
		:uri(std::exchange(other.uri, nullptr)),
		 real_uri(std::exchange(other.real_uri, nullptr)),
		 arena(std::exchange(other.arena, nullptr)),
		 owns_uri(std::exchange(other.owns_uri, false)),
		 tag(std::move(other.tag)),
		 mtime(other.mtime),
		 added(other.added),
		 start_time(other.start_time),
		 end_time(other.end_time),
		 audio_format(other.audio_format) {}

	/**
	 * Copy assignment is deleted (use move assignment).
	 */
	DetachedSong &operator=(const DetachedSong &) = delete;

	/**
	 * Move assignment.  Frees current strings if owned,
	 * then transfers ownership from \a other.
	 */
	DetachedSong &operator=(DetachedSong &&other) noexcept {
		if (owns_uri) {
			std::free(const_cast<char *>(uri));
			std::free(const_cast<char *>(real_uri));
		}
		uri = std::exchange(other.uri, nullptr);
		real_uri = std::exchange(other.real_uri, nullptr);
		arena = std::exchange(other.arena, nullptr);
		owns_uri = std::exchange(other.owns_uri, false);
		tag = std::move(other.tag);
		mtime = other.mtime;
		added = other.added;
		start_time = other.start_time;
		end_time = other.end_time;
		audio_format = other.audio_format;
		return *this;
	}

	// ---- conversions ----

	[[gnu::pure]]
	explicit operator LightSong() const noexcept;

	// ---- accessors ----

	[[gnu::pure]]
	std::string_view GetURI() const noexcept {
		return uri != nullptr ? std::string_view(uri) : std::string_view();
	}

	template<typename T>
	void SetURI(T &&_uri) noexcept {
		if (arena != nullptr) [[unlikely]] {
			/* #real_uri points into arena memory which the
			   destructor must not free, so duplicate it now
			   that this object claims its strings */
			real_uri = StrDup(HasRealURI()
					  ? std::string_view(real_uri)
					  : std::string_view());
		} else if (owns_uri)
			std::free(const_cast<char *>(uri));

		uri = StrDup(std::string_view(std::forward<T>(_uri)));
		owns_uri = true;
	}

	/**
	 * Does this object have a "real" URI different from the
	 * displayed URI?
	 */
	[[gnu::pure]]
	bool HasRealURI() const noexcept {
		return real_uri != nullptr && *real_uri != '\0';
	}

	/**
	 * Returns "real" URI (#real_uri) and falls back to just
	 * GetURI().
	 */
	[[gnu::pure]]
	std::string_view GetRealURI() const noexcept {
		if (HasRealURI())
			return std::string_view(real_uri);
		return GetURI();
	}

	template<typename T>
	void SetRealURI(T &&_uri) noexcept {
		if (arena != nullptr) [[unlikely]] {
			/* as in SetURI(): #uri is arena memory and has
			   to become a heap copy before we own it */
			uri = StrDup(GetURI());
		} else if (owns_uri)
			std::free(const_cast<char *>(real_uri));

		real_uri = StrDup(std::string_view(std::forward<T>(_uri)));
		owns_uri = true;
	}

	/**
	 * Returns true if both objects refer to the same physical
	 * song.
	 */
	[[gnu::pure]]
	bool IsSame(const DetachedSong &other) const noexcept {
		return GetURI() == other.GetURI() &&
			start_time == other.start_time &&
			end_time == other.end_time;
	}

	[[gnu::pure]]
	bool IsURI(std::string_view other_uri) const noexcept {
		return GetURI() == other_uri;
	}

	[[gnu::pure]]
	bool IsRealURI(std::string_view other_uri) const noexcept {
		return GetRealURI() == other_uri;
	}

	[[gnu::pure]]
	bool IsRemote() const noexcept;

	[[gnu::pure]]
	bool IsFile() const noexcept {
		return !IsRemote();
	}

	[[gnu::pure]]
	bool IsAbsoluteFile() const noexcept;

	[[gnu::pure]]
	bool IsInDatabase() const noexcept;

	const Tag &GetTag() const noexcept {
		return tag;
	}

	Tag &WritableTag() noexcept {
		return tag;
	}

	void SetTag(const Tag &_tag) noexcept {
		tag = Tag(_tag);
	}

	void SetTag(Tag &&_tag) noexcept {
		tag = std::move(_tag);
	}

	void MoveTagFrom(DetachedSong &&other) noexcept {
		tag = std::move(other.tag);
	}

	/**
	 * Similar to MoveTagFrom(), but move only the #TagItem
	 * array.
	 */
	void MoveTagItemsFrom(DetachedSong &&other) noexcept {
		tag.MoveItemsFrom(std::move(other.tag));
	}

	std::chrono::system_clock::time_point GetLastModified() const noexcept {
		return mtime;
	}

	void SetLastModified(std::chrono::system_clock::time_point _value) noexcept {
		mtime = _value;
	}

	std::chrono::system_clock::time_point GetAdded() const noexcept {
		return IsNegative(added)
			? mtime
			: added;
	}

	void SetAdded(std::chrono::system_clock::time_point _value) noexcept {
		added = _value;
	}

	SongTime GetStartTime() const noexcept {
		return start_time;
	}

	void SetStartTime(SongTime _value) noexcept {
		start_time = _value;
	}

	SongTime GetEndTime() const noexcept {
		return end_time;
	}

	void SetEndTime(SongTime _value) noexcept {
		end_time = _value;
	}

	[[gnu::pure]]
	SignedSongTime GetDuration() const noexcept;

	const AudioFormat &GetAudioFormat() const noexcept {
		return audio_format;
	}

	void SetAudioFormat(const AudioFormat &src) noexcept {
		audio_format = src;
	}

	/**
	 * Update the #tag and #mtime.
	 *
	 * Throws on error.
	 *
	 * @return true on success
	 */
	bool Update();

	/**
	 * Load #tag and #mtime from a local file.
	 *
	 * Throws on error.
	 */
	bool LoadFile(Path path);

	// ---- friendship for arena integration ----

	/**
	 * Make @a arena_ the owner of this object and of #uri and
	 * #real_uri, which the caller has already written into its
	 * memory.  Used by #SongArena::Construct().  The arena keeps
	 * them alive until #Destroy() is called.
	 */
	void SetUriFromArena(SongArena &arena_,
			     const char *_uri, const char *_real_uri) noexcept {
		if (owns_uri) {
			std::free(const_cast<char *>(uri));
			std::free(const_cast<char *>(real_uri));
		}
		uri = _uri;
		real_uri = _real_uri;
		arena = &arena_;
		owns_uri = false;
	}
};

#endif

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "song/DetachedSong.hxx"
#include "song/LightSong.hxx"
#include "song/SongArena.hxx"
#include "uri/Extract.hxx"
#include "fs/Traits.hxx"

void
DetachedSong::Destroy(DetachedSong *song) noexcept
{
	if (song == nullptr)
		return;

	if (song->arena != nullptr) {
		/* the destructor releases the heap allocations the Tag
		   may hold, so it has to run before the slot is
		   recycled */
		song->~DetachedSong();
		song->arena->Free(song);
	} else
		delete song;
}

DetachedSong::DetachedSong(const LightSong &other) noexcept
	:uri(StrDup(other.GetURI())),
	 real_uri((other.real_uri != nullptr && *other.real_uri != '\0')
		  ? StrDup(other.real_uri) : nullptr),
	 owns_uri(true),
	 tag(other.tag),
	 mtime(other.mtime),
	 added(other.added),
	 start_time(other.start_time),
	 end_time(other.end_time),
	 audio_format(other.audio_format) {}

DetachedSong::operator LightSong() const noexcept
{
	LightSong result(uri != nullptr ? uri : "", tag);
	result.directory = nullptr;
	result.real_uri = HasRealURI() ? real_uri : nullptr;
	result.mtime = mtime;
	result.added = added;
	result.start_time = start_time;
	result.end_time = end_time;
	return result;
}

bool
DetachedSong::IsRemote() const noexcept
{
	return UriHasScheme(GetRealURI());
}

bool
DetachedSong::IsAbsoluteFile() const noexcept
{
	return PathTraitsUTF8::IsAbsolute(GetRealURI());
}

bool
DetachedSong::IsInDatabase() const noexcept
{
	/* here, we use GetURI() and not GetRealURI() because
	   GetRealURI() is never relative */

	return !PathTraitsUTF8::IsAbsoluteOrHasScheme(GetURI());
}

SignedSongTime
DetachedSong::GetDuration() const noexcept
{
	SongTime a = start_time, b = end_time;
	if (!b.IsPositive()) {
		if (tag.duration.IsNegative())
			return tag.duration;

		b = SongTime(tag.duration);
	}

	return {b - a};
}

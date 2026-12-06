// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "MakeTag.hxx"
#include "song/TagSongFilter.hxx"
#include "song/LightSong.hxx"
#include "tag/Type.hxx"
#include "lib/icu/Init.hxx"

#include <doctest/doctest.h>

static bool
InvokeFilter(const TagSongFilter &f, const Tag &tag) noexcept
{
	return f.Match(LightSong("dummy", tag));
}

TEST_CASE("[song] TagSongFilter: Basic")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_TITLE,
		{"needle", false, false, StringFilter::Position::FULL, false},
	};

	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "needle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "foo", TAG_TITLE, "needle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "needle", TAG_TITLE, "foo")));
	CHECK(InvokeFilter(f, MakeTag(TAG_ARTIST, "foo", TAG_TITLE, "needle", TAG_ALBUM, "bar")));

	CHECK(!InvokeFilter(f, MakeTag()));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "foo")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "foo", TAG_TITLE, "bar")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "foo", TAG_ARTIST, "needle")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "FOOneedleBAR")));
}

/**
 * Test with empty string.  This matches tags where the given tag type
 * does not exist.
 */
TEST_CASE("[song] TagSongFilter: Empty")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_TITLE,
		{"", false, false, StringFilter::Position::FULL, false},
	};

	CHECK(InvokeFilter(f, MakeTag()));

	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "foo")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "foo", TAG_TITLE, "bar")));
}

TEST_CASE("[song] TagSongFilter: Substring")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_TITLE,
		{"needle", false, false, StringFilter::Position::ANYWHERE, false},
	};

	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "needle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "needleBAR")));
	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "FOOneedle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "FOOneedleBAR")));

	CHECK(!InvokeFilter(f, MakeTag()));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "eedle")));
}

TEST_CASE("[song] TagSongFilter: Startswith")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_TITLE,
		{"needle", false, false, StringFilter::Position::PREFIX, false},
	};

	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "needle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "needleBAR")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "FOOneedle")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "FOOneedleBAR")));

	CHECK(!InvokeFilter(f, MakeTag()));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "eedle")));
}

TEST_CASE("[song] TagSongFilter: Negated")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_TITLE,
		{"needle", false, false, StringFilter::Position::FULL, true},
	};

	CHECK(InvokeFilter(f, MakeTag()));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "needle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "foo")));
}

/**
 * Combine the "Empty" and "Negated" tests.
 */
TEST_CASE("[song] TagSongFilter: EmptyNegated")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_TITLE,
		{"", false, false, StringFilter::Position::FULL, true},
	};

	CHECK(!InvokeFilter(f, MakeTag()));
	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "foo")));
}

/**
 * Negation with multiple tag values.
 */
TEST_CASE("[song] TagSongFilter: MultiNegated")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_TITLE,
		{"needle", false, false, StringFilter::Position::FULL, true},
	};

	CHECK(InvokeFilter(f, MakeTag(TAG_TITLE, "foo", TAG_TITLE, "bar")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "needle", TAG_TITLE, "bar")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_TITLE, "foo", TAG_TITLE, "needle")));
}

/**
 * Check whether fallback tags work, e.g. AlbumArtist falls back to
 * just Artist if there is no AlbumArtist.
 */
TEST_CASE("[song] TagSongFilter: Fallback")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_ALBUM_ARTIST,
		{"needle", false, false, StringFilter::Position::FULL, false},
	};

	CHECK(InvokeFilter(f, MakeTag(TAG_ALBUM_ARTIST, "needle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_ARTIST, "needle")));

	CHECK(!InvokeFilter(f, MakeTag()));
	CHECK(!InvokeFilter(f, MakeTag(TAG_ALBUM_ARTIST, "foo")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_ARTIST, "foo")));

	/* no fallback, thus the Artist tag isn't used and this must
	   be a mismatch */
	CHECK(!InvokeFilter(f, MakeTag(TAG_ARTIST, "needle", TAG_ALBUM_ARTIST, "foo")));
}

/**
 * Combine the "Empty" and "Fallback" tests.
 */
TEST_CASE("[song] TagSongFilter: EmptyFallback")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_ALBUM_ARTIST,
		{"", false, false, StringFilter::Position::FULL, false},
	};

	CHECK(InvokeFilter(f, MakeTag()));

	CHECK(!InvokeFilter(f, MakeTag(TAG_ALBUM_ARTIST, "foo")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_ARTIST, "foo")));
}

/**
 * Combine the "Negated" and "Fallback" tests.
 */
TEST_CASE("[song] TagSongFilter: NegatedFallback")
{
	ScopeIcuInit icu;
	const TagSongFilter f{
		TAG_ALBUM_ARTIST,
		{"needle", false, false, StringFilter::Position::FULL, true},
	};

	CHECK(InvokeFilter(f, MakeTag()));
	CHECK(InvokeFilter(f, MakeTag(TAG_ALBUM_ARTIST, "foo")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_ALBUM_ARTIST, "needle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_ARTIST, "foo")));
	CHECK(!InvokeFilter(f, MakeTag(TAG_ARTIST, "needle")));
	CHECK(InvokeFilter(f, MakeTag(TAG_ARTIST, "needle", TAG_ALBUM_ARTIST, "foo")));
}

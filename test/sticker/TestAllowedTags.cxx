// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "sticker/AllowedTags.hxx"
#include "tag/Names.hxx"
#include "tag/Settings.hxx"
#include "tag/Type.hxx"

#include <doctest/doctest.h>

#include <iterator>
#include <span>

/*
 * sticker_allowed_tags is a whitelist a client can see: "stickertypes"
 * advertises exactly these tag names (src/command/StickerCommands.cxx:523), and
 * every other sticker command refuses a type outside it (ibid.:244, :356, and
 * src/sticker/TagSticker.cxx:32).  Membership is therefore not a detail but the
 * protocol surface, and it costs: checking whether a tag sticker still has a
 * match runs a SongFilter over the whole database
 * (src/sticker/TagSticker.cxx:72-90, whose own TODO says the visit cannot be
 * stopped early), so each accepted type is a full scan a client may ask for.
 *
 * The list lives in src/sticker/AllowedTags.cxx, behind no configuration flag
 * and no #ifdef, so the cases below are the only thing standing between a
 * one-line edit there and a changed protocol.
 */

namespace {

/* The list of src/sticker/AllowedTags.cxx, spelled out. */
constexpr TagType Allowed[] = {
	TAG_ARTIST,
	TAG_ALBUM,
	TAG_ALBUM_ARTIST,
	TAG_TITLE,
	TAG_GENRE,
	TAG_COMPOSER,
	TAG_PERFORMER,
	TAG_CONDUCTOR,
	TAG_WORK,
	TAG_ENSEMBLE,
	TAG_LOCATION,
	TAG_LABEL,
	TAG_MUSICBRAINZ_ARTISTID,
	TAG_MUSICBRAINZ_ALBUMID,
	TAG_MUSICBRAINZ_ALBUMARTISTID,
	TAG_MUSICBRAINZ_RELEASETRACKID,
	TAG_MUSICBRAINZ_WORKID,
};

[[gnu::pure]]
constexpr bool
IsListed(TagType type, std::span<const TagType> list) noexcept {
	for (const TagType i : list)
		if (i == type)
			return true;
	return false;
}

/* TagMask has no popcount (only Test()/TestAny(), src/tag/Mask.hxx:67-73), and
   Test() is constexpr, so counting the set bits is this loop. */
[[gnu::pure]]
constexpr unsigned
CountSet(TagMask mask) noexcept {
	unsigned count = 0;
	for (unsigned i = 0; i < TAG_NUM_OF_ITEM_TYPES; ++i)
		if (mask.Test((TagType)i))
			++count;
	return count;
}

} // namespace

/*
 * Two assertions which together leave no room to edit the list silently.
 * Test() must agree with the spelled-out list for every tag type this build
 * knows at all, so a newly added type has to be added here too rather than
 * joining the protocol unnoticed -- and the number of set bits must equal the
 * length of that list, which is what keeps a duplicated entry in the list from
 * passing unnoticed: Test() cannot tell a list with a duplicate from one
 * without, the count can.  TagArrayToMask() asserts on its own side too
 * (src/sticker/AllowedTags.cxx:36), but an assert is gone in a release build
 * and this one is not.
 */
TEST_CASE("[sticker] the allow list holds exactly its own tags")
{
	static_assert(std::size(Allowed) == 17);

	for (unsigned i = 0; i < TAG_NUM_OF_ITEM_TYPES; ++i) {
		const TagType type = (TagType)i;
		INFO("tag type #" << i << " = " << tag_item_names[i]);
		CHECK(sticker_allowed_tags.Test(type) == IsListed(type, Allowed));
	}

	CHECK(CountSet(sticker_allowed_tags) == std::size(Allowed));
}

/*
 * The refusals which are worth naming, and why.  Track/Disc/Date/OriginalDate
 * identify a position inside a release rather than a work, so a sticker keyed
 * on them could not survive a re-tag anyway; Comment is not merely refused
 * here, it is masked out of every tag operation this build performs
 * (src/tag/Settings.cxx:7).  Note that the MusicBrainz list skips
 * MUSICBRAINZ_TRACKID and MUSICBRAINZ_RELEASEGROUPID while carrying the other
 * five -- that asymmetry is in the list on purpose and is what the case above
 * pins down.
 */
TEST_CASE("[sticker] positions, comments and the unlisted MusicBrainz ids are refused")
{
	for (const TagType type : {TAG_TRACK, TAG_DISC, TAG_DATE, TAG_ORIGINAL_DATE,
				   TAG_COMMENT, TAG_MUSICBRAINZ_TRACKID,
				   TAG_MUSICBRAINZ_RELEASEGROUPID})
		CHECK_FALSE(sticker_allowed_tags.Test(type));
}

/*
 * "stickertypes" prints the intersection of this mask with the response tag
 * mask (src/command/StickerCommands.cxx:517-526), whereas the sticker commands
 * themselves test this mask alone.  A type in here but not in global_tag_mask
 * would therefore be accepted by "sticker set artist ..." and yet never be
 * advertised -- the list and the build configuration would disagree about the
 * protocol, in the one direction a client cannot work around.
 */
TEST_CASE("[sticker] every allowed tag is a tag this build enables at all")
{
	for (unsigned i = 0; i < TAG_NUM_OF_ITEM_TYPES; ++i)
		if (sticker_allowed_tags.Test((TagType)i)) {
			INFO("tag type #" << i << " = " << tag_item_names[i]);
			CHECK(global_tag_mask.Test((TagType)i));
		}
}

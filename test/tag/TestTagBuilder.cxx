// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "tag/Builder.hxx"
#include "tag/Tag.hxx"

#include <fmt/format.h>

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using std::string_view_literals::operator""sv;

namespace {

/**
 * Tag::GetValue() returns a #const char*, which doctest compares by address
 * unless DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING is defined, and a null
 * pointer is what a missing or a discarded value looks like.
 */
constexpr std::string_view
ToStringView(const char *p) noexcept
{
	return p != nullptr ? std::string_view{p} : "<null>"sv;
}

} // namespace

static std::size_t
CountItems(const Tag &tag) noexcept
{
	std::size_t n = 0;
	for([[maybe_unused]] const auto &item : tag)
		++n;
	return n;
}

TEST_CASE("[tag] TagBuilder: MAX_ITEMS is enforced")
{
	TagBuilder builder;
	for (std::size_t i = 0; i < TagBuilder::MAX_ITEMS + 100; ++i)
		builder.AddItem(TAG_ARTIST, fmt::format("{}", i));

	const Tag tag = builder.Commit();
	CHECK(CountItems(tag) == TagBuilder::MAX_ITEMS);

	/* additional items are discarded, even ones that would fit into
	   another tag */
	TagBuilder builder2{tag};
	builder2.AddItem(TAG_TITLE, "foo");
	const Tag tag2 = builder2.Commit();
	CHECK(CountItems(tag2) == TagBuilder::MAX_ITEMS);
	CHECK(tag2.GetValue(TAG_TITLE) == nullptr);
}

TEST_CASE("[tag] TagBuilder: MAX_VALUE_LENGTH is enforced")
{
	constexpr std::size_t max = TagBuilder::MAX_VALUE_LENGTH;

	TagBuilder builder;
	builder.AddItem(TAG_TITLE, std::string(max + 100, 'a'));

	/* a 2-byte UTF-8 sequence crossing the limit */
	const std::string artist = std::string(max - 1, 'b') + "\xc3\xa4";
	builder.AddItem(TAG_ARTIST, artist);

	/* a 4-byte UTF-8 sequence crossing the limit */
	const std::string album = std::string(max - 2, 'c') + "\xf0\x9f\x8e\xb5";
	builder.AddItem(TAG_ALBUM, album);

	const Tag tag = builder.Commit();
	/* the truncated value must end at a character boundary, so the last
	   incomplete sequence is dropped whole */
	CHECK(ToStringView(tag.GetValue(TAG_TITLE)) == std::string(max, 'a'));
	CHECK(ToStringView(tag.GetValue(TAG_ARTIST))
	      == std::string_view{artist}.substr(0, max - 1));
	CHECK(ToStringView(tag.GetValue(TAG_ALBUM))
	      == std::string_view{album}.substr(0, max - 2));
}

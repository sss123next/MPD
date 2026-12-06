// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Unit tests for class IcyMetaDataParser.
 */

/* include the .cxx file to get access to internal functions */
#include "tag/IcyMetaDataParser.cxx"
#include "lib/icu/Converter.hxx" // for HAVE_ICU_CONVERTER

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <string_view>
#include <utility>

using std::string_view_literals::operator""sv;

#ifdef HAVE_ICU_CONVERTER

static std::unique_ptr<Tag>
icy_parse_tag(std::string_view p) noexcept
{
	return icy_parse_tag(nullptr, p);
}

#endif

TEST_CASE("[tag] IcyMetaDataParser: Basic")
{
	/* The sentinel expected title #EMPTY means the parser must
	   produce a tag with no items at all: icy_add_item() drops an
	   empty value, and TagBuilder::AddItem() would drop it too.

	   The meson-era test read tag.num_items and tag.items[0]
	   directly; those fields are private now (#Tag::GetNumItems() and
	   #Tag::begin()), so the same three checks (item count, item
	   type, item value) are written against the accessors. */
	static constexpr std::string_view EMPTY = "EMPTY";

	static constexpr std::pair<std::string_view, std::string_view> cases[] = {
		{"foo=bar;"sv, EMPTY},
		{"StreamTitle='foo bar'"sv, "foo bar"sv},
		{"StreamTitle='foo bar';"sv, "foo bar"sv},
		{"StreamTitle='foo\"bar';"sv, "foo\"bar"sv},
		{"StreamTitle='foo=bar';"sv, "foo=bar"sv},
		{"a=b;StreamTitle='foo';"sv, "foo"sv},
		{"a=;StreamTitle='foo';"sv, "foo"sv},
		{"a=b;StreamTitle='foo';c=d"sv, "foo"sv},
		{"a=b;StreamTitle='foo'"sv, "foo"sv},
		{"a='b;c';StreamTitle='foo;bar'"sv, "foo;bar"sv},
		{"a='b'c';StreamTitle='foo'bar'"sv, "foo'bar"sv},
		{"StreamTitle='fo'o'b'ar';a='b'c'd'"sv, "fo'o'b'ar"sv},
		/* not new: an empty value, and an empty value which must
		   not stop the parser from reading the next item */
		{"StreamTitle='';"sv, EMPTY},
		{"StreamTitle='';StreamTitle='x';"sv, "x"sv},
	};

	for (const auto &[input, expected] : cases) {
		INFO(input);
		const auto tag = icy_parse_tag(input);
		REQUIRE(tag != nullptr);

		if (expected == EMPTY) {
			CHECK(tag->IsEmpty());
			continue;
		}

		REQUIRE(tag->GetNumItems() == 1);
		const TagItem &item = *tag->begin();
		CHECK_EQ(item.type, TAG_TITLE);
		const std::string actual{item.value};
		CHECK_EQ(actual, std::string{expected});
	}
}

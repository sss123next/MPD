// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "tag/MixRampParser.hxx"
#include "tag/MixRampInfo.hxx"

#include <doctest/doctest.h>

#include <string_view>

using std::string_view_literals::operator""sv;

/*
 * The meson reference (test/tag/meson.build before 174a842fc) compiled
 * src/tag/MixRampParser.cxx into this executable to avoid a dependency on
 * the tag library.  That library has owned the file ever since
 * (src/tag/CMakeLists.txt), so it is linked here instead: compiling the same
 * translation unit twice would define every function in it twice.
 */

namespace {

/**
 * doctest compares a #const char* by address unless
 * DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING is defined, so text comparisons
 * go through #std::string_view.  A null pointer becomes "<null>" instead of
 * the undefined behaviour a #std::string_view would show it as.
 */
constexpr std::string_view
ToStringView(const char *p) noexcept
{
	return p != nullptr ? std::string_view{p} : "<null>"sv;
}

} // namespace

TEST_CASE("[tag] MixRamp: the tag parser")
{
	MixRampInfo info;
	CHECK_FALSE(info.IsDefined());
	CHECK(info.GetStart() == nullptr);
	CHECK(info.GetEnd() == nullptr);

	/* an unrelated tag must not define anything */
	CHECK_FALSE(ParseMixRampTag(info, "foo", "bar"));
	CHECK_FALSE(info.IsDefined());
	CHECK(info.GetStart() == nullptr);
	CHECK(info.GetEnd() == nullptr);

	CHECK(ParseMixRampTag(info, "mixramp_start", "foo"));
	CHECK(info.IsDefined());
	CHECK(ToStringView(info.GetStart()) == "foo");
	CHECK(info.GetEnd() == nullptr);

	/* the tag name is case-insensitive */
	CHECK(ParseMixRampTag(info, "MIXRAMP_START", "bar"));
	CHECK(info.IsDefined());
	CHECK(ToStringView(info.GetStart()) == "bar");
	CHECK(info.GetEnd() == nullptr);

	CHECK(ParseMixRampTag(info, "mixramp_end", "abc"));
	CHECK(info.IsDefined());
	CHECK(ToStringView(info.GetStart()) == "bar");
	CHECK(ToStringView(info.GetEnd()) == "abc");

	CHECK(ParseMixRampTag(info, "MIXRAMP_END", "def"));
	CHECK(info.IsDefined());
	CHECK(ToStringView(info.GetStart()) == "bar");
	CHECK(ToStringView(info.GetEnd()) == "def");
}

TEST_CASE("[tag] MixRamp: the Vorbis comment parser")
{
	MixRampInfo info;
	CHECK_FALSE(info.IsDefined());
	CHECK(info.GetStart() == nullptr);
	CHECK(info.GetEnd() == nullptr);

	/* a Vorbis comment with another key must not define anything */
	CHECK_FALSE(ParseMixRampVorbis(info, "foo=bar"));
	CHECK_FALSE(info.IsDefined());
	CHECK(info.GetStart() == nullptr);
	CHECK(info.GetEnd() == nullptr);

	CHECK(ParseMixRampVorbis(info, "mixramp_start=foo"));
	CHECK(info.IsDefined());
	CHECK(ToStringView(info.GetStart()) == "foo");
	CHECK(info.GetEnd() == nullptr);

	CHECK(ParseMixRampVorbis(info, "MIXRAMP_START=bar"));
	CHECK(info.IsDefined());
	CHECK(ToStringView(info.GetStart()) == "bar");
	CHECK(info.GetEnd() == nullptr);

	CHECK(ParseMixRampVorbis(info, "mixramp_end=abc"));
	CHECK(info.IsDefined());
	CHECK(ToStringView(info.GetStart()) == "bar");
	CHECK(ToStringView(info.GetEnd()) == "abc");

	CHECK(ParseMixRampVorbis(info, "MIXRAMP_END=def"));
	CHECK(info.IsDefined());
	CHECK(ToStringView(info.GetStart()) == "bar");
	CHECK(ToStringView(info.GetEnd()) == "def");
}

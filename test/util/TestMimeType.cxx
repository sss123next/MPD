// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "util/MimeType.hxx"

#include <doctest/doctest.h>

TEST_CASE("MimeType: base")
{
	CHECK(GetMimeTypeBase("") == "");
	CHECK(GetMimeTypeBase(";") == "");
	CHECK(GetMimeTypeBase("foo") == "foo");
	CHECK(GetMimeTypeBase("foo/bar") == "foo/bar");
	CHECK(GetMimeTypeBase("foo/bar;") == "foo/bar");
	CHECK(GetMimeTypeBase("foo/bar; x=y") == "foo/bar");
	CHECK(GetMimeTypeBase("foo/bar;x=y") == "foo/bar");
}

TEST_CASE("MimeType: parameters")
{
	CHECK(ParseMimeTypeParameters("").empty());
	CHECK(ParseMimeTypeParameters("foo/bar").empty());
	CHECK(ParseMimeTypeParameters("foo/bar;").empty());
	CHECK(ParseMimeTypeParameters("foo/bar;garbage").empty());
	CHECK(ParseMimeTypeParameters("foo/bar; garbage").empty());

	auto p = ParseMimeTypeParameters("foo/bar;a=b");
	CHECK_FALSE(p.empty());
	CHECK(p["a"] == "b");
	CHECK(p.size() == 1u);

	p = ParseMimeTypeParameters("foo/bar; a=b;c;d=e ; f=g ");
	CHECK_FALSE(p.empty());
	CHECK(p["a"] == "b");
	CHECK(p["d"] == "e");
	CHECK(p["f"] == "g");
	CHECK(p.size() == 3u);
}

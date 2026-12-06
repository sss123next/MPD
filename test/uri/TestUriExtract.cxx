// SPDX-License-Identifier: BSD-2-Clause
// Copyright CM4all GmbH
// author: Max Kellermann <max.kellermann@ionos.com>

#include "uri/Extract.hxx"

#include <doctest/doctest.h>

#include <string_view>

using std::string_view_literals::operator""sv;

/* The gtest original also carried host_and_port and query_string columns that
   no assertion ever read; uri/Extract.hxx has no accessor returning either, so
   the columns are gone. */
static constexpr struct {
	const char *uri;
	const char *path;
} uri_tests[] = {
	{ "http://foo/bar", "/bar" },
	{ "https://foo/bar", "/bar" },
	{ "http://foo:8080/bar", "/bar" },
	{ "http://foo", nullptr },
	{ "http://foo/bar?a=b", "/bar?a=b" },
	{ "whatever-scheme://foo/bar?a=b", "/bar?a=b" },
	{ "//foo/bar", "/bar" },
	{ "//foo", nullptr },
	{ "/bar?a=b", "/bar?a=b" },
	{ "bar?a=b", "bar?a=b" },
};

TEST_CASE("UriExtract: path including query and fragment")
{
	for (const auto &i : uri_tests) {
		INFO("uri: " << i.uri);
		const auto result = UriPathQueryFragment(i.uri);
		if (i.path == nullptr)
			CHECK(result.data() == nullptr);
		else
			CHECK(result == i.path);
	}
}

TEST_CASE("UriExtract: suffix")
{
	CHECK(UriGetSuffix("/foo/bar").data() == (const char *)nullptr);
	CHECK(UriGetSuffix("/foo.jpg/bar").data() == (const char *)nullptr);
	CHECK(UriGetSuffix("/foo/bar.jpg") == "jpg"sv);
	CHECK(UriGetSuffix("/foo.png/bar.jpg") == "jpg"sv);
	CHECK(UriGetSuffix(".jpg").data() == (const char *)nullptr);
	CHECK(UriGetSuffix("/foo/.jpg").data() == (const char *)nullptr);

	/* eliminate the query string */
	CHECK(UriGetSuffix("http://example.com/foo/bar.jpg?query_string") == "jpg"sv);

	/* eliminate the fragment */
	CHECK(UriGetSuffix("http://example.com/foo/bar.jpg#frag") == "jpg"sv);
	CHECK(UriGetSuffix("http://example.com/foo/bar#.jpg").data()
	      == (const char *)nullptr);
	CHECK(UriGetSuffix("http://example.com/foo/bar?x#.jpg").data()
	      == (const char *)nullptr);

	/* local file names may contain '#' */
	CHECK(UriGetSuffix("/foo/bar#1.jpg") == "jpg"sv);
	CHECK(UriGetSuffix("foo/#bar.jpg") == "jpg"sv);
}

TEST_CASE("UriExtract: origin")
{
	CHECK(UriGetOrigin("http://example.com/"sv) == "http://example.com"sv);
	CHECK(UriGetOrigin("http://example.com/foo/bar"sv)
	      == "http://example.com"sv);
	CHECK(UriGetOrigin("https://example.com:8080/foo"sv)
	      == "https://example.com:8080"sv);
	CHECK(UriGetOrigin("smb://user:pass@server/share"sv)
	      == "smb://user:pass@server"sv);
	CHECK(UriGetOrigin("http://[::1]:6600/foo"sv)
	      == "http://[::1]:6600"sv);

	/* no path */
	CHECK(UriGetOrigin("http://example.com"sv) == "http://example.com"sv);

	/* the authority also ends at a query string or fragment */
	CHECK(UriGetOrigin("http://example.com?x=1"sv) == "http://example.com"sv);
	CHECK(UriGetOrigin("http://example.com#frag"sv) == "http://example.com"sv);
	CHECK(UriGetOrigin("http://example.com:80?x=/y"sv)
	      == "http://example.com:80"sv);
	CHECK(UriGetOrigin("http://example.com#/x"sv) == "http://example.com"sv);
	CHECK(UriGetOrigin("http://example.com/?x#y"sv) == "http://example.com"sv);

	/* protocol-relative URI */
	CHECK(UriGetOrigin("//example.com/foo"sv) == "//example.com"sv);

	/* the result points into the given string -- this one compares
	   addresses on purpose, and doctest's default for two const char *
	   operands is exactly that */
	constexpr std::string_view uri = "http://example.com/foo"sv;
	CHECK(UriGetOrigin(uri).data() == uri.data());

	/* views which are not null-terminated */
	CHECK(UriGetOrigin(uri.substr(0, 14)) == "http://example"sv);

	/* no scheme/authority: null result */
	CHECK(UriGetOrigin(""sv).data() == nullptr);
	CHECK(UriGetOrigin("foo"sv).data() == nullptr);
	CHECK(UriGetOrigin("foo/bar"sv).data() == nullptr);
	CHECK(UriGetOrigin("/foo/bar"sv).data() == nullptr);
	CHECK(UriGetOrigin("http:"sv).data() == nullptr);
	CHECK(UriGetOrigin("http://"sv).data() == nullptr);
	CHECK(UriGetOrigin("http:///foo"sv).data() == nullptr);
	CHECK(UriGetOrigin("file:///foo"sv).data() == nullptr);
}

TEST_CASE("UriExtract: scheme")
{
	CHECK(UriHasScheme("http://foo/bar"));
	CHECK(UriGetScheme("http://foo/bar") == "http"sv);
	CHECK(UriGetScheme("smb://user:pass@server/share") == "smb"sv);

	CHECK_FALSE(UriHasScheme("foo/bar"));
	CHECK(UriGetScheme("foo/bar").empty());
	CHECK_FALSE(UriHasScheme("/foo/bar"));
	CHECK(UriGetScheme("/foo/bar").empty());

	/* a colon alone is not a scheme separator */
	CHECK_FALSE(UriHasScheme("http:/foo"));
	CHECK(UriGetScheme("http:/foo").empty());
}

TEST_CASE("UriExtract: after scheme")
{
	CHECK(UriAfterScheme("http://foo/bar") == "foo/bar"sv);

	/* protocol-relative */
	CHECK(UriAfterScheme("//foo/bar") == "foo/bar"sv);

	CHECK(UriAfterScheme("foo/bar").data() == nullptr);
	/* an empty authority is not a location */
	CHECK(UriAfterScheme("http:///foo").data() == nullptr);
	CHECK(UriAfterScheme("http://").data() == nullptr);
}

TEST_CASE("UriExtract: relative path")
{
	CHECK(UriIsRelativePath("foo/bar"));
	CHECK(UriIsRelativePath("foo"));
	CHECK_FALSE(UriIsRelativePath("/foo"));
	CHECK_FALSE(UriIsRelativePath("http://foo/bar"));
}

TEST_CASE("UriExtract: path excludes query and fragment")
{
	CHECK(UriGetPath("http://foo/bar?a=b") == "/bar"sv);
	CHECK(UriGetPath("http://foo/bar#frag") == "/bar"sv);
	CHECK(UriGetPath("http://foo/bar") == "/bar"sv);

	/* without a scheme the query has to stay: a local file name may
	   contain a question mark */
	CHECK(UriGetPath("/bar?a=b") == "/bar?a=b"sv);
}

TEST_CASE("UriExtract: fragment")
{
	CHECK(std::string_view{UriGetFragment("http://example.com/foo#bar")} == "bar");

	/* a '#' with nothing behind it is an empty fragment, which is not the
	   same as having no fragment at all */
	CHECK(UriGetFragment("http://example.com/foo#") != nullptr);
	CHECK(std::string_view{UriGetFragment("http://example.com/foo#")}.empty());

	CHECK(UriGetFragment("http://example.com/foo") == nullptr);
}

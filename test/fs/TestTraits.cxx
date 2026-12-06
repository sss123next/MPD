// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "fs/Traits.hxx"

#include <doctest/doctest.h>

#include <string_view>

using std::string_view_literals::operator""sv;

/* doctest compares two const char* BY ADDRESS unless
   DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING is defined (the char* overload of
   eq is only compiled under that define), but here we need the value.  The
   wrapper deliberately does not turn nullptr into a meaningful string: if
   Relative() regressed into returning nullptr, the comparison must fail
   rather than invoke undefined behaviour on strlen(NULL) -- with this marker
   it fails and prints "<null>".  We do not enable the global define either:
   it would silently change the meaning of every pointer comparison in the
   suite, and some cases (see "no copy") are precisely about the address. */
static std::string_view
ToStringView(const char *p) noexcept
{
	return p != nullptr ? std::string_view{p} : "<null>"sv;
}

TEST_CASE("[fs] PathTraitsUTF8::Relative (pointer overload)")
{
	/* equal paths: empty result */
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo", "/foo")) == "");
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo", "/foo/")) == "");
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo", "/foo///")) == "");

	/* the separator is not part of the result */
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo", "/foo/bar")) == "bar");
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo", "/foo///bar")) == "bar");
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo", "/foo/bar/baz")) == "bar/baz");
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo", "/foo/bar/")) == "bar/");

	/* the base may end with a separator */
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo/", "/foo/bar")) == "bar");
	CHECK(ToStringView(PathTraitsUTF8::Relative("/foo/", "/foo/")) == "");

	/* the root */
	CHECK(ToStringView(PathTraitsUTF8::Relative("/", "/foo")) == "foo");
	CHECK(ToStringView(PathTraitsUTF8::Relative("/", "/")) == "");

	/* a URI is just a path for the WebDAV storage plugin */
	CHECK(ToStringView(PathTraitsUTF8::Relative("http://example.com/dav",
						   "http://example.com/dav/foo/bar"))
	      == "foo/bar");

	/* mismatch: the prefix ends in the middle of a name */
	CHECK(PathTraitsUTF8::Relative("/foo", "/foobar") == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo", "/foo.bar") == nullptr);

	/* mismatch: different paths */
	CHECK(PathTraitsUTF8::Relative("/foo", "/bar") == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo", "/fo") == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo", "") == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo/bar", "/foo") == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo/", "/foo") == nullptr);

	/* the comparison is case sensitive */
	CHECK(PathTraitsUTF8::Relative("/foo", "/FOO/bar") == nullptr);
}

TEST_CASE("[fs] PathTraitsUTF8::Relative (string_view overload)")
{
	/* equal paths: an empty but NOT null result -- checking data() is the
	   only way here to verify the two are distinguished by data() and not
	   by empty() */
	auto result = PathTraitsUTF8::Relative("/foo"sv, "/foo"sv);
	CHECK(result.data() != nullptr);
	CHECK(result == ""sv);

	result = PathTraitsUTF8::Relative("/foo"sv, "/foo///"sv);
	CHECK(result.data() != nullptr);
	CHECK(result == ""sv);

	CHECK(PathTraitsUTF8::Relative("/foo"sv, "/foo/bar"sv) == "bar"sv);
	CHECK(PathTraitsUTF8::Relative("/foo"sv, "/foo///bar"sv) == "bar"sv);
	CHECK(PathTraitsUTF8::Relative("/foo"sv, "/foo/bar/baz"sv) == "bar/baz"sv);
	CHECK(PathTraitsUTF8::Relative("/foo/"sv, "/foo/bar"sv) == "bar"sv);
	CHECK(PathTraitsUTF8::Relative("/"sv, "/foo"sv) == "foo"sv);

	/* mismatch: nullptr */
	CHECK(PathTraitsUTF8::Relative("/foo"sv, "/foobar"sv).data() == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo"sv, "/bar"sv).data() == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo"sv, "/fo"sv).data() == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo"sv, ""sv).data() == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo/"sv, "/foo"sv).data() == nullptr);

	/* a view without a terminating null: only the characters inside the
	   view count */
	constexpr std::string_view path = "/foo/bar/baz"sv;
	CHECK(PathTraitsUTF8::Relative("/foo"sv, path.substr(0, 8)) == "bar"sv);
	CHECK(PathTraitsUTF8::Relative("/foo"sv, path.substr(0, 4)) == ""sv);
	CHECK(PathTraitsUTF8::Relative("/foo"sv, path.substr(0, 3)).data() == nullptr);
	CHECK(PathTraitsUTF8::Relative("/foo/bar"sv, path.substr(0, 5)).data() == nullptr);

	/* and the base may be part of a longer string */
	CHECK(PathTraitsUTF8::Relative(path.substr(0, 4), "/foo/x"sv) == "x"sv);
	CHECK(PathTraitsUTF8::Relative(path.substr(0, 4), "/foo/bar"sv) == "bar"sv);
}

TEST_CASE("[fs] PathTraitsUTF8::Relative with an empty base")
{
	/* an empty base matches any relative path, which is returned
	   unchanged */
	CHECK(ToStringView(PathTraitsUTF8::Relative("", "foo")) == "foo");
	CHECK(ToStringView(PathTraitsUTF8::Relative("", "foo/bar")) == "foo/bar");
	CHECK(ToStringView(PathTraitsUTF8::Relative("", "foo/")) == "foo/");
	CHECK(ToStringView(PathTraitsUTF8::Relative("", "./foo")) == "./foo");
	CHECK(ToStringView(PathTraitsUTF8::Relative("", "../foo")) == "../foo");
	CHECK(ToStringView(PathTraitsUTF8::Relative("", "")) == "");

	/* the result points INSIDE the string that was passed -- no copy is
	   made.  Here the address comparison is what we want, so no
	   ToStringView() */
	const char *const path = "foo/bar";
	CHECK((const void *) PathTraitsUTF8::Relative("", path)
	      == (const void *) path);

	/* absolute paths do not match */
	CHECK(PathTraitsUTF8::Relative("", "/") == nullptr);
	CHECK(PathTraitsUTF8::Relative("", "/foo") == nullptr);
	CHECK(PathTraitsUTF8::Relative("", "//foo") == nullptr);

	/* a null base is treated as empty */
	CHECK(ToStringView(PathTraitsUTF8::Relative(std::string_view{}, "foo")) == "foo");
	CHECK(PathTraitsUTF8::Relative(std::string_view{}, "/foo") == nullptr);
}

TEST_CASE("[fs] PathTraitsUTF8::Relative with an empty base (string_view)")
{
	CHECK(PathTraitsUTF8::Relative(""sv, "foo"sv) == "foo"sv);
	CHECK(PathTraitsUTF8::Relative(""sv, "foo/bar"sv) == "foo/bar"sv);
	CHECK(PathTraitsUTF8::Relative(""sv, "./foo"sv) == "./foo"sv);
	CHECK(PathTraitsUTF8::Relative(""sv, "../foo"sv) == "../foo"sv);

	/* empty but not null matches too */
	auto result = PathTraitsUTF8::Relative(""sv, ""sv);
	CHECK(result.data() != nullptr);
	CHECK(result == ""sv);

	/* the result refers to the string that was passed (no copy) */
	constexpr std::string_view path = "foo/bar/baz"sv;
	result = PathTraitsUTF8::Relative(""sv, path);
	CHECK(result.data() == path.data());
	CHECK(result.size() == path.size());

	/* views without a terminating null */
	CHECK(PathTraitsUTF8::Relative(""sv, path.substr(0, 3)) == "foo"sv);
	CHECK(PathTraitsUTF8::Relative(""sv, path.substr(4)) == "bar/baz"sv);

	/* absolute paths do not match */
	CHECK(PathTraitsUTF8::Relative(""sv, "/"sv).data() == nullptr);
	CHECK(PathTraitsUTF8::Relative(""sv, "/foo"sv).data() == nullptr);
	CHECK(PathTraitsUTF8::Relative(""sv, "//foo"sv).data() == nullptr);

	/* a null base is treated as empty */
	CHECK(PathTraitsUTF8::Relative(std::string_view{}, "foo"sv) == "foo"sv);
	CHECK(PathTraitsUTF8::Relative(std::string_view{}, "/foo"sv).data() == nullptr);
}

TEST_CASE("[fs] PathTraitsUTF8::IsValidFilename (pointer overload)")
{
	CHECK(PathTraitsUTF8::IsValidFilename("foo"));
	CHECK(PathTraitsUTF8::IsValidFilename("foo.mp3"));
	CHECK(PathTraitsUTF8::IsValidFilename(" "));
	CHECK(PathTraitsUTF8::IsValidFilename("\xc3\xa4"));

	/* names starting with dots are special only when they consist of
	   exactly one or two dots */
	CHECK(PathTraitsUTF8::IsValidFilename(".foo"));
	CHECK(PathTraitsUTF8::IsValidFilename("..foo"));
	CHECK(PathTraitsUTF8::IsValidFilename("..."));
	CHECK(PathTraitsUTF8::IsValidFilename("foo."));
	CHECK(PathTraitsUTF8::IsValidFilename("foo.."));

	/* empty */
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename(""));

	/* special names */
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("."));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename(".."));

	/* separators */
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("/"));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("/foo"));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("foo/"));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("foo/bar"));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("./"));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("../foo"));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("foo/.."));
}

TEST_CASE("[fs] PathTraitsUTF8::IsValidFilename (string_view overload)")
{
	CHECK(PathTraitsUTF8::IsValidFilename("foo"sv));
	CHECK(PathTraitsUTF8::IsValidFilename("foo.mp3"sv));
	CHECK(PathTraitsUTF8::IsValidFilename(".foo"sv));
	CHECK(PathTraitsUTF8::IsValidFilename("..foo"sv));
	CHECK(PathTraitsUTF8::IsValidFilename("..."sv));

	/* empty */
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename(""sv));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename(std::string_view{}));

	/* special names */
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("."sv));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename(".."sv));

	/* separators */
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("/"sv));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("/foo"sv));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("foo/"sv));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("foo/bar"sv));

	/* embedded NULs are what the const char* overload cannot see at all:
	   for it, "foo\0" simply is "foo" */
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("\0"sv));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("foo\0"sv));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("foo\0bar"sv));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename("\0foo"sv));

	/* views without a terminating null: only the characters inside the
	   view count */
	constexpr std::string_view foo_bar = "foo/bar"sv;
	CHECK(PathTraitsUTF8::IsValidFilename(foo_bar.substr(0, 3)));
	CHECK(PathTraitsUTF8::IsValidFilename(foo_bar.substr(4)));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename(foo_bar.substr(0, 4)));

	constexpr std::string_view dotdot_foo = "..foo"sv;
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename(dotdot_foo.substr(0, 1)));
	CHECK_FALSE(PathTraitsUTF8::IsValidFilename(dotdot_foo.substr(0, 2)));
	CHECK(PathTraitsUTF8::IsValidFilename(dotdot_foo.substr(0, 3)));
}

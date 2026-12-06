// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "fs/Path.hxx"
#include "fs/AllocatedPath.hxx"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using std::string_view_literals::operator""sv;

/*
 * Why the wrappers below.
 *
 * The meson reference (test/fs/TestPath.cxx before 174a842fc) compared the
 * results with EXPECT_STREQ, i.e. by value, while these functions return
 * either path_char* (Relative/GetSuffix/GetExtension, may be nullptr) or an
 * AllocatedPath (GetBase/GetDirectoryName/WithSuffix, whose null value is an
 * empty string, so c_str() is always safe).
 *
 * Without DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING, doctest compares two
 * const char* BY ADDRESS, so a bare == would turn "returned bar" into
 * "returned the very same address".  Values are therefore compared as UTF-8:
 * ToUTF8() yields std::string on both platforms (an identity on Linux, a
 * conversion on Windows) and the literals here are ASCII, so the comparison
 * means exactly what EXPECT_STREQ meant.  ToUTF8() must not be called on
 * nullptr, so the wrapper returns a marker for it -- otherwise a regression
 * that returned nullptr instead of "def" would be undefined behaviour
 * instead of a failing test.
 */
static std::string
ToUtf8(Path::const_pointer path) noexcept
{
	return path != nullptr ? Path::FromFS(path).ToUTF8() : std::string{"<null>"};
}

TEST_CASE("[fs] Path: basic operations")
{
	CHECK(Path{nullptr}.IsNull());
	CHECK_FALSE(Path::FromFS(PATH_LITERAL("")).IsNull());
	CHECK(Path::FromFS(PATH_LITERAL("")).length() == 0U);
	CHECK(Path::FromFS(PATH_LITERAL("foo")).length() == 3U);
	CHECK(Path::FromFS(PATH_LITERAL("foo")).ToUTF8() == "foo");
}

TEST_CASE("[fs] Path::GetBase")
{
	CHECK(Path::FromFS(PATH_LITERAL("")).GetBase().ToUTF8() == "");
	CHECK(Path::FromFS(PATH_LITERAL("foo")).GetBase().ToUTF8() == "foo");
	CHECK(Path::FromFS(PATH_LITERAL("./foo")).GetBase().ToUTF8() == "foo");
	CHECK(Path::FromFS(PATH_LITERAL("../foo")).GetBase().ToUTF8() == "foo");
	CHECK(Path::FromFS(PATH_LITERAL("foo/bar")).GetBase().ToUTF8() == "bar");
	CHECK(Path::FromFS(PATH_LITERAL("/foo/bar")).GetBase().ToUTF8() == "bar");
}

TEST_CASE("[fs] PathTraitsUTF8::GetBase (string_view)")
{
	CHECK(PathTraitsUTF8::GetBase(""sv) == ""sv);
	CHECK(PathTraitsUTF8::GetBase("foo"sv) == "foo"sv);
	CHECK(PathTraitsUTF8::GetBase("foo/bar"sv) == "bar"sv);
	CHECK(PathTraitsUTF8::GetBase("/foo/bar"sv) == "bar"sv);
	CHECK(PathTraitsUTF8::GetBase("foo/"sv) == ""sv);
}

TEST_CASE("[fs] Path::GetDirectoryName")
{
	/* when there is no directory, the base is "." */
	CHECK(Path::FromFS(PATH_LITERAL("")).GetDirectoryName().ToUTF8() == ".");
	CHECK(Path::FromFS(PATH_LITERAL("foo")).GetDirectoryName().ToUTF8() == ".");
	CHECK(Path::FromFS(PATH_LITERAL("./foo")).GetDirectoryName().ToUTF8() == ".");
	CHECK(Path::FromFS(PATH_LITERAL("../foo")).GetDirectoryName().ToUTF8() == "..");
	CHECK(Path::FromFS(PATH_LITERAL("foo/bar")).GetDirectoryName().ToUTF8() == "foo");
	CHECK(Path::FromFS(PATH_LITERAL("/foo/bar")).GetDirectoryName().ToUTF8() == "/foo");
	CHECK(Path::FromFS(PATH_LITERAL("/foo/")).GetDirectoryName().ToUTF8() == "/foo");
	CHECK(Path::FromFS(PATH_LITERAL("/foo/bar/baz")).GetDirectoryName().ToUTF8()
	      == "/foo/bar");
}

TEST_CASE("[fs] Path::Relative")
{
	/* nullptr if other does not start with base */
	CHECK(Path::FromFS(PATH_LITERAL("foo"))
		      .Relative(Path::FromFS(PATH_LITERAL("")))
	      == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/bar"))
		      .Relative(Path::FromFS(PATH_LITERAL("/foo/bar")))
	      == nullptr);

	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo"))
			     .Relative(Path::FromFS(PATH_LITERAL("/foo/bar"))))
	      == "bar");
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo/"))
			     .Relative(Path::FromFS(PATH_LITERAL("/foo/bar"))))
	      == "bar");
	/* collapsed separators do not disturb it */
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo"))
			     .Relative(Path::FromFS(PATH_LITERAL("/foo///bar"))))
	      == "bar");
	/* other == base but with separators: empty remainder, not nullptr */
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo"))
			     .Relative(Path::FromFS(PATH_LITERAL("/foo///"))))
	      == "");
}

TEST_CASE("[fs] Path::GetExtension")
{
	CHECK(Path::FromFS(PATH_LITERAL("foo")).GetExtension() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/bar")).GetExtension() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/./bar")).GetExtension() == nullptr);
	/* a leading dot is not counted as a separator: .bar is a whole name */
	CHECK(Path::FromFS(PATH_LITERAL("/foo/.bar")).GetExtension() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/.")).GetExtension() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/..")).GetExtension() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo.abc/bar")).GetExtension() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo.abc/")).GetExtension() == nullptr);

	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo.abc/bar.def")).GetExtension())
	      == "def");
	/* a trailing dot is an empty extension, not nullptr */
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo.abc/bar.")).GetExtension()) == "");
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo.abc/bar.def.ghi")).GetExtension())
	      == "ghi");
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo/.bar.abc")).GetExtension())
	      == "abc");
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo/.bar.abc.def")).GetExtension())
	      == "def");
}

TEST_CASE("[fs] Path::GetSuffix")
{
	CHECK(Path::FromFS(PATH_LITERAL("foo")).GetSuffix() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/bar")).GetSuffix() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/./bar")).GetSuffix() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/.bar")).GetSuffix() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/.")).GetSuffix() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo/..")).GetSuffix() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo.abc/bar")).GetSuffix() == nullptr);
	CHECK(Path::FromFS(PATH_LITERAL("/foo.abc/")).GetSuffix() == nullptr);

	/* unlike GetExtension, the separator is part of the result */
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo.abc/bar.def")).GetSuffix())
	      == ".def");
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo.abc/bar.")).GetSuffix()) == ".");
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo.abc/bar.def.ghi")).GetSuffix())
	      == ".ghi");
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo/.bar.abc")).GetSuffix())
	      == ".abc");
	CHECK(ToUtf8(Path::FromFS(PATH_LITERAL("/foo/.bar.abc.def")).GetSuffix())
	      == ".def");
}

TEST_CASE("[fs] Path::WithSuffix")
{
	CHECK(Path::FromFS(PATH_LITERAL("foo"))
		      .WithSuffix(PATH_LITERAL(".abc"))
		      .ToUTF8()
	      == "foo.abc");
	CHECK(Path::FromFS(PATH_LITERAL("/foo/bar"))
		      .WithSuffix(PATH_LITERAL(".abc"))
		      .ToUTF8()
	      == "/foo/bar.abc");
	/* a dot in a directory is not the file's extension */
	CHECK(Path::FromFS(PATH_LITERAL("/foo.xyz/bar"))
		      .WithSuffix(PATH_LITERAL(".abc"))
		      .ToUTF8()
	      == "/foo.xyz/bar.abc");
	CHECK(Path::FromFS(PATH_LITERAL("/foo.abc/bar.def"))
		      .WithSuffix(PATH_LITERAL(".xyz"))
		      .ToUTF8()
	      == "/foo.abc/bar.xyz");
	/* only the last extension changes */
	CHECK(Path::FromFS(PATH_LITERAL("/foo.abc/bar.def.ghi"))
		      .WithSuffix(PATH_LITERAL(".xyz"))
		      .ToUTF8()
	      == "/foo.abc/bar.def.xyz");
	/* a leading dot does change, though: .bar.abc -> .bar.xyz */
	CHECK(Path::FromFS(PATH_LITERAL("/foo/.bar.abc"))
		      .WithSuffix(PATH_LITERAL(".xyz"))
		      .ToUTF8()
	      == "/foo/.bar.xyz");
	CHECK(Path::FromFS(PATH_LITERAL("/foo/.bar.abc.def"))
		      .WithSuffix(PATH_LITERAL(".xyz"))
		      .ToUTF8()
	      == "/foo/.bar.abc.xyz");
}

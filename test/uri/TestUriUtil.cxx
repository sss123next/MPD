/*
 * Unit tests for src/uri/Util.hxx
 *
 * The gtest original reused the header comment of src/util/ although every
 * assertion below exercises uri/Util.hxx.
 */

#include "uri/Util.hxx"

#include <doctest/doctest.h>

TEST_CASE("UriUtil: canonical relative path")
{
	CHECK(UriIsCanonicalRelativePath("foo"));
	CHECK(UriIsCanonicalRelativePath("foo/bar"));
	CHECK(UriIsCanonicalRelativePath("a/b/c/d/e"));

	// must be non-empty
	CHECK_FALSE(UriIsCanonicalRelativePath(""));

	// must not begin or end with a slash
	CHECK_FALSE(UriIsCanonicalRelativePath("/"));
	CHECK_FALSE(UriIsCanonicalRelativePath("/foo"));
	CHECK_FALSE(UriIsCanonicalRelativePath("foo/"));

	// no double slash
	CHECK_FALSE(UriIsCanonicalRelativePath("foo//bar"));
	CHECK_FALSE(UriIsCanonicalRelativePath("foo///bar"));

	// no "." or ".." segments
	CHECK_FALSE(UriIsCanonicalRelativePath("./foo"));
	CHECK_FALSE(UriIsCanonicalRelativePath("../foo"));
	CHECK(UriIsCanonicalRelativePath("foo/.bar"));
	CHECK_FALSE(UriIsCanonicalRelativePath("foo/.."));
	CHECK_FALSE(UriIsCanonicalRelativePath("foo/."));
	CHECK_FALSE(UriIsCanonicalRelativePath("foo/../bar"));
	CHECK_FALSE(UriIsCanonicalRelativePath("foo/./bar"));
	CHECK(UriIsCanonicalRelativePath(".foo"));
	CHECK(UriIsCanonicalRelativePath("..foo"));
	CHECK(UriIsCanonicalRelativePath("...foo"));
	CHECK(UriIsCanonicalRelativePath(".....foo"));

#ifdef _WIN32
	// the backslash is a path separator on Windows
	CHECK_FALSE(UriIsCanonicalRelativePath("foo\\bar"));
	CHECK_FALSE(UriIsCanonicalRelativePath("..\\foo"));
	CHECK_FALSE(UriIsCanonicalRelativePath("foo\\..\\..\\bar"));
#else
	CHECK(UriIsCanonicalRelativePath("foo\\bar"));
	CHECK(UriIsCanonicalRelativePath("..\\foo"));
#endif
}

TEST_CASE("UriUtil: relative path within depth")
{
	// a safe local URI is a safe relative URI
	CHECK(UriIsRelativePathWithinDepth("foo", 0));
	CHECK(UriIsRelativePathWithinDepth("foo/bar", 0));

	// leading "./" segments are skipped
	CHECK(UriIsRelativePathWithinDepth("./foo", 0));
	CHECK(UriIsRelativePathWithinDepth("././foo", 0));

	// leading "../" segments are limited by max_up
	CHECK_FALSE(UriIsRelativePathWithinDepth("../foo", 0));
	CHECK(UriIsRelativePathWithinDepth("../foo", 1));
	CHECK(UriIsRelativePathWithinDepth("../foo/bar", 1));
	CHECK_FALSE(UriIsRelativePathWithinDepth("../../foo", 1));
	CHECK(UriIsRelativePathWithinDepth("../../foo", 2));
	CHECK(UriIsRelativePathWithinDepth(".././../foo", 2));
	CHECK_FALSE(UriIsRelativePathWithinDepth("../.././../foo", 2));

	// no "." or ".." segments after the leading run
	CHECK_FALSE(UriIsRelativePathWithinDepth("foo/../bar", 1));
	CHECK_FALSE(UriIsRelativePathWithinDepth("../foo/../bar", 2));
	CHECK_FALSE(UriIsRelativePathWithinDepth("foo/./bar", 0));

	// the rest must be a safe local URI
	CHECK_FALSE(UriIsRelativePathWithinDepth("", 0));
	CHECK_FALSE(UriIsRelativePathWithinDepth("../", 1));
	CHECK_FALSE(UriIsRelativePathWithinDepth("..", 1));
	CHECK_FALSE(UriIsRelativePathWithinDepth("/foo", 0));
	CHECK_FALSE(UriIsRelativePathWithinDepth("..//foo", 1));
	CHECK_FALSE(UriIsRelativePathWithinDepth("../foo/", 1));
}

TEST_CASE("UriUtil: stays inside depth")
{
	// paths without ".." segments always stay inside
	CHECK(UriStaysInsideDepth("", 0));
	CHECK(UriStaysInsideDepth("foo", 0));
	CHECK(UriStaysInsideDepth("foo/bar", 0));

	// "." and empty segments are ignored
	CHECK(UriStaysInsideDepth("./foo", 0));
	CHECK(UriStaysInsideDepth("foo/./bar", 0));
	CHECK(UriStaysInsideDepth("foo//bar", 0));
	CHECK(UriStaysInsideDepth("foo/", 0));
	CHECK_FALSE(UriStaysInsideDepth(".//./..", 0));

	// leading ".." segments are limited by the depth
	CHECK_FALSE(UriStaysInsideDepth("..", 0));
	CHECK(UriStaysInsideDepth("..", 1));
	CHECK_FALSE(UriStaysInsideDepth("../foo", 0));
	CHECK(UriStaysInsideDepth("../foo", 1));
	CHECK_FALSE(UriStaysInsideDepth("../../foo", 1));
	CHECK(UriStaysInsideDepth("../../foo", 2));
	CHECK(UriStaysInsideDepth(".././../foo", 2));

	// ".." segments after other segments
	CHECK(UriStaysInsideDepth("foo/..", 0));
	CHECK(UriStaysInsideDepth("foo/../bar", 0));
	CHECK(UriStaysInsideDepth("a/b/../..", 0));
	CHECK_FALSE(UriStaysInsideDepth("a/b/../../..", 0));
	CHECK(UriStaysInsideDepth("a/b/../../..", 1));
	CHECK_FALSE(UriStaysInsideDepth("sub/../../outside", 0));
	CHECK(UriStaysInsideDepth("sub/../../outside", 1));
	CHECK_FALSE(UriStaysInsideDepth("foo/../../bar", 0));
	CHECK_FALSE(UriStaysInsideDepth("a/../b/../..", 0));

	/* the order matters, not just the total count: leaving the
	   root once is enough, even if the path returns later */
	CHECK_FALSE(UriStaysInsideDepth("../foo/bar", 0));
	CHECK_FALSE(UriStaysInsideDepth("../x/../..", 1));
	CHECK(UriStaysInsideDepth("../x/../..", 2));

	// names which only begin with dots are regular segments
	CHECK(UriStaysInsideDepth(".../foo", 0));
	CHECK(UriStaysInsideDepth("..foo", 0));
	CHECK(UriStaysInsideDepth("foo../bar", 0));
	CHECK(UriStaysInsideDepth("...", 0));
}

TEST_CASE("UriUtil: remove auth")
{
	CHECK(UriRemoveAuth("http://www.example.com/") == "");
	CHECK(UriRemoveAuth("http://foo:bar@www.example.com/")
	      == "http://www.example.com/");
	CHECK(UriRemoveAuth("http://foo@www.example.com/")
	      == "http://www.example.com/");
	CHECK(UriRemoveAuth("http://www.example.com/f:oo@bar") == "");
	CHECK(UriRemoveAuth("ftp://foo:bar@ftp.example.com/")
	      == "ftp://ftp.example.com/");

	/* only the four schemes in Util.cxx are recognized; anything else
	   yields an empty result, which means "not a URI I can rewrite" */
	CHECK(UriRemoveAuth("smb://user:pass@server/share")
	      == "smb://server/share");
	CHECK(UriRemoveAuth("rtsp://user:pass@server/stream") == "");
	CHECK(UriRemoveAuth("www.example.com") == "");
}

TEST_CASE("UriUtil: squash dot segments")
{
	CHECK(UriSquashDotSegments("") == "");
	CHECK(UriSquashDotSegments("foo") == "foo");
	CHECK(UriSquashDotSegments("foo/bar") == "foo/bar");
	CHECK(UriSquashDotSegments("./foo/bar") == "foo/bar");
	CHECK(UriSquashDotSegments("foo/./bar") == "foo/bar");
	CHECK(UriSquashDotSegments("foo/bar/.") == "foo/bar");
	CHECK(UriSquashDotSegments("foo/bar/..") == "foo");
	CHECK(UriSquashDotSegments("foo/../bar") == "bar");
	CHECK(UriSquashDotSegments("../foo/bar") == "foo/bar");

	/* a ".." cancels the segment in front of it even when several pairs
	   are interleaved with the rest of the path */
	CHECK(UriSquashDotSegments("a/b/c/../../d") == "a/d");
	CHECK(UriSquashDotSegments("../../foo") == "foo");
}

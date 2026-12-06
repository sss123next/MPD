// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Unit tests for src/fs/Glob.cxx
 */

#include "config.h"
#include "fs/Glob.hxx"

#include <doctest/doctest.h>

/* The guard is inherited from the meson reference (test/fs/TestGlob.cxx
   before 174a842fc) and is the very guard of Glob.hxx: the class exists when
   there is fnmatch() or our own implementation.  HAVE_FNMATCH is defined in
   this configuration (measured in the generated config.h), so this file does
   not compile to nothing here; without the guard we would link Glob.cxx
   without the class. */
#ifdef HAVE_CLASS_GLOB

TEST_CASE("[fs] Glob: literal without metacharacters")
{
	const Glob glob("foo");
	CHECK(glob.Check("foo"));
	CHECK_FALSE(glob.Check("fooo"));
	CHECK_FALSE(glob.Check("_foo"));
	CHECK_FALSE(glob.Check("a/foo"));
	CHECK_FALSE(glob.Check(""));
	/* the metacharacter itself is not a literal */
	CHECK_FALSE(glob.Check("*"));
}

TEST_CASE("[fs] Glob: star matches everything")
{
	const Glob glob("*");
	CHECK(glob.Check("foo"));
	CHECK(glob.Check("bar"));
	CHECK(glob.Check("*"));
	CHECK(glob.Check("?"));
}

TEST_CASE("[fs] Glob: question mark matches exactly one character")
{
	const Glob glob("foo?bar");
	CHECK(glob.Check("foo_bar"));
	CHECK(glob.Check("foo?bar"));
	CHECK(glob.Check("foo bar"));
	/* zero characters is too few, two is too many */
	CHECK_FALSE(glob.Check("foobar"));
	CHECK_FALSE(glob.Check("foo__bar"));
}

TEST_CASE("[fs] Glob: star between literals")
{
	const Glob glob("foo*bar");
	CHECK(glob.Check("foo_bar"));
	CHECK(glob.Check("foo?bar"));
	CHECK(glob.Check("foo bar"));
	CHECK(glob.Check("foobar"));
	CHECK(glob.Check("foo__bar"));
	CHECK_FALSE(glob.Check("_foobar"));
	CHECK_FALSE(glob.Check("foobar_"));
}

TEST_CASE("[fs] Glob: leading star")
{
	const Glob glob("*bar");
	CHECK(glob.Check("foo_bar"));
	CHECK(glob.Check("foo?bar"));
	CHECK(glob.Check("foo bar"));
	CHECK(glob.Check("foobar"));
	CHECK(glob.Check("foo__bar"));
	CHECK(glob.Check("_foobar"));
	/* an empty prefix part is allowed */
	CHECK(glob.Check("bar"));
	CHECK_FALSE(glob.Check("foobar_"));
}

TEST_CASE("[fs] Glob: trailing star")
{
	const Glob glob("foo*");
	CHECK(glob.Check("foo_bar"));
	CHECK(glob.Check("foo?bar"));
	CHECK(glob.Check("foo bar"));
	CHECK(glob.Check("foobar"));
	CHECK(glob.Check("foo__bar"));
	CHECK(glob.Check("foobar_"));
	/* zero characters after the prefix matches too */
	CHECK(glob.Check("foo"));
}

#endif

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "config/Path.hxx"
#include "fs/AllocatedPath.hxx"
#include "fs/glue/StandardDirectory.hxx"

#include <doctest/doctest.h>

#include <iterator>
#include <stdexcept>
#include <string>

#ifndef _WIN32
#include <cstdlib>
#include <filesystem>
#include <system_error>
#endif

/*
 * Why this file is new and not a port.
 *
 * The meson reference (test/fs/TestParsePath.cxx before 174a842fc) did not
 * test the shipped environment functions: it defined its own GetHomeDir(),
 * GetUserConfigDir(), GetAppDataDir() and even ConfigData::GetString(),
 * relying on the fact that meson compiled src/config/Path.cxx into the test
 * instead of linking the library.  Those fakes replaced the code under test,
 * so "~" was compared against a "/home/foo" the test itself had invented.
 * The reference also expected the old ParsePath() signature (it took a
 * ConfigData), and its XDG block was dead code: USE_XDG is defined by neither
 * config.h.meson nor config.h.cmake.
 *
 * Here the real src/config/Path.cxx and src/fs/glue/StandardDirectory.cxx are
 * linked, and instead of faking the environment the test points HOME at a
 * directory it created itself.
 */

TEST_CASE("[config] ParsePath: an absolute path is passed through")
{
	CHECK(ParsePath("/").ToUTF8() == "/");
	CHECK(ParsePath("/abc").ToUTF8() == "/abc");
	CHECK(ParsePath("/foo/bar.mp3").ToUTF8() == "/foo/bar.mp3");
	CHECK(ParsePath("/foo//bar").ToUTF8() == "/foo//bar");

#ifdef _WIN32
	CHECK(ParsePath("c:/abc").ToUTF8() == "c:/abc");
	CHECK(ParsePath("c:\\abc").ToUTF8() == "c:\\abc");
#endif
}

TEST_CASE("[config] ParsePath: an empty path throws")
{
	CHECK_THROWS_AS(ParsePath(""), std::runtime_error);
}

#ifndef _WIN32

namespace {

/**
 * Points HOME at an empty directory below the system temporary directory so
 * that the expected result does not depend on the environment the test was
 * started in.  The previous value of HOME is restored afterwards.
 */
class TemporaryHome {
	std::filesystem::path path_;
	std::string previous_;
	bool had_previous_{false};
public:
	/* the directory name with '/' separators on every platform */
	std::string root;

	TemporaryHome() {
		std::error_code ec;
		path_ = std::filesystem::temp_directory_path(ec) / "mpd-test-parsepath";
		if(ec)
			throw std::runtime_error("no temporary directory");

		/* a directory left by a crashed run would be reused with
		   unknown contents */
		std::filesystem::remove_all(path_, ec);
		std::filesystem::create_directories(path_, ec);
		if(ec)
			throw std::runtime_error("cannot create the test directory");

		root = path_.generic_string();

		if(const char *const p = std::getenv("HOME"); p != nullptr)
		{
			had_previous_ = true;
			previous_ = p;
		}

		if(setenv("HOME", root.c_str(), 1) != 0)
			throw std::runtime_error("cannot set HOME");
	}

	~TemporaryHome() {
		if(had_previous_)
			setenv("HOME", previous_.c_str(), 1);
		else
			unsetenv("HOME");

		std::error_code ec;
		std::filesystem::remove_all(path_, ec);
	}

	TemporaryHome(const TemporaryHome &) = delete;
	TemporaryHome &operator=(const TemporaryHome &) = delete;

	/** Removes HOME so that GetHomeDir() has nothing to work with. */
	void
	RemoveHomeFromEnvironment() {
		unsetenv("HOME");
	}

	/** Points HOME at a name that does not exist. */
	void
	SetMissingHome() {
		setenv("HOME", (root + "-does-not-exist").c_str(), 1);
	}
};

} // namespace

TEST_CASE_FIXTURE(TemporaryHome, "[config] ParsePath: a relative path throws")
{
	CHECK_THROWS_AS(ParsePath("abc"), std::runtime_error);
	CHECK_THROWS_AS(ParsePath("./abc"), std::runtime_error);
	CHECK_THROWS_AS(ParsePath("foo/bar.mp3"), std::runtime_error);
	/* a leading separator decides this, not the rest of the name */
	CHECK_THROWS_AS(ParsePath("c:/abc"), std::runtime_error);
}

TEST_CASE_FIXTURE(TemporaryHome, "[config] ParsePath: tilde")
{
	CHECK(ParsePath("~").ToUTF8() == root);
	/* the trailing separator does not survive: Build() returns the base
	   unchanged for an empty second part (BuildPathImpl() in
	   src/fs/Traits.cxx) */
	CHECK(ParsePath("~/").ToUTF8() == root);
	CHECK(ParsePath("~/abc").ToUTF8() == root + "/abc");
	CHECK(ParsePath("~/a/b/c").ToUTF8() == root + "/a/b/c");
}

TEST_CASE_FIXTURE(TemporaryHome, "[config] ParsePath: tilde with a user name")
{
	/* GetHomeDir(user_name) reads the passwd database, and it returns
	   nullptr unless the home directory in it is an existing absolute
	   path, so the expectation is taken from it rather than hard-coded
	   (a build container may have no root user at all) */
	if(const AllocatedPath home = GetHomeDir("root"); !home.IsNull())
	{
		CHECK(ParsePath("~root").ToUTF8() == home.ToUTF8());
		CHECK(ParsePath("~root/abc").ToUTF8() == home.ToUTF8() + "/abc");
	} else
		CHECK_THROWS_AS(ParsePath("~root"), std::runtime_error);

	CHECK_THROWS_AS(ParsePath("~mpd-no-such-user"), std::runtime_error);
}

TEST_CASE_FIXTURE(TemporaryHome, "[config] ParsePath: $HOME")
{
	CHECK(ParsePath("$HOME").ToUTF8() == root);
	CHECK(ParsePath("$HOME/").ToUTF8() == root);
	CHECK(ParsePath("$HOME/abc").ToUTF8() == root + "/abc");
}

TEST_CASE_FIXTURE(TemporaryHome, "[config] ParsePath: HOME is not usable")
{
	RemoveHomeFromEnvironment();
	CHECK_THROWS_AS(ParsePath("~"), std::runtime_error);
	CHECK_THROWS_AS(ParsePath("$HOME"), std::runtime_error);

	/* an absolute value that does not exist is rejected too --
	   GetExistingEnvDirectory() requires a directory */
	SetMissingHome();
	CHECK_THROWS_AS(ParsePath("~"), std::runtime_error);
	CHECK_THROWS_AS(ParsePath("~/abc"), std::runtime_error);
}

TEST_CASE_FIXTURE(TemporaryHome, "[config] ParsePath: unknown variable")
{
	CHECK_THROWS_AS(ParsePath("$NOPE"), std::runtime_error);
	CHECK_THROWS_AS(ParsePath("$NOPE/abc"), std::runtime_error);
	/* only the part before the first separator is a name, and only a
	   leading one is expanded at all: measured here, "$HOME/abc/$NOPE"
	   does not throw -- the second "$" reaches the result as an ordinary
	   character, because ParsePath() splits the name off once and passes
	   the remainder to Build() untouched */
	CHECK(ParsePath("$HOME/abc/$NOPE").ToUTF8() == root + "/abc/$NOPE");
}

TEST_CASE_FIXTURE(TemporaryHome, "[config] ParsePath: XDG variables")
{
	/* Which XDG directories exist here is up to src/fs/glue/
	   StandardDirectory.cxx and the environment, not to this test:
	   USE_XDG is defined by neither config.h.cmake nor the removed
	   config.h.meson, so all of them are null and ParsePath() throws
	   "No value for variable".  The expectation is therefore taken from
	   the same helper ParsePath() calls -- the case checks that a
	   missing directory becomes an error rather than an empty path. */
	const AllocatedPath dirs[] = {
		GetUserConfigDir(),
		GetUserMusicDir(),
		GetUserDataDir(),
		GetUserCacheDir(),
		GetUserRuntimeDir(),
		GetUserStateDir(),
	};
	const char *names[] = {
		"$XDG_CONFIG_HOME", "$XDG_MUSIC_DIR", "$XDG_DATA_HOME",
		"$XDG_CACHE_HOME", "$XDG_RUNTIME_DIR", "$XDG_STATE_HOME",
	};

	for(size_t i = 0; i < std::size(names); ++i)
	{
		if(dirs[i].IsNull())
			CHECK_THROWS_AS(ParsePath(names[i]), std::runtime_error);
		else
		{
			CHECK(ParsePath(names[i]).ToUTF8() == dirs[i].ToUTF8());
			CHECK(ParsePath(std::string{names[i]} + "/abc")
				      .ToUTF8()
			      == dirs[i].ToUTF8() + "/abc");
		}
	}
}

#endif

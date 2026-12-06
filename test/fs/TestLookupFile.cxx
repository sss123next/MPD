// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "fs/LookupFile.hxx"
#include "fs/AllocatedPath.hxx"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>

/*
 * Why this file is new and not a port.
 *
 * The meson reference (test/fs/TestLookupFile.cxx before 174a842fc) ran
 * LookupFile() on paths relative to the current working directory --
 * "config.h", "src/foo/bar" -- and created "./dummy" with fopen() without
 * ever removing it.  So its verdict depended on where ctest happened to be
 * started, and a green run proved less than it looked: "config.h" is a file
 * only in the build directory, while "src/foo/bar" throws only if "src"
 * exists below the CWD.  It also never checked what the two returned paths
 * actually contain for a nested archive-internal name.
 *
 * Here everything lives below a private directory in the system temporary
 * directory, with absolute paths, so the result cannot depend on the CWD,
 * and the tree is removed again afterwards.
 */

namespace {

class TempTree {
	std::filesystem::path root_path;
public:
	/* the same directory name with '/' separators on every platform --
	   LookupFile() splits at '/' only (FindSlash() in
	   src/fs/LookupFile.cxx), so a native Windows path with backslashes
	   would not be split at all */
	std::string root;

	TempTree() {
		std::error_code ec;
		/* remove_all() first: a previous run that crashed leaves the
		   directory behind, and a leftover "dir/arc" would silently
		   change what the cases below stat */
		root_path = std::filesystem::temp_directory_path(ec)
			/ "mpd-test-lookupfile";
		if(ec)
			throw std::runtime_error("no temporary directory");

		std::filesystem::remove_all(root_path, ec);
		std::filesystem::create_directories(root_path / "dir", ec);
		if(ec)
			throw std::runtime_error("cannot create the test tree");

		CreateFile(root_path / "arc");
		CreateFile(root_path / "dir" / "nested");

		root = root_path.generic_string();
	}

	~TempTree() {
		std::error_code ec;
		std::filesystem::remove_all(root_path, ec);
	}

	TempTree(const TempTree &) = delete;
	TempTree &operator=(const TempTree &) = delete;

	AllocatedPath Utf8(std::string_view suffix) const {
		return AllocatedPath::FromUTF8Throw(root + std::string{suffix});
	}

private:
	static void
	CreateFile(const std::filesystem::path &path) {
		std::ofstream out{path};
		if(!out)
			throw std::runtime_error("cannot create a test file");
		out << "x";
	}
};

} // namespace

TEST_CASE_FIXTURE(TempTree, "[fs] LookupFile: existing paths are not archives")
{
	/* a regular file: stat() succeeds and there is no separator left to
	   walk up to, so there is nothing to split */
	CHECK_FALSE(LookupFile(Utf8("/arc")));
	/* the temporary directory itself and a directory below it */
	CHECK_FALSE(LookupFile(Utf8("")));
	CHECK_FALSE(LookupFile(Utf8("/dir")));
}

TEST_CASE_FIXTURE(TempTree, "[fs] LookupFile: a regular file below a directory")
{
	const auto result = LookupFile(Utf8("/dir/nested/x/y.mp3"));
	if(!result)
		FAIL("the archive was not recognised in " << root
		     << "/dir/nested/x/y.mp3");

	CHECK(result.archive.ToUTF8() == root + "/dir/nested");
	CHECK(result.inside.ToUTF8() == "x/y.mp3");
}

TEST_CASE_FIXTURE(TempTree, "[fs] LookupFile: a regular file at the top")
{
	const auto result = LookupFile(Utf8("/arc/inside/a.mp3"));
	if(!result)
		FAIL("the archive was not recognised in " << root
		     << "/arc/inside/a.mp3");

	CHECK(result.archive.ToUTF8() == root + "/arc");
	CHECK(result.inside.ToUTF8() == "inside/a.mp3");
}

TEST_CASE_FIXTURE(TempTree, "[fs] LookupFile: one component after the archive")
{
	const auto result = LookupFile(Utf8("/arc/a.mp3"));
	if(!result)
		FAIL("the archive was not recognised in " << root
		     << "/arc/a.mp3");

	CHECK(result.archive.ToUTF8() == root + "/arc");
	/* the separator itself is not part of the name inside the archive */
	CHECK(result.inside.ToUTF8() == "a.mp3");
}

/* A name below a directory that exists is not an archive lookup -- but what
   LookupFile() does with it is platform-specific.  On POSIX stat() reports
   ENOENT here, and IsPathNotFound() (src/system/Error.hxx) matches ENOTDIR
   only, so the exception is rethrown.  On Windows the same situation is
   ERROR_PATH_NOT_FOUND, which IsPathNotFound() does accept, and the walk up
   ends at a directory, i.e. it returns "no archive" -- that half is derived
   from src/system/Error.hxx and src/fs/LookupFile.cxx, not measured, because
   no Windows build was run here. */
TEST_CASE_FIXTURE(TempTree, "[fs] LookupFile: a missing name below a directory")
{
#ifndef _WIN32
	CHECK_THROWS_AS(LookupFile(Utf8("/dir/missing/x.mp3")), std::system_error);
#endif
}

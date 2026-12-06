// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "fs/ReservedName.hxx"

#include <doctest/doctest.h>

/*
 * This function judges how Windows would interpret a file name, and it is
 * pure string handling: no WinAPI, no Windows headers (measured in
 * src/fs/ReservedName.cxx -- it includes only util/CharUtil.hxx,
 * StringCompare.hxx, StringSplit.hxx, StringStrip.hxx).  The `fs` library
 * compiles it only under IS_WINDOWS, so test/CMakeLists.txt adds its source
 * file to this target directly -- exactly what the meson reference did
 * (test/fs/meson.build before 174a842fc appended
 * ../../src/fs/ReservedName.cxx to the test itself).  Otherwise the
 * Windows-specific logic would never even be compiled on Linux, i.e. never
 * tested.
 */

TEST_CASE("[fs] ReservedName: DOS devices")
{
	CHECK(IsWindowsReservedFilename("CON"));
	CHECK(IsWindowsReservedFilename("prn"));
	/* case does not matter */
	CHECK(IsWindowsReservedFilename("Aux"));
	CHECK(IsWindowsReservedFilename("NUL"));
	CHECK(IsWindowsReservedFilename("COM1"));
	CHECK(IsWindowsReservedFilename("lpt9"));
	/* "COM\\xc2\\xb9": Windows also understands the ISO/IEC 8859-1
	   superscript digits, and IsWindowsDigit()
	   (src/fs/ReservedName.cxx) treats \xc2\xb9, \xc2\xb2, \xc2\xb3 as a
	   digit suffix.  This case was nearly broken while porting to
	   doctest: "not ASCII, therefore not a device" sounds plausible but
	   is wrong against the implementation. */
	CHECK(IsWindowsReservedFilename("COM\xc2\xb9"));
}

TEST_CASE("[fs] ReservedName: an extension does not help")
{
	CHECK(IsWindowsReservedFilename("NUL.m3u"));
	CHECK(IsWindowsReservedFilename("COM1.foo.bar"));
	/* Windows discards a space before the extension too */
	CHECK(IsWindowsReservedFilename("CON ."));
	CHECK(IsWindowsReservedFilename("LPT1  .m3u"));
}

TEST_CASE("[fs] ReservedName: colon")
{
	CHECK(IsWindowsReservedFilename("CON:"));
	CHECK(IsWindowsReservedFilename("COM1:x"));
	CHECK(IsWindowsReservedFilename("AUX:x.m3u"));
	CHECK(IsWindowsReservedFilename("LPT1 :x"));
}

TEST_CASE("[fs] ReservedName: names that are not reserved")
{
	CHECK_FALSE(IsWindowsReservedFilename(""));
	/* a prefix of a device name is not the device name */
	CHECK_FALSE(IsWindowsReservedFilename("CONSOLE"));
	CHECK_FALSE(IsWindowsReservedFilename("xCON"));
	/* COM without a number is just a name */
	CHECK_FALSE(IsWindowsReservedFilename("COM"));
	CHECK_FALSE(IsWindowsReservedFilename("COM1x"));
	/* COM9/LPT9 exist, COM10/LPT10 do not */
	CHECK_FALSE(IsWindowsReservedFilename("COM10"));
	CHECK_FALSE(IsWindowsReservedFilename("LPT"));
	CHECK_FALSE(IsWindowsReservedFilename("foo.m3u"));
	/* the colon must follow the device name directly */
	CHECK_FALSE(IsWindowsReservedFilename("foo:CON"));
	CHECK_FALSE(IsWindowsReservedFilename(".CON"));
}

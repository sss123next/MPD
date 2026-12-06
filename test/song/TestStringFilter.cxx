// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "song/StringFilter.hxx"
#include "lib/icu/Features.h" // for HAVE_ICU
#include "lib/icu/Init.hxx"

#include <doctest/doctest.h>

/*
 * The gtest original ran IcuInit()/IcuFinish() in the fixture's
 * SetUp()/TearDown(), i.e. around every case.  ScopeIcuInit from
 * lib/icu/Init.hxx is production's own spelling of that scope, so each case
 * opens it here instead of carrying a bespoke fixture class.  With
 * HAVE_ICU undefined both calls are empty inline functions.
 */

TEST_CASE("[song] StringFilter: ASCII")
{
	ScopeIcuInit icu;
	const StringFilter f{"needle", false, false, StringFilter::Position::FULL, false};

	CHECK(f.Match("needle"));
	CHECK(!f.Match("nëedle"));
	CHECK(!f.Match("néedle"));
	CHECK(!f.Match("nèedle"));
	CHECK(!f.Match("nêedle"));
	CHECK(!f.Match("Needle"));
	CHECK(!f.Match("NEEDLE"));
	CHECK(!f.Match(""));
	CHECK(!f.Match("foo"));
	CHECK(!f.Match("needleBAR"));
	CHECK(!f.Match("FOOneedleBAR"));
}

TEST_CASE("[song] StringFilter: Negated")
{
	ScopeIcuInit icu;
	const StringFilter f{"needle", false, false, StringFilter::Position::FULL, true};

	CHECK(!f.Match("needle"));
	CHECK(f.Match("Needle"));
	CHECK(f.Match("NEEDLE"));
	CHECK(f.Match(""));
	CHECK(f.Match("foo"));
	CHECK(f.Match("needleBAR"));
	CHECK(f.Match("FOOneedleBAR"));
}

TEST_CASE("[song] StringFilter: StartsWith")
{
	ScopeIcuInit icu;
	const StringFilter f{"needle", false, false, StringFilter::Position::PREFIX, false};

	CHECK(f.Match("needle"));
	CHECK(!f.Match("Needle"));
	CHECK(!f.Match("NEEDLE"));
	CHECK(!f.Match(""));
	CHECK(!f.Match("foo"));
	CHECK(f.Match("needleBAR"));
	CHECK(!f.Match("NeedleBAR"));
	CHECK(!f.Match("FOOneedleBAR"));
}

TEST_CASE("[song] StringFilter: IsIn")
{
	ScopeIcuInit icu;
	const StringFilter f{"needle", false, false, StringFilter::Position::ANYWHERE, false};

	CHECK(f.Match("needle"));
	CHECK(!f.Match("Needle"));
	CHECK(!f.Match("NEEDLE"));
	CHECK(!f.Match(""));
	CHECK(!f.Match("foo"));
	CHECK(f.Match("needleBAR"));
	CHECK(!f.Match("NeedleBAR"));
	CHECK(f.Match("FOOneedleBAR"));
}

TEST_CASE("[song] StringFilter: Latin")
{
	ScopeIcuInit icu;
	const StringFilter f{"nëedlé", false, false, StringFilter::Position::FULL, false};

	CHECK(f.Match("nëedlé"));
#if defined(HAVE_ICU) || defined(_WIN32)
	CHECK(f.Match("nëedl\u00e9"));
	// TODO CHECK(f.Match("nëedl\u0065\u0301"));
#endif
	CHECK(!f.Match("NËEDLÉ"));
	CHECK(!f.Match("needlé"));
	CHECK(!f.Match("néedlé"));
	CHECK(!f.Match("nèedlé"));
	CHECK(!f.Match("nêedlé"));
	CHECK(!f.Match("Needlé"));
	CHECK(!f.Match("NEEDLÉ"));
	CHECK(!f.Match(""));
	CHECK(!f.Match("foo"));
	CHECK(!f.Match("FOOnëedleBAR"));
}

#if defined(HAVE_ICU) || defined(_WIN32)

TEST_CASE("[song] StringFilter: Normalize")
{
	ScopeIcuInit icu;
	const StringFilter f{"1①H", true, false, StringFilter::Position::FULL, false};

	CHECK(f.Match("1①H"));

#ifndef _WIN32
	// fails with Windows CompareStringEx()
	CHECK(f.Match("¹₁H"));
	CHECK(f.Match("①1ℌ"));
	CHECK(f.Match("①1ℍ"));
#endif

	CHECK(!f.Match("21H"));

	CHECK(StringFilter("ǆ", true, false, StringFilter::Position::FULL, false).Match("dž"));

	CHECK(StringFilter("\u212b", true, false, StringFilter::Position::FULL, false).Match("\u0041\u030a"));
	CHECK(StringFilter("\u212b", true, false, StringFilter::Position::FULL, false).Match("\u00c5"));

	CHECK(StringFilter("\u1e69", true, false, StringFilter::Position::FULL, false).Match("\u0073\u0323\u0307"));

	CHECK(StringFilter("\u1e69", true, false, StringFilter::Position::FULL, false).Match("\u0073\u0307\u0323"));
}

#endif

#ifdef HAVE_ICU

TEST_CASE("[song] StringFilter: Transliterate")
{
	ScopeIcuInit icu;
	const StringFilter f{"'", true, false, StringFilter::Position::FULL, false};

	CHECK(f.Match("\u2019"));
	CHECK(!f.Match("\""));
	CHECK(StringFilter("áéíóúýčďěňřšťžůåäöüàãâçêõîşûğăôơư", true, true, StringFilter::Position::FULL, false)
		.Match("aeiouycdenrstzuaaouaaaceoisugaoou"));
	CHECK(StringFilter("ÁÉÍÓÚÝČĎĚŇŘŠŤŽŮÅÄÖÜÀÃÂÇÊÕÎŞÛĞĂÔƠƯ", true, true, StringFilter::Position::FULL, false)
		.Match("áéíóúýčďěňřšťžůåäöüàãâçêõîşûğăôơư"));
	CHECK(!StringFilter("ÁÉÍÓÚÝČĎĚŇŘŠŤŽŮÅÄÖÜÀÃÂÇÊÕÎŞÛĞĂÔƠƯ", false, true, StringFilter::Position::FULL, false)
		.Match("áéíóúýčďěňřšťžůåäöüàãâçêõîşûğăôơư"));
}

#endif

TEST_CASE("[song] StringFilter: FoldCase")
{
	ScopeIcuInit icu;
	const StringFilter f{"nëedlé", true, false, StringFilter::Position::FULL, false};

	CHECK(f.Match("nëedlé"));
#if defined(HAVE_ICU) || defined(_WIN32)
	CHECK(f.Match("nëedl\u00e9"));
	CHECK(f.Match("nëedl\u0065\u0301"));
	CHECK(f.Match("NËEDLÉ"));
	CHECK(f.Match("NËEDL\u00c9"));
	CHECK(f.Match("NËEDL\u0045\u0301"));
#endif
	CHECK(!f.Match("needlé"));
	CHECK(!f.Match("néedlé"));
	CHECK(!f.Match("nèedlé"));
	CHECK(!f.Match("nêedlé"));
	CHECK(!f.Match("Needlé"));
	CHECK(!f.Match("NEEDLÉ"));
	CHECK(!f.Match(""));
	CHECK(!f.Match("foo"));
	CHECK(!f.Match("FOOnëedleBAR"));
}

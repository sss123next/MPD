// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "lib/icu/Canonicalize.hxx"
#include "lib/icu/Compare.hxx"
#include "lib/icu/Features.h" // for HAVE_ICU
#include "lib/icu/Init.hxx"
#include "lib/icu/Util.hxx"
#include "util/AllocatedArray.hxx"
#include "util/AllocatedString.hxx"

#include <doctest/doctest.h>

#include <stdexcept>
#include <string>
#include <string_view>

/*
 * Слоя ICU здесь до этого не тестировалось ни одного: meson-эталон строил
 * test/TestIcu.cxx только про IcuConverter (порт — TestIcuConverter.cxx), а
 * IcuCanonicalize/IcuCompare проходили вскользь через [song] StringFilter.
 * Разница видна на снятии знаков: StringFilter проверяет совпадение, здесь
 * же смотрят на сам канонический вид строки.
 */

#ifdef HAVE_ICU

namespace {

/*
 * Отдельного scope вокруг IcuCanonicalizeInit() не нужно и нельзя: IcuInit()
 * зовёт IcuCanonicalizeInit()/IcuCollateInit() сам, а IcuFinish() — парный
 * finish (src/lib/icu/Init.cxx).  Явный вызов Init отсюда и упёрся в
 * собственный assert «transliterator == nullptr».  Поэтому здесь тот же
 * ScopeIcuInit на кейс, что в TestStringFilter.cxx.
 */

[[gnu::pure]] std::string
Canonical(std::string_view src, bool fold_case, bool strip_diacritics) {
	return {IcuCanonicalize(src, fold_case, strip_diacritics).c_str()};
}

} // namespace

TEST_CASE("[icu] Canonicalize: fold case and diacritics")
{
	ScopeIcuInit icu;

	/* "\xc3\x84PFEL" = ÄPFEL (U+00C4) */
	CHECK(Canonical("\xc3\x84PFEL", true, false) == "\xc3\xa4pfel");
	CHECK(Canonical("\xc3\x84PFEL", false, false) == "\xc3\x84PFEL");
	CHECK(Canonical("\xc3\x84PFEL", true, true) == "apfel");

	/* «[:Punctuation:] Latin-ASCII» — то же правило, на которое опирается
	   [song] StringFilter: Transliterate (игла "'" ловит U+2019) */
	CHECK(Canonical("\xe2\x80\x99", false, false) == "'");

	/* NFKC_Casefold разворачивает ß в ss, снятие знаков убирает умлаут и
	   кольцо; «Grüßå» -> «grussa» */
	CHECK(Canonical("Gr\xc3\xbc\xc3\x9f\xc3\xa5", true, true) == "grussa");
}

TEST_CASE("[icu] Compare: ==, IsIn, StartsWith")
{
	ScopeIcuInit icu;

	const IcuCompare folded{"\xc3\xa4pfel", true, false};
	CHECK(folded);
	CHECK(folded == "\xc3\x84PFEL");
	CHECK(folded == "\xc3\xa4pfel");
	CHECK_FALSE(folded == "apfel");
	CHECK(folded.IsIn("die \xc3\x84PFEL"));
	CHECK(folded.StartsWith("\xc3\x84PFELbaum"));
	CHECK_FALSE(folded.StartsWith("die \xc3\x84PFEL"));

	const IcuCompare stripped{"\xc3\xa4pfel", true, true};
	CHECK(stripped == "APFEL");
	CHECK(stripped.IsIn("APFELKUCHEN"));

	const IcuCompare plain{"\xc3\x84PFEL", false, false};
	CHECK(plain == "\xc3\x84PFEL");
	CHECK_FALSE(plain == "\xc3\xa4pfel");
}

TEST_CASE("[icu] Util: UTF-8 <-> UChar")
{
	ScopeIcuInit icu;

	/* Umlaute, ß и 4-байтовая кодировка (сурогатная пара в UTF-16) */
	constexpr std::string_view s =
		"Gr\xcc\x88\xc3\xbc\xc3\x9f \xe2\x80\x94 \xf0\x9f\x8e\xb8";

	const auto u = UCharFromUTF8(s);
	REQUIRE(u.data() != nullptr);
	/* std::span CTAD от AllocatedArray не выводится (нет соответствующего
	   span(const AllocatedArray<char16_t>&)), поэтому span строится явно от
	   data()/size(); AllocatedString сравнивается только с nullptr
	   (AllocatedString.hxx:98), значит смотрим на c_str() */
	const std::basic_string_view<UChar> uchars{u.data(), u.size()};
	CHECK(std::string_view{UCharToUTF8(uchars).c_str()} == s);

	/* 0xfc — невалидный первый байт UTF-8 */
	CHECK_THROWS_AS(UCharFromUTF8("\xfc"), std::runtime_error);
}

#endif

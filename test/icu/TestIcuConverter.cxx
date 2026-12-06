// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "lib/icu/Converter.hxx" // for HAVE_ICU_CONVERTER
#include "util/AllocatedString.hxx"

#include <doctest/doctest.h>

#include <stdexcept>
#include <string_view>

/*
 * Порт test/TestIcu.cxx эпохи meson (174a842fc^): те же два кейса и те же
 * таблицы.  Оригинал прятал всё тело под #ifdef HAVE_ICU_CONVERTER — макрос
 * задаёт сам Converter.hxx, когда доступен либо ICU, либо iconv; тот же
 * условие повторяет test/CMakeLists.txt, так что #ifdef здесь остаётся
 * поясом с подтяжками, а не переключателем.
 *
 * Оба бэкенда бросают std::system_error, а он — потомок std::runtime_error,
 * поэтому CHECK_THROWS_AS указан по базовому классу и работает для обеих
 * веток (в meson были EXPECT_ANY_THROW, что проглотило бы и чужое
 * исключение).
 */

#ifdef HAVE_ICU_CONVERTER

namespace {

struct StringPair {
	std::string_view utf8, other;
};

/* "\xc3\xbc" = U+00FC в UTF-8, "\xfc" — он же в ISO-8859-1 */
constexpr StringPair latin1_tests[] = {
	{"foo", "foo"},
	{"\xc3\xbc", "\xfc"},
};

/* 0xfc не является первым байтом ни одной последовательности UTF-8 */
constexpr std::string_view invalid_utf8[] = {
	"\xfc",
};

[[gnu::pure]] std::string_view
ToStringView(const AllocatedString &s) noexcept {
	return {s.c_str()};
}

} // namespace

TEST_CASE("[icu] Converter: unknown charset")
{
	CHECK_THROWS_AS(IcuConverter::Create("doesntexist"), std::runtime_error);
}

TEST_CASE("[icu] Converter: ISO-8859-1")
{
	const auto converter = IcuConverter::Create("iso-8859-1");
	REQUIRE(converter != nullptr);

	for (const auto i : invalid_utf8)
		CHECK_THROWS_AS(converter->FromUTF8(i), std::runtime_error);

	for (const auto i : latin1_tests) {
		CHECK(ToStringView(converter->FromUTF8(i.utf8)) == i.other);
		CHECK(ToStringView(converter->ToUTF8(i.other)) == i.utf8);
	}
}

#endif

/*
 * Unit tests for src/uri/QueryParser.hxx
 */

#include "uri/QueryParser.hxx"

#include <doctest/doctest.h>

#include <string_view>

using std::string_view_literals::operator""sv;

TEST_CASE("UriQueryParser: find raw parameter")
{
	const char *q = "foo=1&bar=2&quoted=%20%00+%%&empty1&empty2=";
	CHECK(UriFindRawQueryParameter(q, "doesntexist").data()
	      == (const char *)nullptr);
	CHECK(UriFindRawQueryParameter(q, "foo") == "1"sv);
	CHECK(UriFindRawQueryParameter(q, "bar") == "2"sv);
	CHECK(UriFindRawQueryParameter(q, "quoted") == "%20%00+%%"sv);

	/* the header promises nullptr only for a missing parameter, so an
	   empty value has to stay distinguishable from one -- comparing the
	   two views for equality alone would not tell them apart */
	CHECK(UriFindRawQueryParameter(q, "empty1") == ""sv);
	CHECK(UriFindRawQueryParameter(q, "empty1").data() != nullptr);
	CHECK(UriFindRawQueryParameter(q, "empty2") == ""sv);
	CHECK(UriFindRawQueryParameter(q, "empty2").data() != nullptr);
}

TEST_CASE("UriQueryParser: parameter name is a prefix of another one")
{
	const char *q = "barb=3&bar=2";

	/* the scan matches a prefix and then requires '=', so a longer name
	   must not shadow the shorter one -- nor the reverse */
	CHECK(UriFindRawQueryParameter(q, "bar") == "2"sv);
	CHECK(UriFindRawQueryParameter(q, "barb") == "3"sv);

	/* a prefix that is no parameter at all */
	CHECK(UriFindRawQueryParameter(q, "ba").data() == (const char *)nullptr);
}

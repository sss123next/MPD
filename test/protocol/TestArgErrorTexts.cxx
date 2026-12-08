// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * The exact rejection text of the command-argument parsers.
 *
 * TestArgParser.cxx asserts that a bad argument throws ProtocolError; this
 * file asserts what the client then reads on the wire, because that text is
 * the interface: a rejected "seek 1:x" answers
 *
 *   ACK [2@0] {seek} Integer or range expected: 1:x
 *
 * so both the ACK code and the message - including which part of the input
 * gets quoted into it - are pinned here.  All of it was measured against
 * this tree, not transcribed from the documentation.
 */

#include "protocol/ArgParser.hxx"
#include "protocol/Ack.hxx"
#include "protocol/RangeArg.hxx"
#include "Chrono.hxx"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

namespace {

/**
 * Runs f(), which must throw ProtocolError with ACK_ERROR_ARG and this
 * exact message.
 */
template<typename F>
static void
CheckArgError(std::string_view expected, F &&f)
{
	try {
		std::forward<F>(f)();
	} catch (const ProtocolError &e) {
		CHECK(e.GetCode() == ACK_ERROR_ARG);
		CHECK(std::string{e.what()} == std::string{expected});
		return;
	} catch (const std::exception &e) {
		FAIL("expected ProtocolError(\"" << expected
		     << "\"), got another exception: " << e.what());
	}

	FAIL("expected ProtocolError(\"" << expected << "\"), nothing thrown");
}

} // namespace

TEST_CASE("[protocol] argument error texts")
{
	/* the message is "<what>: <the whole argument>" - never the part of
	   it which is left over after a partial parse */
	CheckArgError("Integer expected: 1x", []{ ParseCommandArgInt("1x"); });
	CheckArgError("Integer expected:  1", []{ ParseCommandArgInt(" 1"); });
	CheckArgError("Integer expected: ", []{ ParseCommandArgInt(""); });
	CheckArgError("Integer expected: 1.5", []{ ParseCommandArgInt("1.5"); });
	CheckArgError("Integer expected: 0x10", []{ ParseCommandArgInt("0x10"); });

	/* out of range and out of the caller's bounds share one text */
	CheckArgError("Number too large: 2147483648",
		      []{ ParseCommandArgInt("2147483648"); });
	CheckArgError("Number too large: -2147483649",
		      []{ ParseCommandArgInt("-2147483649"); });
	CheckArgError("Number too large: 101",
		      []{ ParseCommandArgInt("101", -100, 100); });
	CheckArgError("Number too large: -101",
		      []{ ParseCommandArgInt("-101", -100, 100); });
	/* the leading plus is skipped for parsing but stays in the report */
	CheckArgError("Number too large: +101",
		      []{ ParseCommandArgInt("+101", -100, 100); });
	CheckArgError("Number too large: 4294967296",
		      []{ ParseCommandArgU32("4294967296"); });
	CheckArgError("Number too large: 101",
		      []{ ParseCommandArgUnsigned("101", 100); });

	/* an out-of-range number and a non-number report the same text here
	   too, because both go through one parser */
	CheckArgError("Boolean (0/1) expected: 2",
		      []{ ParseCommandArgBool("2"); });
	CheckArgError("Boolean (0/1) expected: true",
		      []{ ParseCommandArgBool("true"); });
	CheckArgError("Boolean (0/1) expected: -1",
		      []{ ParseCommandArgBool("-1"); });
	CheckArgError("Boolean (0/1) expected: 1x",
		      []{ ParseCommandArgBool("1x"); });
}

TEST_CASE("[protocol] float and time error texts")
{
	CheckArgError("Float expected: abc", []{ ParseCommandArgFloat("abc"); });
	CheckArgError("Float expected: ", []{ ParseCommandArgFloat(""); });
	CheckArgError("Float expected: .", []{ ParseCommandArgFloat("."); });
	CheckArgError("Float expected: -", []{ ParseCommandArgFloat("-"); });
	/* strtof() would accept these two */
	CheckArgError("Float expected: inf", []{ ParseCommandArgFloat("inf"); });
	CheckArgError("Float expected: nan", []{ ParseCommandArgFloat("nan"); });
	/* strtod() reports the overflow through errno */
	CheckArgError("Number out of range: 1e39",
		      []{ ParseCommandArgFloat("1e39"); });

	/* a seek offset may be negative, a seek position may not - and says
	   so differently */
	CheckArgError("Negative value not allowed: -1",
		      []{ ParseCommandArgSongTime("-1"); });
	CheckArgError("Float expected: x",
		      []{ ParseCommandArgSongTime("x"); });
	CheckArgError("Float expected: -inf",
		      []{ ParseCommandArgSignedSongTime("-inf"); });
}

TEST_CASE("[protocol] range error texts")
{
	/* only the first colon splits, so the tail stays one token and the
	   whole argument is quoted back */
	CheckArgError("Integer or range expected: 1:x",
		      []{ ParseCommandArgRange("1:x"); });
	CheckArgError("Integer or range expected: 1:2:3",
		      []{ ParseCommandArgRange("1:2:3"); });
	CheckArgError("Integer or range expected: ",
		      []{ ParseCommandArgRange(""); });
	CheckArgError("Integer or range expected: :5",
		      []{ ParseCommandArgRange(":5"); });
	/* the ranges do not tolerate the leading plus the int parser skips */
	CheckArgError("Integer or range expected: +1",
		      []{ ParseCommandArgRange("+1"); });
	CheckArgError("Integer or range expected: 1:+5",
		      []{ ParseCommandArgRange("1:+5"); });

	/* a negative bound is a different complaint from a non-number */
	CheckArgError("Number is negative: -2",
		      []{ ParseCommandArgRange("-2"); });
	CheckArgError("Number is negative: -1:5",
		      []{ ParseCommandArgRange("-1:5"); });
	CheckArgError("Number is negative: 1:-5",
		      []{ ParseCommandArgRange("1:-5"); });

	/* a well-formed pair which runs backwards is rejected last */
	CheckArgError("Malformed range: 5:3",
		      []{ ParseCommandArgRange("5:3"); });
}

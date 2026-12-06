// SPDX-License-Identifier: BSD-2-Clause
// Copyright CM4all GmbH
// author: Max Kellermann <max.kellermann@ionos.com>

#include "util/Exception.hxx"

#include <doctest/doctest.h>

#include <exception>
#include <stdexcept>
#include <string>
#include <string_view>

using std::string_view_literals::operator""sv;

TEST_CASE("Exception: full message of a runtime_error")
{
	CHECK(GetFullMessage(std::make_exception_ptr(std::runtime_error("Foo")))
	      == "Foo");
}

TEST_CASE("Exception: full message of a derived error")
{
	class DerivedError : public std::runtime_error {
	public:
		explicit DerivedError(const char *_msg)
			:std::runtime_error(_msg) {}
	};

	CHECK(GetFullMessage(std::make_exception_ptr(DerivedError("Foo")))
	      == "Foo");
}

TEST_CASE("Exception: full message is sanitized and nested")
{
	try {
		try {
			throw " ABC \n DEF ";
		} catch (...) {
			std::throw_with_nested(std::runtime_error{"foo\r\n\tbar"});
		}

		FAIL("the nested exception was not thrown out of the block");
	} catch (...) {
		CHECK(GetFullMessage(std::current_exception())
		      == "foo bar; ABC DEF"sv);
	}
}

TEST_CASE("Exception: inner message")
{
	/* GetInnerMessage() returns const char *, and doctest compares two
	   const char * by address unless
	   DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING is defined, so both
	   sides are spelled as string views. */
	CHECK(std::string_view{
		      GetInnerMessage(std::make_exception_ptr(std::runtime_error{"Foo"}))}
	      == "Foo");

	try {
		throw std::runtime_error{"inner"};
	} catch (const std::exception &e1) {
		CHECK(std::string_view{e1.what()} == "inner");
		CHECK(std::string_view{GetInnerMessage(std::current_exception())}
		      == "inner");

		try {
			std::throw_with_nested(std::runtime_error{"outer"});
		} catch (const std::exception &e2) {
			CHECK(std::string_view{e2.what()} == "outer");
			CHECK(std::string_view{GetInnerMessage(std::current_exception())}
			      == "inner");
		}
	}
}

TEST_CASE("Exception: message of an exception without a message")
{
	/* An int carries no what(), so both accessors fall back to their
	   fallback argument. */
	const auto ep = std::make_exception_ptr(42);
	CHECK(std::string_view{GetInnerMessage(ep)} == "Unknown exception");
	CHECK(std::string_view{GetInnerMessage(ep, "none")} == "none");
	CHECK(GetFullMessage(ep) == "Unknown exception");
	CHECK(GetFullMessage(ep, "none") == "none");
}

TEST_CASE("Exception: FindNested finds a directly thrown type")
{
	struct Foo {};
	struct Bar {};
	struct Derived : Foo {};

	try {
		throw Foo{};
	} catch (...) {
		CHECK(FindNested<Foo>(std::current_exception()) != nullptr);
	}

	try {
		throw Bar{};
	} catch (...) {
		CHECK(FindNested<Foo>(std::current_exception()) == nullptr);
	}

	try {
		throw Derived{};
	} catch (...) {
		CHECK(FindNested<Foo>(std::current_exception()) != nullptr);
	}
}

TEST_CASE("Exception: FindNested finds a type below the outermost one")
{
	struct Foo {};
	struct Bar {};
	struct Derived : Foo {};
	struct Outer {};

	try {
		throw Foo{};
	} catch (...) {
		try {
			std::throw_with_nested(Outer{});
		} catch (...) {
			CHECK(FindNested<Foo>(std::current_exception()) != nullptr);
		}
	}

	try {
		throw Bar{};
	} catch (...) {
		try {
			std::throw_with_nested(Outer{});
		} catch (...) {
			CHECK(FindNested<Foo>(std::current_exception()) == nullptr);
		}
	}

	try {
		throw Derived{};
	} catch (...) {
		try {
			std::throw_with_nested(Outer{});
		} catch (...) {
			CHECK(FindNested<Foo>(std::current_exception()) != nullptr);
		}
	}
}

template<typename T>
static bool
CheckFindRetrowNested(std::exception_ptr e) noexcept
{
	try {
		FindRetrowNested<T>(e);
	} catch (const T &) {
		return true;
	}

	return false;
}

TEST_CASE("Exception: FindRetrowNested with a directly thrown type")
{
	struct Foo {};
	struct Bar {};
	struct Derived : Foo {};

	try {
		throw Foo{};
	} catch (...) {
		CHECK(CheckFindRetrowNested<Foo>(std::current_exception()));
	}

	try {
		throw Bar{};
	} catch (...) {
		CHECK_FALSE(CheckFindRetrowNested<Foo>(std::current_exception()));
	}

	try {
		throw Derived{};
	} catch (...) {
		CHECK(CheckFindRetrowNested<Foo>(std::current_exception()));
	}
}

TEST_CASE("Exception: FindRetrowNested below the outermost type")
{
	struct Foo {};
	struct Bar {};
	struct Derived : Foo {};
	struct Outer {};

	try {
		throw Foo{};
	} catch (...) {
		try {
			std::throw_with_nested(Outer{});
		} catch (...) {
			CHECK(CheckFindRetrowNested<Foo>(std::current_exception()));
		}
	}

	try {
		throw Bar{};
	} catch (...) {
		try {
			std::throw_with_nested(Outer{});
		} catch (...) {
			CHECK_FALSE(CheckFindRetrowNested<Foo>(std::current_exception()));
		}
	}

	try {
		throw Derived{};
	} catch (...) {
		try {
			std::throw_with_nested(Outer{});
		} catch (...) {
			CHECK(CheckFindRetrowNested<Foo>(std::current_exception()));
		}
	}
}

TEST_CASE("Exception: FindRetrowNested below a runtime_error")
{
	struct Foo {};
	struct Bar {};
	struct Derived : Foo {};

	try {
		throw Foo{};
	} catch (...) {
		try {
			std::throw_with_nested(std::runtime_error("X"));
		} catch (...) {
			CHECK(CheckFindRetrowNested<Foo>(std::current_exception()));
		}
	}

	try {
		throw Bar{};
	} catch (...) {
		try {
			std::throw_with_nested(std::runtime_error("X"));
		} catch (...) {
			CHECK_FALSE(CheckFindRetrowNested<Foo>(std::current_exception()));
		}
	}

	try {
		throw Derived{};
	} catch (...) {
		try {
			std::throw_with_nested(std::runtime_error("X"));
		} catch (...) {
			CHECK(CheckFindRetrowNested<Foo>(std::current_exception()));
		}
	}
}

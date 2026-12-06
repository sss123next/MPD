// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "net/Init.hxx"
#include "net/IPv6Address.hxx"
#include "net/ToString.hxx"

#include <doctest/doctest.h>

#include <cstring>
#include <stdexcept>
#include <string>

#ifndef _WIN32
#include <arpa/inet.h>
#endif

/* This one must stay at global scope: doctest evaluates "a == b" inside its
   own templates, where only argument-dependent lookup reaches this operator,
   and the associated namespace of struct in6_addr is the global one -- an
   unnamed namespace nested in it would not be found. */
static bool
operator==(const struct in6_addr &a, const struct in6_addr &b)
{
	return memcmp(&a, &b, sizeof(a)) == 0;
}

namespace {

/* see TestIPv4Address.cxx: inet_ntop() as the independent reference */
std::string
ToString(const struct in6_addr &a)
{
#ifdef _WIN32
	/* on mingw32, the parameter is non-const (PVOID) */
	const auto p = const_cast<struct in6_addr *>(&a);
#else
	const auto p = &a;
#endif

	char buffer[256];
	const char *result = inet_ntop(AF_INET6, p, buffer, sizeof(buffer));
	if (result == nullptr)
		throw std::runtime_error("inet_ntop() failed");
	return result;
}

} // namespace

TEST_CASE("IPv6Address: size")
{
	/* see the note in TestIPv4Address.cxx about the value-initialized
	   object here */
	CHECK(IPv6Address{}.GetSize() == sizeof(struct sockaddr_in6));
}

TEST_CASE("IPv6Address: port")
{
	IPv6Address a(12345);
	CHECK(static_cast<SocketAddress>(a).IsValid());
	CHECK(a.GetPort() == 12345u);

	a.SetPort(42);
	CHECK(a.GetPort() == 42u);
}

TEST_CASE("IPv6Address: mask (numeric)")
{
	CHECK(IPv6Address::MaskFromPrefix(0).GetAddress()
	      == IPv6Address(0, 0, 0, 0, 0, 0, 0, 0, 0).GetAddress());
	CHECK(IPv6Address::MaskFromPrefix(128).GetAddress()
	      == IPv6Address(0xffff, 0xffff, 0xffff, 0xffff,
			     0xffff, 0xffff, 0xffff, 0xffff, 0).GetAddress());
	CHECK(IPv6Address::MaskFromPrefix(127).GetAddress()
	      == IPv6Address(0xffff, 0xffff, 0xffff, 0xffff,
			     0xffff, 0xffff, 0xffff, 0xfffe, 0).GetAddress());
	CHECK(IPv6Address::MaskFromPrefix(64).GetAddress()
	      == IPv6Address(0xffff, 0xffff, 0xffff, 0xffff,
			     0, 0, 0, 0, 0).GetAddress());
	CHECK(IPv6Address::MaskFromPrefix(56).GetAddress()
	      == IPv6Address(0xffff, 0xffff, 0xffff, 0xff00,
			     0, 0, 0, 0, 0).GetAddress());
}

TEST_CASE("IPv6Address: AND")
{
	CHECK((IPv6Address::MaskFromPrefix(128) &
	       IPv6Address::MaskFromPrefix(56)).GetAddress()
	      == IPv6Address::MaskFromPrefix(56).GetAddress());
	CHECK((IPv6Address::MaskFromPrefix(48) &
	       IPv6Address(0x2a00, 0x1450, 0x4001, 0x816,
			   0, 0, 0, 0x200e, 0)).GetAddress()
	      == IPv6Address(0x2a00, 0x1450, 0x4001, 0,
			     0, 0, 0, 0, 0).GetAddress());
	CHECK((IPv6Address::MaskFromPrefix(24) &
	       IPv6Address(0x2a00, 0x1450, 0x4001, 0x816,
			   0, 0, 0, 0x200e, 0)).GetAddress()
	      == IPv6Address(0x2a00, 0x1400, 0, 0,
			     0, 0, 0, 0, 0).GetAddress());
}

TEST_CASE("IPv6Address: octets")
{
	const ScopeNetInit net_init;

	static constexpr auto a = IPv6Address(0x1110, 0x2220, 0x3330, 0x4440,
					      0x5550, 0x6660, 0x7770, 0x8880,
					      1234);
	CHECK(ToString(a.GetAddress()) == "1110:2220:3330:4440:5550:6660:7770:8880");
}

TEST_CASE("IPv6Address: any address")
{
	const ScopeNetInit net_init;

	CHECK(ToString(IPv6Address(1234).GetAddress()) == "::");
	CHECK(ToString(IPv6Address(1234)) == "[::]:1234");
}

TEST_CASE("IPv6Address: port range")
{
	const ScopeNetInit net_init;

	CHECK(IPv6Address(0).GetPort() == 0);
	CHECK(IPv6Address(1).GetPort() == 1);
	CHECK(IPv6Address(1234).GetPort() == 1234);
	CHECK(IPv6Address(0xffff).GetPort() == 0xffff);
}

TEST_CASE("IPv6Address: mask from prefix (string)")
{
	const ScopeNetInit net_init;

	CHECK(ToString(IPv6Address::MaskFromPrefix(0).GetAddress()) == "::");
	CHECK(ToString(IPv6Address::MaskFromPrefix(1).GetAddress()) == "8000::");
	CHECK(ToString(IPv6Address::MaskFromPrefix(8).GetAddress()) == "ff00::");
	CHECK(ToString(IPv6Address::MaskFromPrefix(16).GetAddress()) == "ffff::");
	CHECK(ToString(IPv6Address::MaskFromPrefix(17).GetAddress()) == "ffff:8000::");
	CHECK(ToString(IPv6Address::MaskFromPrefix(32).GetAddress()) == "ffff:ffff::");
	CHECK(ToString(IPv6Address::MaskFromPrefix(64).GetAddress()) == "ffff:ffff:ffff:ffff::");
	/* inet_ntop() differs between libc implementations for this one mask:
	   glibc prints the last group as ":0", macOS collapses it to "::". */
	const std::string printed = ToString(IPv6Address::MaskFromPrefix(112).GetAddress());
	INFO("mask /112 printed as: " << printed);
	const bool acceptable = printed == "ffff:ffff:ffff:ffff:ffff:ffff:ffff:0" ||
				printed == "ffff:ffff:ffff:ffff:ffff:ffff:ffff::";
	CHECK(acceptable);
	CHECK(ToString(IPv6Address::MaskFromPrefix(128).GetAddress()) == "ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff");
}

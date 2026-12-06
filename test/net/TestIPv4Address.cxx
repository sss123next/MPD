// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "net/Init.hxx"
#include "net/IPv4Address.hxx"
#include "net/ToString.hxx"

#include <doctest/doctest.h>

#include <stdexcept>
#include <string>

#ifndef _WIN32
#include <arpa/inet.h>
#endif

namespace {

/* inet_ntop() is the reference here: comparing the numeric address against a
   string we computed ourselves would only prove that both sides share the
   same bug. */
std::string
ToString(const struct in_addr &a)
{
#ifdef _WIN32
	/* on mingw32, the parameter is non-const (PVOID) */
	const auto p = const_cast<struct in_addr *>(&a);
#else
	const auto p = &a;
#endif

	char buffer[256];
	const char *result = inet_ntop(AF_INET, p, buffer, sizeof(buffer));
	if (result == nullptr)
		throw std::runtime_error("inet_ntop() failed");
	return result;
}

} // namespace

TEST_CASE("IPv4Address: size")
{
	/* GetSize() is a compile-time constant of the address type, so the
	   object is value-initialized: the gtest original read it through a
	   default-constructed (indeterminate) instance and needed a
	   -Wmaybe-uninitialized suppression to stay quiet. */
	CHECK(IPv4Address{}.GetSize() == sizeof(struct sockaddr_in));
}

TEST_CASE("IPv4Address: port")
{
	IPv4Address a(12345);
	CHECK(static_cast<SocketAddress>(a).IsValid());
	CHECK(a.GetPort() == 12345u);

	a.SetPort(42);
	CHECK(a.GetPort() == 42u);
}

TEST_CASE("IPv4Address: numeric address")
{
	IPv4Address a(12345);
	CHECK(a.GetNumericAddress() == 0u);
	CHECK(a.GetNumericAddressBE() == 0u);

	a = IPv4Address(192, 168, 1, 2, 42);
	CHECK(a.GetNumericAddress() == 0xc0a80102);
	CHECK(a.GetNumericAddressBE() == ToBE32(0xc0a80102));
}

TEST_CASE("IPv4Address: mask from prefix (numeric)")
{
	CHECK(IPv4Address::MaskFromPrefix(0).GetNumericAddress()
	      == IPv4Address(0, 0, 0, 0, 0).GetNumericAddress());
	CHECK(IPv4Address::MaskFromPrefix(1).GetNumericAddress()
	      == IPv4Address(128, 0, 0, 0, 0).GetNumericAddress());
	CHECK(IPv4Address::MaskFromPrefix(23).GetNumericAddress()
	      == IPv4Address(255, 255, 254, 0, 0).GetNumericAddress());
	CHECK(IPv4Address::MaskFromPrefix(24).GetNumericAddress()
	      == IPv4Address(255, 255, 255, 0, 0).GetNumericAddress());
	CHECK(IPv4Address::MaskFromPrefix(32).GetNumericAddress()
	      == IPv4Address(255, 255, 255, 255, 0).GetNumericAddress());
}

TEST_CASE("IPv4Address: AND")
{
	CHECK((IPv4Address::MaskFromPrefix(32) &
	       IPv4Address(192, 168, 1, 2, 0)).GetNumericAddress()
	      == IPv4Address(192, 168, 1, 2, 0).GetNumericAddress());
	CHECK((IPv4Address::MaskFromPrefix(24) &
	       IPv4Address(192, 168, 1, 2, 0)).GetNumericAddress()
	      == IPv4Address(192, 168, 1, 0, 0).GetNumericAddress());
	CHECK((IPv4Address::MaskFromPrefix(16) &
	       IPv4Address(192, 168, 1, 2, 0)).GetNumericAddress()
	      == IPv4Address(192, 168, 0, 0, 0).GetNumericAddress());
	CHECK((IPv4Address::MaskFromPrefix(8) &
	       IPv4Address(192, 168, 1, 2, 0)).GetNumericAddress()
	      == IPv4Address(192, 0, 0, 0, 0).GetNumericAddress());
	CHECK((IPv4Address::MaskFromPrefix(0) &
	       IPv4Address(192, 168, 1, 2, 0)).GetNumericAddress()
	      == IPv4Address(0, 0, 0, 0, 0).GetNumericAddress());
}

TEST_CASE("IPv4Address: octets")
{
	const ScopeNetInit net_init;

	static constexpr auto a = IPv4Address(11, 22, 33, 44, 1234);
	CHECK(ToString(a.GetAddress()) == "11.22.33.44");
}

TEST_CASE("IPv4Address: any address")
{
	const ScopeNetInit net_init;

	CHECK(ToString(IPv4Address(1234).GetAddress()) == "0.0.0.0");
	CHECK(ToString(IPv4Address(1234)) == "0.0.0.0:1234");
}

TEST_CASE("IPv4Address: port range")
{
	const ScopeNetInit net_init;

	CHECK(IPv4Address(0).GetPort() == 0);
	CHECK(IPv4Address(1).GetPort() == 1);
	CHECK(IPv4Address(1234).GetPort() == 1234);
	CHECK(IPv4Address(0xffff).GetPort() == 0xffff);
}

TEST_CASE("IPv4Address: loopback")
{
	const ScopeNetInit net_init;

	static constexpr auto a = IPv4Address(IPv4Address::Loopback(), 1234);
	CHECK(ToString(a.GetAddress()) == "127.0.0.1");
}

TEST_CASE("IPv4Address: mask from prefix (string)")
{
	const ScopeNetInit net_init;

	CHECK(ToString(IPv4Address::MaskFromPrefix(0).GetAddress()) == "0.0.0.0");
	CHECK(ToString(IPv4Address::MaskFromPrefix(4).GetAddress()) == "240.0.0.0");
	CHECK(ToString(IPv4Address::MaskFromPrefix(8).GetAddress()) == "255.0.0.0");
	CHECK(ToString(IPv4Address::MaskFromPrefix(16).GetAddress()) == "255.255.0.0");
	CHECK(ToString(IPv4Address::MaskFromPrefix(24).GetAddress()) == "255.255.255.0");
	CHECK(ToString(IPv4Address::MaskFromPrefix(31).GetAddress()) == "255.255.255.254");
	CHECK(ToString(IPv4Address::MaskFromPrefix(32).GetAddress()) == "255.255.255.255");
}

TEST_CASE("IPv4Address: numeric")
{
	CHECK(IPv4Address(1, 2, 3, 4, 0).GetNumericAddress() == 0x01020304u);
	CHECK(IPv4Address(1, 2, 3, 4, 0).GetNumericAddressBE() == htonl(0x01020304));
}

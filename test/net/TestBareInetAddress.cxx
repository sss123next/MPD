// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "net/BareInetAddress.hxx"
#include "net/IPv4Address.hxx"
#include "net/StaticSocketAddress.hxx"
#include "net/Features.hxx"

#ifdef HAVE_IPV6
#include "net/IPv6Address.hxx"
#endif

#ifdef HAVE_UN
#include "net/LocalSocketAddress.hxx"
#endif

#include <doctest/doctest.h>

#include <string_view>

using std::string_view_literals::operator""sv;

TEST_CASE("BareInetAddress: CopyFrom unspec")
{
	BareInetAddress address;

	StaticSocketAddress src{};
	CHECK_FALSE(address.CopyFrom(src));

	src.SetSize(1);
	CHECK_FALSE(address.CopyFrom(src));

	src.Clear();
	CHECK_FALSE(address.CopyFrom(src));
}

#ifdef HAVE_UN

TEST_CASE("BareInetAddress: CopyFrom local socket")
{
	BareInetAddress address;

	CHECK_FALSE(address.CopyFrom(LocalSocketAddress{}));
	CHECK_FALSE(address.CopyFrom(LocalSocketAddress{""sv}));
	CHECK_FALSE(address.CopyFrom(LocalSocketAddress{"/foo"sv}));
	CHECK_FALSE(address.CopyFrom(LocalSocketAddress{"@foo"sv}));
}

#endif

TEST_CASE("BareInetAddress: IsV4Mapped")
{
	BareInetAddress v4;
	REQUIRE(v4.CopyFrom(IPv4Address{192, 168, 1, 2, 42}));
	CHECK(v4.IsV4Mapped());

#ifdef HAVE_IPV6
	BareInetAddress v6;
	REQUIRE(v6.CopyFrom(IPv6Address{0x2a00, 0x1450, 0x4001, 0x816, 0, 0, 0, 0x200e, 0}));
	CHECK_FALSE(v6.IsV4Mapped());
#endif // HAVE_IPV6
}

TEST_CASE("BareInetAddress: Parse v4")
{
	BareInetAddress a, b;
	REQUIRE(a.CopyFrom(IPv4Address{192, 168, 1, 2, 42}));
	REQUIRE(b.Parse("192.168.1.2"));
	CHECK(a == b);
}

#ifdef HAVE_IPV6

TEST_CASE("BareInetAddress: Parse v6")
{
	BareInetAddress a, b;
	REQUIRE(a.CopyFrom(IPv6Address{0x2a00, 0x1450, 0x4001, 0x816, 0, 0, 0, 0x200e, 0}));
	REQUIRE(b.Parse("2a00:1450:4001:816::200e"));
	CHECK(a == b);

	REQUIRE(a.CopyFrom(IPv6Address{0, 0, 0, 0, 0, 0, 0, 0, 0}));
	REQUIRE(b.Parse("::"));
	CHECK(a == b);
}

#endif // HAVE_IPV6

TEST_CASE("BareInetAddress: Format")
{
	char buffer[256];

	BareInetAddress v4;
	REQUIRE(v4.CopyFrom(IPv4Address{192, 168, 1, 2, 42}));
	CHECK(std::string_view{v4.Format(buffer)} == "192.168.1.2");

#ifdef HAVE_IPV6
	BareInetAddress v6;
	REQUIRE(v6.CopyFrom(IPv6Address{0x2a00, 0x1450, 0x4001, 0x816, 0, 0, 0, 0x200e, 0}));
	CHECK(std::string_view{v6.Format(buffer)} == "2a00:1450:4001:816::200e");

	REQUIRE(v6.CopyFrom(IPv6Address{0, 0, 0, 0, 0, 0, 0, 0, 0}));
	CHECK(std::string_view{v6.Format(buffer)} == "::");
#endif // HAVE_IPV6
}

TEST_CASE("BareInetAddress: ToNetwork")
{
	char buffer[256];

	BareInetAddress v4;
	REQUIRE(v4.CopyFrom(IPv4Address{192, 168, 255, 255, 42}));
	CHECK(std::string_view{v4.ToNetwork(96).Format(buffer)} == "0.0.0.0");
	CHECK(std::string_view{v4.ToNetwork(112).Format(buffer)} == "192.168.0.0");
	CHECK(std::string_view{v4.ToNetwork(113).Format(buffer)} == "192.168.128.0");
	CHECK(std::string_view{v4.ToNetwork(120).Format(buffer)} == "192.168.255.0");
	CHECK(std::string_view{v4.ToNetwork(124).Format(buffer)} == "192.168.255.240");
	CHECK(std::string_view{v4.ToNetwork(127).Format(buffer)} == "192.168.255.254");
	CHECK(std::string_view{v4.ToNetwork(128).Format(buffer)} == "192.168.255.255");

#ifdef HAVE_IPV6
	BareInetAddress v6;
	REQUIRE(v6.CopyFrom(IPv6Address{0x2a00, 0x1450, 0x4001, 0x816, 0xffff, 0, 0, 0xffff, 0}));
	CHECK(std::string_view{v6.ToNetwork(0).Format(buffer)} == "::");
	CHECK(std::string_view{v6.ToNetwork(48).Format(buffer)} == "2a00:1450:4001::");
	CHECK(std::string_view{v6.ToNetwork(64).Format(buffer)} == "2a00:1450:4001:816::");
	CHECK(std::string_view{v6.ToNetwork(72).Format(buffer)} == "2a00:1450:4001:816:ff00::");
	CHECK(std::string_view{v6.ToNetwork(120).Format(buffer)} == "2a00:1450:4001:816:ffff::ff00");
	CHECK(std::string_view{v6.ToNetwork(127).Format(buffer)} == "2a00:1450:4001:816:ffff::fffe");
	CHECK(std::string_view{v6.ToNetwork(128).Format(buffer)} == "2a00:1450:4001:816:ffff::ffff");
#endif // HAVE_IPV6
}

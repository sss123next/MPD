// SPDX-License-Identifier: BSD-2-Clause
// Copyright CM4all GmbH
// author: Max Kellermann <max.kellermann@ionos.com>

#include "net/MaskedInetAddress.hxx"
#include "net/AllocatedSocketAddress.hxx"
#include "net/IPv4Address.hxx"
#include "net/Literals.hxx"
#include "net/StaticSocketAddress.hxx"
#include "net/Features.hxx"

#ifdef HAVE_IPV6
#include "net/IPv6Address.hxx"
#endif

#ifdef HAVE_UN
#include "net/LocalSocketAddress.hxx"
#endif

#include <doctest/doctest.h>

#include <cassert>
#include <stdexcept>
#include <string_view>

using std::string_view_literals::operator""sv;

#ifdef HAVE_IPV6
static constexpr IPv6Address any_v6{0, 0, 0, 0, 0, 0, 0, 0, 42};
static constexpr IPv6Address localhost_v6{0, 0, 0, 0, 0, 0, 0, 1, 42};
#endif

namespace {

BareInetAddress
MakeBareInet4Address(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
	BareInetAddress address;
	if (!address.CopyFrom(IPv4Address{a, b, c, d, 42}))
		throw std::runtime_error{"BareInetAddress::CopyFrom(IPv4Address) failed"};
	return address;
}

MaskedInetAddress
MakeMaskedInet4Address(uint8_t a, uint8_t b, uint8_t c, uint8_t d,
		       uint_least8_t prefix_length=32)
{
	assert(prefix_length <= 32);

	return {MakeBareInet4Address(a, b, c, d), static_cast<uint_least8_t>(96 + prefix_length)};
}

} // namespace

TEST_CASE("MaskedInetAddress: IPv4 matches")
{
	const auto a = MakeMaskedInet4Address(192, 168, 1, 2);
	CHECK(a.Matches(SocketAddress{"192.168.1.2"_ipv4}));
	CHECK_FALSE(a.Matches(SocketAddress{"192.168.1.3"_ipv4}));
	CHECK_FALSE(a.Matches(SocketAddress{"10.0.0.1"_ipv4}));
#ifdef HAVE_IPV6
	CHECK_FALSE(a.Matches(SocketAddress{any_v6}));
	CHECK_FALSE(a.Matches(SocketAddress{localhost_v6}));
#endif
#ifdef HAVE_UN
	CHECK_FALSE(a.Matches(LocalSocketAddress{"@foo"sv}));
	CHECK_FALSE(a.Matches(LocalSocketAddress{"/run/foo"sv}));
#endif

	const auto b = MakeMaskedInet4Address(192, 168, 1, 0, 24);
	CHECK(b.Matches(SocketAddress{"192.168.1.2"_ipv4}));
	CHECK(b.Matches(SocketAddress{"192.168.1.3"_ipv4}));
	CHECK_FALSE(b.Matches(SocketAddress{"10.0.0.1"_ipv4}));
#ifdef HAVE_IPV6
	CHECK_FALSE(b.Matches(SocketAddress{any_v6}));
	CHECK_FALSE(b.Matches(SocketAddress{localhost_v6}));
#endif
#ifdef HAVE_UN
	CHECK_FALSE(b.Matches(LocalSocketAddress{"@foo"sv}));
	CHECK_FALSE(b.Matches(LocalSocketAddress{"/run/foo"sv}));
#endif

	const auto c = MakeMaskedInet4Address(0, 0, 0, 0);
	CHECK(c.Matches(SocketAddress{"0.0.0.0"_ipv4}));
	CHECK_FALSE(c.Matches(SocketAddress{"192.168.1.2"_ipv4}));
	CHECK_FALSE(c.Matches(SocketAddress{"192.168.1.3"_ipv4}));
	CHECK_FALSE(c.Matches(SocketAddress{"10.0.0.1"_ipv4}));
#ifdef HAVE_IPV6
	CHECK_FALSE(c.Matches(SocketAddress{any_v6}));
	CHECK_FALSE(c.Matches(SocketAddress{localhost_v6}));
#endif
#ifdef HAVE_UN
	CHECK_FALSE(c.Matches(LocalSocketAddress{"@foo"sv}));
	CHECK_FALSE(c.Matches(LocalSocketAddress{"/run/foo"sv}));
#endif

	const auto d = MakeMaskedInet4Address(0, 0, 0, 0, 0);
	CHECK(d.Matches(SocketAddress{"0.0.0.0"_ipv4}));
	CHECK(d.Matches(SocketAddress{"192.168.1.2"_ipv4}));
	CHECK(d.Matches(SocketAddress{"192.168.1.3"_ipv4}));
	CHECK(d.Matches(SocketAddress{"10.0.0.1"_ipv4}));
#ifdef HAVE_IPV6
	CHECK_FALSE(d.Matches(SocketAddress{any_v6}));
	CHECK_FALSE(d.Matches(SocketAddress{localhost_v6}));
#endif
#ifdef HAVE_UN
	CHECK_FALSE(d.Matches(LocalSocketAddress{"@foo"sv}));
	CHECK_FALSE(d.Matches(LocalSocketAddress{"/run/foo"sv}));
#endif
}

TEST_CASE("MaskedInetAddress: CopyFrom unspec")
{
	MaskedInetAddress m;

	StaticSocketAddress src{};
	CHECK_FALSE(m.CopyFrom(src, 0));

	src.SetSize(1);
	CHECK_FALSE(m.CopyFrom(src, 0));
}

TEST_CASE("MaskedInetAddress: CopyFrom v4")
{
	MaskedInetAddress m;

	static constexpr IPv4Address zero{0, 0, 0, 0, 42};
	CHECK(m.CopyFrom(zero, 0));
	CHECK(m.CopyFrom(zero, 16));
	CHECK(m.CopyFrom(zero, 32));
	CHECK_FALSE(m.CopyFrom(zero, 33));

	static constexpr IPv4Address src{192, 168, 1, 0, 42};

	/* host bits not zero */
	CHECK_FALSE(m.CopyFrom(src, 0));
	CHECK_FALSE(m.CopyFrom(src, 16));
	CHECK_FALSE(m.CopyFrom(src, 23));

	/* valid net mask */
	CHECK(m.CopyFrom(src, 24));
	CHECK(m.CopyFrom(src, 25));
	CHECK(m.CopyFrom(src, 32));

	/* prefix too long */
	CHECK_FALSE(m.CopyFrom(src, 33));
	CHECK_FALSE(m.CopyFrom(src, 255));
}

TEST_CASE("MaskedInetAddress: Parse v4")
{
	const auto a = MakeMaskedInet4Address(192, 168, 1, 2);
	const auto b = MakeMaskedInet4Address(192, 168, 1, 0, 24);
	const auto c = MakeMaskedInet4Address(0, 0, 0, 0, 0);

	MaskedInetAddress x;
	REQUIRE(x.Parse("192.168.1.2"));
	CHECK(x == a);
	REQUIRE(x.Parse("192.168.1.2/32"));
	CHECK(x == a);
	REQUIRE(x.Parse("192.168.1.0/24"));
	CHECK(x == b);
	REQUIRE(x.Parse("0.0.0.0/0"));
	CHECK(x == c);

	CHECK_FALSE(x.Parse("192.168.1.2/24"));
	CHECK_FALSE(x.Parse("192.168.1.2/33"));
}

TEST_CASE("MaskedInetAddress: Format v4")
{
	char buffer[256];

	const auto a = MakeMaskedInet4Address(192, 168, 1, 2);
	CHECK(std::string_view{a.Format(buffer)} == "192.168.1.2");

	const auto b = MakeMaskedInet4Address(192, 168, 1, 0, 24);
	CHECK(std::string_view{b.Format(buffer)} == "192.168.1.0/24");

	const auto c = MakeMaskedInet4Address(0, 0, 0, 0, 0);
	CHECK(std::string_view{c.Format(buffer)} == "0.0.0.0/0");
}

#ifdef HAVE_IPV6

TEST_CASE("MaskedInetAddress: IPv6 matches")
{
	const MaskedInetAddress a{IPv6Address{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 0xcdef, 0}, 128};
	CHECK_FALSE(a.Matches(SocketAddress{"192.168.1.2"_ipv4}));
	CHECK_FALSE(a.Matches(SocketAddress{"192.168.1.3"_ipv4}));
	CHECK_FALSE(a.Matches(SocketAddress{any_v6}));
	CHECK_FALSE(a.Matches(SocketAddress{localhost_v6}));
	CHECK(a.Matches(SocketAddress{IPv6Address{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 0xcdef, 42}}));
#ifdef HAVE_UN
	CHECK_FALSE(a.Matches(LocalSocketAddress{"@foo"sv}));
	CHECK_FALSE(a.Matches(LocalSocketAddress{"/run/foo"sv}));
#endif

	const MaskedInetAddress b{IPv6Address{0x1234, 0x5678, 0, 0, 0, 0, 0, 0, 0}, 32};
	CHECK_FALSE(b.Matches(SocketAddress{"192.168.1.2"_ipv4}));
	CHECK_FALSE(b.Matches(SocketAddress{"192.168.1.3"_ipv4}));
	CHECK_FALSE(b.Matches(SocketAddress{any_v6}));
	CHECK_FALSE(b.Matches(SocketAddress{localhost_v6}));
	CHECK(b.Matches(SocketAddress{IPv6Address{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 0xcdef, 42}}));
	CHECK(b.Matches(SocketAddress{IPv6Address{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 1, 42}}));
#ifdef HAVE_UN
	CHECK_FALSE(b.Matches(LocalSocketAddress{"@foo"sv}));
	CHECK_FALSE(b.Matches(LocalSocketAddress{"/run/foo"sv}));
#endif
}

TEST_CASE("MaskedInetAddress: CopyFrom v6")
{
	MaskedInetAddress m;

	static constexpr IPv6Address zero{0, 0, 0, 0, 0, 0, 0, 0, 42};
	CHECK(m.CopyFrom(zero, 0));
	CHECK(m.CopyFrom(zero, 16));
	CHECK(m.CopyFrom(zero, 32));
	CHECK(m.CopyFrom(zero, 127));
	CHECK(m.CopyFrom(zero, 128));
	CHECK_FALSE(m.CopyFrom(zero, 129));

	static constexpr IPv6Address src{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 0, 0};

	/* host bits not zero */
	CHECK_FALSE(m.CopyFrom(src, 0));
	CHECK_FALSE(m.CopyFrom(src, 16));
	CHECK_FALSE(m.CopyFrom(src, 47));

	/* valid net mask */
	CHECK(m.CopyFrom(src, 48));
	CHECK(m.CopyFrom(src, 49));
	CHECK(m.CopyFrom(src, 64));
	CHECK(m.CopyFrom(src, 80));
	CHECK(m.CopyFrom(src, 127));
	CHECK(m.CopyFrom(src, 128));

	/* prefix too long */
	CHECK_FALSE(m.CopyFrom(src, 129));
	CHECK_FALSE(m.CopyFrom(src, 255));
}

TEST_CASE("MaskedInetAddress: CopyFrom host address")
{
	MaskedInetAddress m;

	REQUIRE(m.CopyFrom(IPv4Address{192, 168, 1, 2, 42}));
	CHECK(m == MakeMaskedInet4Address(192, 168, 1, 2));
	CHECK(m.Matches(SocketAddress{"192.168.1.2"_ipv4}));
	CHECK_FALSE(m.Matches(SocketAddress{"192.168.1.3"_ipv4}));

	/* the "any" address matches only itself */
	REQUIRE(m.CopyFrom(IPv4Address{0, 0, 0, 0, 42}));
	CHECK(m.Matches(SocketAddress{"0.0.0.0"_ipv4}));
	CHECK_FALSE(m.Matches(SocketAddress{"192.168.1.2"_ipv4}));

	REQUIRE(m.CopyFrom(any_v6));
	CHECK(m.Matches(SocketAddress{any_v6}));
	CHECK_FALSE(m.Matches(SocketAddress{localhost_v6}));
	CHECK_FALSE(m.Matches(SocketAddress{"192.168.1.2"_ipv4}));

	REQUIRE(m.CopyFrom(localhost_v6));
	CHECK(m.Matches(SocketAddress{localhost_v6}));
	CHECK_FALSE(m.Matches(SocketAddress{any_v6}));

	StaticSocketAddress unspec{};
	CHECK_FALSE(m.CopyFrom(unspec));
}

TEST_CASE("MaskedInetAddress: Parse v6")
{
	const MaskedInetAddress a{IPv6Address{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 0xcdef, 0}, 128};
	const MaskedInetAddress b{IPv6Address{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 0, 0}, 48};

	MaskedInetAddress x;
	REQUIRE(x.Parse("1234:5678:90ab::cdef"));
	CHECK(x == a);
	REQUIRE(x.Parse("1234:5678:90ab::cdef/128"));
	CHECK(x == a);
	REQUIRE(x.Parse("1234:5678:90ab::/48"));
	CHECK(x == b);

	CHECK_FALSE(x.Parse("1234:5678:90ab::cdef/127"));
	CHECK_FALSE(x.Parse("1234:5678:90ab::cdef/129"));
}

TEST_CASE("MaskedInetAddress: Format v6")
{
	char buffer[256];

	const MaskedInetAddress a{IPv6Address{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 0xcdef, 0}, 128};
	CHECK(std::string_view{a.Format(buffer)} == "1234:5678:90ab::cdef");

	const MaskedInetAddress b{IPv6Address{0x1234, 0x5678, 0x90ab, 0, 0, 0, 0, 0, 0}, 48};
	CHECK(std::string_view{b.Format(buffer)} == "1234:5678:90ab::/48");
}

#endif // HAVE_IPV6

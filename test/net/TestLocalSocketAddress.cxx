// SPDX-License-Identifier: BSD-2-Clause
// author: Max Kellermann <max.kellermann@gmail.com>

#include "net/AllocatedSocketAddress.hxx"
#include "net/LocalSocketAddress.hxx"
#include "net/ToString.hxx"

#include <doctest/doctest.h>

#include <cstring>
#include <string_view>

#include <sys/un.h>

using std::string_view_literals::operator""sv;

TEST_CASE("LocalSocketAddress: path via SetLocal")
{
	const char *path = "/run/foo/bar.socket";
	LocalSocketAddress a;
	a.SetLocal(path);
	CHECK(static_cast<SocketAddress>(a).IsValid());
	CHECK(a.GetFamily() == AF_LOCAL);
	CHECK(ToString(a) == path);
	CHECK(a.GetLocalRaw() == "/run/foo/bar.socket\0"sv);
	CHECK(std::string_view{a.GetLocalPath()} == path);

	const struct sockaddr *const sa = a;
	const auto &sun = *(const struct sockaddr_un *)sa;
	CHECK(std::string_view{sun.sun_path} == path);
	CHECK(sun.sun_path + strlen(path) + 1 == (const char *)sa + a.GetSize());
}

TEST_CASE("LocalSocketAddress: path from constexpr literal")
{
	static constexpr const char *path = "/run/foo/bar.socket";
	static constexpr LocalSocketAddress a{path};
	CHECK(a.IsDefined());
	CHECK(a.GetFamily() == AF_LOCAL);
	CHECK(ToString(a) == path);
	CHECK(a.GetLocalRaw() == "/run/foo/bar.socket\0"sv);
	CHECK(std::string_view{a.GetLocalPath()} == path);

	const struct sockaddr *const sa = a;
	const auto &sun = *(const struct sockaddr_un *)sa;
	CHECK(std::string_view{sun.sun_path} == path);
	CHECK(sun.sun_path + strlen(path) + 1 == (const char *)sa + a.GetSize());
}

TEST_CASE("LocalSocketAddress: path in AllocatedSocketAddress")
{
	const char *path = "/run/foo/bar.socket";
	AllocatedSocketAddress a;
	a.SetLocal(path);
	CHECK(a.IsDefined());
	CHECK_FALSE(a.IsNull());
	CHECK(a.GetFamily() == AF_LOCAL);
	CHECK(ToString(a) == path);
	CHECK(a.GetLocalRaw() == "/run/foo/bar.socket\0"sv);
	CHECK(std::string_view{a.GetLocalPath()} == path);

	const auto &sun = *(const struct sockaddr_un *)a.GetAddress();
	CHECK(std::string_view{sun.sun_path} == path);
	CHECK(sun.sun_path + strlen(path) + 1 == (const char *)a.GetAddress() + a.GetSize());
}

#ifdef __linux__

TEST_CASE("LocalSocketAddress: abstract socket via SetLocal")
{
	const char *path = "@foo.bar";
	LocalSocketAddress a;
	a.SetLocal(path);
	CHECK(static_cast<SocketAddress>(a).IsValid());
	CHECK(a.IsDefined());
	CHECK(a.GetFamily() == AF_LOCAL);
	CHECK(ToString(a) == path);
	CHECK(a.GetLocalRaw() == "\0foo.bar"sv);
	CHECK(a.GetLocalPath() == nullptr);

	const struct sockaddr *const sa = a;
	const auto &sun = *(const struct sockaddr_un *)sa;

	/* Linux's abstract sockets start with a null byte, ... */
	CHECK(sun.sun_path[0] == 0);

	/* ... but are not null-terminated, so the size (not a strlen()) has to
	   delimit the name: comparing the end pointer is the assertion that
	   would break first if SetLocal() padded the name. */
	CHECK(memcmp(sun.sun_path + 1, path + 1, strlen(path) - 1) == 0);
	CHECK(sun.sun_path + strlen(path) == (const char *)sa + a.GetSize());
}

TEST_CASE("LocalSocketAddress: abstract socket in AllocatedSocketAddress")
{
	const char *path = "@foo.bar";
	AllocatedSocketAddress a;
	a.SetLocal(path);
	CHECK_FALSE(a.IsNull());
	CHECK(static_cast<SocketAddress>(a).IsValid());
	CHECK(a.IsDefined());
	CHECK(a.GetFamily() == AF_LOCAL);
	CHECK(ToString(a) == path);
	CHECK(a.GetLocalRaw() == "\0foo.bar"sv);
	CHECK(a.GetLocalPath() == nullptr);

	const auto &sun = *(const struct sockaddr_un *)a.GetAddress();

	/* Linux's abstract sockets start with a null byte, ... */
	CHECK(sun.sun_path[0] == 0);

	/* ... but are not null-terminated */
	CHECK(memcmp(sun.sun_path + 1, path + 1, strlen(path) - 1) == 0);
	CHECK(sun.sun_path + strlen(path) == (const char *)a.GetAddress() + a.GetSize());
}

#endif

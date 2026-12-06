// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Unit tests for class RewindInputStream.
 */

#include "input/RewindInputStream.hxx"
#include "input/InputStream.hxx"
#include "thread/Mutex.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <span>

namespace {

class StringInputStream final : public InputStream {
	const char *data;
	size_t remaining;

public:
	StringInputStream(const char *_uri,
			  Mutex &_mutex,
			  const char *_data)
		:InputStream(_uri, _mutex),
		 data(_data), remaining(strlen(data)) {
		SetReady();
	}

	/* virtual methods from InputStream */
	bool IsEOF() const noexcept override {
		return remaining == 0;
	}

	size_t Read(std::unique_lock<Mutex> &,
		    std::span<std::byte> dest) override {
		size_t nbytes = std::min(remaining, dest.size());
		memcpy(dest.data(), data, nbytes);
		data += nbytes;
		remaining -= nbytes;
		offset += nbytes;
		return nbytes;
	}
};

} // namespace

TEST_CASE("[input] RewindInputStream: Basic")
{
	Mutex mutex;

	auto *sis =
		new StringInputStream("foo://", mutex,
				      "foo bar");
	CHECK(sis->IsReady());

	auto ris = input_rewind_open(InputStreamPtr(sis));
	CHECK(ris.get() != sis);
	CHECK(ris != nullptr);

	std::unique_lock lock{mutex};

	ris->Update();
	CHECK(ris->IsReady());
	CHECK(!ris->KnownSize());
	CHECK_EQ(offset_type(0), ris->GetOffset());

	char buffer[16];
	size_t nbytes = ris->Read(lock, std::as_writable_bytes(std::span{buffer}.first(2)));
	CHECK_EQ(size_t(2), nbytes);
	CHECK_EQ('f', buffer[0]);
	CHECK_EQ('o', buffer[1]);
	CHECK_EQ(offset_type(2), ris->GetOffset());
	CHECK(!ris->IsEOF());

	nbytes = ris->Read(lock, std::as_writable_bytes(std::span{buffer}.first(2)));
	CHECK_EQ(size_t(2), nbytes);
	CHECK_EQ('o', buffer[0]);
	CHECK_EQ(' ', buffer[1]);
	CHECK_EQ(offset_type(4), ris->GetOffset());
	CHECK(!ris->IsEOF());

	ris->Seek(lock, 1);
	CHECK_EQ(offset_type(1), ris->GetOffset());
	CHECK(!ris->IsEOF());

	nbytes = ris->Read(lock, std::as_writable_bytes(std::span{buffer}.first(2)));
	CHECK_EQ(size_t(2), nbytes);
	CHECK_EQ('o', buffer[0]);
	CHECK_EQ('o', buffer[1]);
	CHECK_EQ(offset_type(3), ris->GetOffset());
	CHECK(!ris->IsEOF());

	ris->Seek(lock, 0);
	CHECK_EQ(offset_type(0), ris->GetOffset());
	CHECK(!ris->IsEOF());

	nbytes = ris->Read(lock, std::as_writable_bytes(std::span{buffer}.first(2)));
	CHECK_EQ(size_t(2), nbytes);
	CHECK_EQ('f', buffer[0]);
	CHECK_EQ('o', buffer[1]);
	CHECK_EQ(offset_type(2), ris->GetOffset());
	CHECK(!ris->IsEOF());

	nbytes = ris->Read(lock, std::as_writable_bytes(std::span{buffer}));
	CHECK_EQ(size_t(2), nbytes);
	CHECK_EQ('o', buffer[0]);
	CHECK_EQ(' ', buffer[1]);
	CHECK_EQ(offset_type(4), ris->GetOffset());
	CHECK(!ris->IsEOF());

	nbytes = ris->Read(lock, std::as_writable_bytes(std::span{buffer}));
	CHECK_EQ(size_t(3), nbytes);
	CHECK_EQ('b', buffer[0]);
	CHECK_EQ('a', buffer[1]);
	CHECK_EQ('r', buffer[2]);
	CHECK_EQ(offset_type(7), ris->GetOffset());
	CHECK(ris->IsEOF());

	ris->Seek(lock, 3);
	CHECK_EQ(offset_type(3), ris->GetOffset());
	CHECK(!ris->IsEOF());

	nbytes = ris->Read(lock, std::as_writable_bytes(std::span{buffer}));
	CHECK_EQ(size_t(4), nbytes);
	CHECK_EQ(' ', buffer[0]);
	CHECK_EQ('b', buffer[1]);
	CHECK_EQ('a', buffer[2]);
	CHECK_EQ('r', buffer[3]);
	CHECK_EQ(offset_type(7), ris->GetOffset());
	CHECK(ris->IsEOF());
}

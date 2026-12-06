// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "input/AsyncInputStream.hxx"
#include "input/Handler.hxx"
#include "thread/Mutex.hxx"
#include "thread/Cond.hxx"
#include "tag/Tag.hxx"
#include "event/Call.hxx"
#include "event/DeferEvent.hxx"
#include "event/Thread.hxx"
#include "net/TimeoutError.hxx"
#include "util/ByteSizes.hxx"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include <fmt/format.h>

using namespace std::chrono_literals;

/**
 * How long to wait for an event before failing.  Waits are limited
 * so a lost wakeup fails the test instead of hanging it.
 */
static constexpr auto TIMEOUT = 5s;

static constexpr std::size_t BUFFER_SIZE = 64_KiB;
static constexpr std::size_t RESUME_AT = 16_KiB;

static constexpr std::byte
PatternAt(offset_type offset) noexcept
{
	return std::byte(static_cast<uint32_t>(offset * 2654435761U) >> 24);
}

static constexpr void
FillPattern(std::span<std::byte> dest, offset_type offset) noexcept
{
	for (auto &i : dest)
		i = PatternAt(offset++);
}

struct FakeOptions {
	offset_type size = offset_type{1} << 20;

	std::size_t chunk_size = 4_KiB;

	/**
	 * Fail when production reaches this offset.
	 */
	offset_type fail_at = std::numeric_limits<offset_type>::max();

	bool known_size = true;

	bool seekable = true;
};

namespace {

/**
 * An #AsyncInputStream which produces a deterministic byte pattern in
 * the I/O thread, one chunk per #EventLoop iteration, and pauses when
 * the buffer is full, like a real network stream.
 */
class FakeAsyncInputStream final
	: public AsyncInputStream, InputStreamHandler
{
	DeferEvent produce_event;

	const FakeOptions options;

	/**
	 * The offset of the next byte to be produced.
	 */
	offset_type next_offset = 0;

	/**
	 * Alternate between AppendToBuffer() and
	 * PrepareWriteBuffer()/CommitWriteBuffer().
	 */
	bool use_prepare = false;

public:
	/**
	 * Signalled (with #mutex locked) on every state change.
	 */
	Cond cond;

	/* protected by #mutex */
	unsigned n_resume = 0, n_seek = 0;

	/**
	 * Let DoSeek()/DoResume() throw (protected by #mutex).
	 */
	bool fail_seek = false, fail_resume = false;

	FakeAsyncInputStream(EventLoop &event_loop, Mutex &_mutex,
			     const FakeOptions &_options={})
		:AsyncInputStream(event_loop, "fake://", _mutex,
				  BUFFER_SIZE, RESUME_AT),
		 produce_event(event_loop, BIND_THIS_METHOD(OnProduce)),
		 options(_options)
	{
		SetHandler(this);

		BlockingCall(event_loop, [this]{
			const std::lock_guard lock{mutex};
			if (options.known_size)
				size = options.size;
			seekable = options.seekable;
			SetReady();
			produce_event.Schedule();
		});
	}

	~FakeAsyncInputStream() noexcept override {
		BlockingCall(GetEventLoop(), [this]{
			produce_event.Cancel();
		});
	}

	using AsyncInputStream::IsPaused;

	void InjectTag() {
		BlockingCall(GetEventLoop(), [this]{
			const std::lock_guard lock{mutex};
			SetTag(std::make_unique<Tag>());
		});
	}

	/**
	 * Caller must lock the mutex.
	 */
	offset_type GetNextOffset() const noexcept {
		return next_offset;
	}

protected:
	/* virtual methods from AsyncInputStream */
	void DoResume() override {
		++n_resume;

		if (fail_resume)
			throw std::runtime_error{"Fake resume error"};

		produce_event.Schedule();
		cond.notify_all();
	}

	void DoSeek(offset_type new_offset) override {
		++n_seek;

		if (fail_seek) {
			/* like the "curl" plugin, which has already
			   freed its request at this point */
			produce_event.Cancel();
			throw std::runtime_error{"Fake seek error"};
		}

		next_offset = offset = new_offset;
		produce_event.Schedule();
		SeekDone();
	}

private:
	void OnProduce() noexcept;

	/* virtual methods from InputStreamHandler */
	void OnInputStreamReady() noexcept override {
		cond.notify_all();
	}

	void OnInputStreamAvailable() noexcept override {
		cond.notify_all();
	}
};

void
FakeAsyncInputStream::OnProduce() noexcept
{
	const std::lock_guard lock{mutex};

	if (next_offset >= options.size) {
		SetClosed();
		InvokeOnAvailable();
		return;
	}

	if (next_offset >= options.fail_at) {
		PostponeError(std::make_exception_ptr(std::runtime_error{"Fake error"}));
		return;
	}

	const std::size_t space = GetBufferSpace();
	if (space == 0) {
		Pause();
		cond.notify_all();
		return;
	}

	std::size_t nbytes = std::min<offset_type>({
			options.chunk_size,
			space,
			options.size - next_offset,
			options.fail_at - next_offset,
		});

	if (use_prepare) {
		const auto w = PrepareWriteBuffer();
		nbytes = std::min(nbytes, w.size());
		FillPattern(w.first(nbytes), next_offset);
		CommitWriteBuffer(nbytes);
	} else {
		std::vector<std::byte> v(nbytes);
		FillPattern(v, next_offset);
		AppendToBuffer(v);
	}

	use_prepare = !use_prepare;
	next_offset += nbytes;
	produce_event.Schedule();
}

/**
 * Like InputStream::Read(), but with a timeout.
 */
static std::size_t
ReadWithTimeout(FakeAsyncInputStream &is, std::unique_lock<Mutex> &lock,
		std::span<std::byte> dest)
{
	if (!is.cond.wait_for(lock, TIMEOUT, [&is]{ return is.IsAvailable(); }))
		throw TimeoutError{};

	return is.Read(lock, dest);
}

/**
 * Read up to the specified number of bytes (less at the end of the
 * stream) and verify them.
 *
 * @return an empty string on success, the reason of the failure
 *	otherwise (the meson-era test returned
 *	::testing::AssertionResult and streamed the reason into it;
 *	doctest has no such type, and no streaming operator after the
 *	assertion macro either, so the message travels as a string and
 *	the caller prints it with CHECK_MESSAGE)
 */
static std::string
ReadAndVerify(FakeAsyncInputStream &is, std::unique_lock<Mutex> &lock,
	      offset_type length, std::size_t read_size=4096)
{
	if (is.KnownSize())
		length = std::min(length, is.GetSize() - is.GetOffset());

	std::vector<std::byte> buffer(read_size);

	while (length > 0) {
		const auto offset = is.GetOffset();
		const auto dest = std::span{buffer}.first(std::min<offset_type>(length, read_size));
		const std::size_t nbytes = ReadWithTimeout(is, lock, dest);
		if (nbytes == 0) {
			if (!is.KnownSize() && is.IsEOF())
				break;

			return fmt::format("Premature end at offset {}", offset);
		}

		if (is.GetOffset() != offset + nbytes)
			return fmt::format("Wrong offset {} after reading {} bytes at {}",
					   is.GetOffset(), nbytes, offset);

		for (std::size_t i = 0; i < nbytes; ++i)
			if (dest[i] != PatternAt(offset + i))
				return fmt::format("Wrong data at offset {}", offset + i);

		length -= nbytes;
	}

	return {};
}

static std::string
ReadToEnd(FakeAsyncInputStream &is, std::unique_lock<Mutex> &lock,
	  std::size_t read_size=4096)
{
	if (auto error = ReadAndVerify(is, lock, std::numeric_limits<offset_type>::max(), read_size);
	    !error.empty())
		return error;

	std::byte buffer[16];
	if (const std::size_t nbytes = ReadWithTimeout(is, lock, buffer); nbytes != 0)
		return fmt::format("Read {} bytes past the end", nbytes);

	if (!is.IsEOF())
		return "Not EOF";

	return {};
}

/**
 * Wait until the stream has filled the buffer and paused, or until
 * all data has been produced.
 */
static bool
WaitFull(FakeAsyncInputStream &is, std::unique_lock<Mutex> &lock)
{
	return is.cond.wait_for(lock, TIMEOUT, [&is]{
		return is.IsPaused() || is.GetNextOffset() >= is.GetSize();
	});
}

/**
 * Wait until the I/O thread has handled all pending events.
 */
static void
Flush(FakeAsyncInputStream &is, std::unique_lock<Mutex> &lock)
{
	lock.unlock();
	BlockingCall(is.GetEventLoop(), []{});
	lock.lock();
}

/**
 * The gtest fixture #AsyncInputStreamTest: the #EventThread is
 * started once both it and the #Mutex are constructed, which is what
 * SetUp() did there.
 */
struct AsyncInputStreamFixture {
	EventThread thread;
	Mutex mutex;

	AsyncInputStreamFixture() {
		thread.Start();
	}

	EventLoop &GetEventLoop() noexcept {
		return thread.GetEventLoop();
	}
};

} // namespace

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: ReadAll")
{
	for (const std::size_t chunk_size : {7U, 4096U, 5000U, 1U << 20}) {
		FakeAsyncInputStream is{GetEventLoop(), mutex, {.chunk_size = chunk_size}};
		std::unique_lock lock{mutex};

		/* let it pause, so it must be resumed */
		REQUIRE(WaitFull(is, lock));
		REQUIRE(is.IsPaused());

		const auto error = ReadToEnd(is, lock, 1000);
		CHECK_MESSAGE(error.empty(), "chunk_size=" << chunk_size << ' ' << error);
		CHECK_EQ(is.n_seek, 0U);
		CHECK_GT(is.n_resume, 0U);
	}
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SmallerThanBuffer")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex, {.size = 1000}};
	std::unique_lock lock{mutex};

	REQUIRE(WaitFull(is, lock));
	CHECK(!is.IsPaused());
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
	CHECK_EQ(is.n_resume, 0U);
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: Empty")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex, {.size = 0}};
	std::unique_lock lock{mutex};

	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekNoop")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	const auto e1 = ReadAndVerify(is, lock, 1000);
	REQUIRE_MESSAGE(e1.empty(), e1);
	is.Seek(lock, 1000);
	CHECK_EQ(is.n_seek, 0U);
	const auto e2 = ReadAndVerify(is, lock, 1000);
	CHECK_MESSAGE(e2.empty(), e2);
}

/**
 * Seek forward into the buffered data; this must not ask the
 * implementation to seek.
 */
TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekWithinBuffer")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	REQUIRE(WaitFull(is, lock));
	REQUIRE(is.IsPaused());

	is.Seek(lock, 1234);
	CHECK_EQ(is.GetOffset(), 1234U);
	CHECK_EQ(is.n_seek, 0U);
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

/**
 * Seek forward to exactly the end of the buffered data while the
 * stream is paused.  This drains the buffer without Read(), and the
 * stream must still be resumed.
 */
TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekDrainsFullBuffer")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	REQUIRE(WaitFull(is, lock));
	REQUIRE(is.IsPaused());

	const auto end_of_buffer = is.GetNextOffset();
	REQUIRE_GT(end_of_buffer, RESUME_AT);

	is.Seek(lock, end_of_buffer);
	CHECK_EQ(is.GetOffset(), end_of_buffer);
	CHECK_EQ(is.n_seek, 0U);
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

/**
 * Seek forward to just below the resume threshold.
 */
TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekBelowResumeThreshold")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	REQUIRE(WaitFull(is, lock));
	REQUIRE(is.IsPaused());

	is.Seek(lock, is.GetNextOffset() - RESUME_AT + 1);
	CHECK_EQ(is.n_seek, 0U);
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekBeyondBuffer")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	REQUIRE(WaitFull(is, lock));
	REQUIRE(is.IsPaused());

	is.Seek(lock, is.GetNextOffset() + 1);
	CHECK_EQ(is.n_seek, 1U);
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekBackward")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	const auto e1 = ReadAndVerify(is, lock, 10000);
	REQUIRE_MESSAGE(e1.empty(), e1);
	is.Seek(lock, 5000);
	CHECK_EQ(is.n_seek, 1U);
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekToEnd")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	is.Seek(lock, is.GetSize());
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

/**
 * Seek after the stream has been closed at the end.
 */
TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekAfterEOF")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex, {.size = 100000}};
	std::unique_lock lock{mutex};

	const auto e1 = ReadToEnd(is, lock);
	REQUIRE_MESSAGE(e1.empty(), e1);

	is.Seek(lock, 1234);
	CHECK_EQ(is.n_seek, 1U);
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: Error")
{
	static constexpr offset_type FAIL_AT = 200000;
	FakeAsyncInputStream is{GetEventLoop(), mutex, {.fail_at = FAIL_AT}};
	std::unique_lock lock{mutex};

	CHECK_THROWS_AS((void)ReadAndVerify(is, lock, is.GetSize()), std::runtime_error);
	CHECK_LE(is.GetOffset(), FAIL_AT);

	/* the stream can recover by seeking */
	is.Seek(lock, 1000);
	const auto error = ReadAndVerify(is, lock, 1000);
	CHECK_MESSAGE(error.empty(), error);
}

/**
 * Random reads and seeks, including seeks to the end of the buffer
 * while paused.
 */
TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: Random")
{
	static constexpr offset_type SIZE_ = offset_type{1} << 20;

	for (unsigned seed = 0; seed < 8; ++seed) {
		/* the scope: doctest keeps an INFO() message until its
		   scope ends, so a loop must open one per iteration to
		   avoid printing every previous seed (gtest's
		   SCOPED_TRACE did this by itself) */
		{
			INFO("seed=" << seed);

			std::mt19937 rng{seed};
			const std::size_t chunk_size =
				std::uniform_int_distribution<std::size_t>{1, 20000}(rng);

			FakeAsyncInputStream is{GetEventLoop(), mutex,
						{.size = SIZE_, .chunk_size = chunk_size}};
			std::unique_lock lock{mutex};

			for (unsigned i = 0; i < 200; ++i) {
				switch (std::uniform_int_distribution{0, 4}(rng)) {
				case 0: {
					const auto error = ReadAndVerify(is, lock,
									  std::uniform_int_distribution<offset_type>{1, 100000}(rng),
									  std::uniform_int_distribution<std::size_t>{1, 8192}(rng));
					REQUIRE_MESSAGE(error.empty(), error);
					break;
				}

				case 1:
					is.Seek(lock, std::uniform_int_distribution<offset_type>{0, SIZE_}(rng));
					break;

				case 2:
					is.Seek(lock, std::min(SIZE_, is.GetOffset() +
							       std::uniform_int_distribution<offset_type>{0, 2 * BUFFER_SIZE}(rng)));
					break;

				case 3:
					/* seek to the end of the buffer */
					REQUIRE(WaitFull(is, lock));
					is.Seek(lock, is.GetNextOffset());
					break;

				case 4:
					/* seek into the buffer near the resume
					   threshold */
					REQUIRE(WaitFull(is, lock));
					is.Seek(lock, std::clamp<offset_type>(is.GetNextOffset() - RESUME_AT - 1 +
									     std::uniform_int_distribution<offset_type>{0, 2}(rng),
									     is.GetOffset(), SIZE_));
					break;
				}

				const auto error = ReadAndVerify(is, lock, 1);
				REQUIRE_MESSAGE(error.empty(), error);
			}

			const auto error = ReadToEnd(is, lock);
			CHECK_MESSAGE(error.empty(), error);
		}
	}
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: UnknownSize")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex,
				{.size = 100000, .known_size = false}};
	std::unique_lock lock{mutex};

	CHECK(!is.KnownSize());
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
	CHECK_EQ(is.GetOffset(), 100000U);
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: NotSeekable")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex, {.seekable = false}};
	std::unique_lock lock{mutex};

	const auto e1 = ReadAndVerify(is, lock, 1000);
	REQUIRE_MESSAGE(e1.empty(), e1);
	is.Seek(lock, 1000);
	CHECK_THROWS_AS(is.Seek(lock, 0), std::runtime_error);
	CHECK_EQ(is.n_seek, 0U);
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

/**
 * The stream must be resumed when the buffer gets below the
 * threshold, and not earlier.
 */
TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: ResumeThreshold")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	REQUIRE(WaitFull(is, lock));
	REQUIRE(is.IsPaused());

	const auto buffered = is.GetNextOffset() - is.GetOffset();
	REQUIRE_GT(buffered, RESUME_AT);

	{
		const auto error = ReadAndVerify(is, lock, buffered - RESUME_AT);
		REQUIRE_MESSAGE(error.empty(), error);
	}
	Flush(is, lock);
	CHECK(is.IsPaused());
	CHECK_EQ(is.n_resume, 0U);

	{
		const auto error = ReadAndVerify(is, lock, 1);
		REQUIRE_MESSAGE(error.empty(), error);
	}
	Flush(is, lock);
	CHECK_EQ(is.n_resume, 1U);

	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

/**
 * After DoSeek() has failed, Read() must not wait forever.
 */
TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: SeekError")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	const auto e1 = ReadAndVerify(is, lock, 10000);
	REQUIRE_MESSAGE(e1.empty(), e1);

	is.fail_seek = true;
	CHECK_THROWS_AS(is.Seek(lock, 0), std::runtime_error);

	std::byte buffer[16];
	CHECK_EQ(ReadWithTimeout(is, lock, buffer), 0U);
	CHECK(is.IsEOF());

	/* a successful seek reopens the stream */
	is.fail_seek = false;
	is.Seek(lock, 1000);
	const auto error = ReadToEnd(is, lock);
	CHECK_MESSAGE(error.empty(), error);
}

/**
 * After DoResume() has failed, the error is reported, the remaining
 * buffered data can be read, and then Read() reports end-of-file
 * instead of waiting forever.
 */
TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: ResumeError")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	std::unique_lock lock{mutex};

	REQUIRE(WaitFull(is, lock));
	REQUIRE(is.IsPaused());

	const auto end = is.GetNextOffset();
	is.fail_resume = true;

	std::byte buffer[4096];
	bool error = false;
	while (true) {
		std::size_t nbytes;
		try {
			nbytes = ReadWithTimeout(is, lock, buffer);
		} catch (const std::runtime_error &) {
			CHECK(!error);
			error = true;
			continue;
		}

		if (nbytes == 0)
			break;
	}

	CHECK(error);
	CHECK_EQ(is.GetOffset(), end);
	CHECK(is.IsEOF());
}

TEST_CASE_FIXTURE(AsyncInputStreamFixture, "[input] AsyncInputStream: Tag")
{
	FakeAsyncInputStream is{GetEventLoop(), mutex};
	is.InjectTag();

	std::unique_lock lock{mutex};
	CHECK(is.ReadTag() != nullptr);
	CHECK(is.ReadTag() == nullptr);
}

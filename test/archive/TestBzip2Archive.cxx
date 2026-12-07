// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Why this file is new and not a port.
 *
 * The meson reference had test/test_archive_bzip2.sh: it compressed the
 * repository's own meson.build with the bzip2 command line program and
 * diffed what ./test/run_input printed for "<archive>.bz2/<member>"
 * against the original.  None of those three props survives here:
 * meson.build was deleted when the build system moved to CMake, run_input is
 * a manual debugging tool (event thread, command line parser, config file
 * auto-load) which this suite does not build, and meson registered the
 * script only after find_program('bzip2') had succeeded.
 *
 * The assertion underneath it is still worth having, so it is written from
 * scratch instead: a path of the form "<file>.bz2/<member>" must open as the
 * decompressed contents of <file>.  Two differences from the script.  The
 * compressed bytes are a fixture inside this file rather than something a
 * tool produces at run time, so the test states what it compares against and
 * needs no compressor installed.  And the read goes through the same
 * InputStream the server would use, so the plugin, the member lookup and the
 * decompression loop are covered by one expectation.
 */

#include "archive/ArchiveFile.hxx"
#include "archive/ArchiveList.hxx"
#include "archive/ArchivePlugin.hxx"
#include "archive/ArchiveVisitor.hxx"
#include "archive/plugins/Bzip2ArchivePlugin.hxx"
#include "config/Data.hxx"
#include "event/Thread.hxx"
#include "fs/AllocatedPath.hxx"
#include "input/Init.hxx"
#include "input/InputStream.hxx"
#include "input/LocalOpen.hxx"
#include "input/plugins/ArchiveInputPlugin.hxx"
#include "thread/Mutex.hxx"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

/*
 * The expected output.  The array in CompressedPayload() is this exact text
 * compressed once by "bzip2 -9" (bzip2 1.0.8).  The first read-back case
 * compares the archive against this literal, so the pair cannot drift apart
 * quietly: a fixture regenerated from different text turns that case red
 * instead of silently testing a stale combination.
 */
static constexpr std::string_view kPlaintext = R"PL(MPD archive test payload
========================

This text is the reference output of the bzip2 archive plugin test.  The
bytes below were compressed once with the reference bzip2 program and are
stored in TestBzip2Archive.cxx as a byte array, so the fixture does not
depend on a compressor being installed while the suite runs, and a green run
cannot be blamed on whatever version of bzip2 happens to be in the box.

entry: 01-Opus-48000-2.opus
entry: 02-Vorbis-44100-2.ogg
entry: 03-FLAC-96000-2.flac
entry: 04-WavPack-44100-2.wv
entry: 05-Wave-44100-2.wav
entry: 01-Opus-48000-2.opus
entry: 02-Vorbis-44100-2.ogg
entry: 03-FLAC-96000-2.flac

Line of digits:   0123456789 0123456789 0123456789 0123456789 0123456789
Line of letters:  aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa
Line of marks:    !"#$%&'()*+,-./:;<=>?@[]^_`{|}~ !"#$%&'()*+,-./:;<=>?@
Line of words:    the quick brown fox jumps over the lazy dog THE QUICK
Line of bits:     1001100110011001 0110011001100110 1001100110011001

A long run of the same character, because bzip2 runs the input through
run-length encoding before the Burrows-Wheeler transform: cccccccccccccccc
cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc

End of payload, compressed by the reference program and read back by the
plugin under test.
)PL";

/** The same text as compressed by "bzip2 -9", 721 bytes. */
static const std::vector<std::byte> &
CompressedPayload()
{
	static const std::vector<std::byte> compressed = []{
		static const unsigned char bytes[] = {
			0x42,0x5a,0x68,0x39,0x31,0x41,0x59,0x26,0x53,0x59,0xdb,0x11,
			0x65,0x23,0x00,0x00,0xf0,0x7f,0x80,0x60,0x14,0x04,0x00,0x7f,
			0xff,0xff,0xff,0xff,0x6e,0xe7,0x8b,0xff,0xff,0xff,0xff,0x40,
			0x02,0x85,0x71,0x5d,0xda,0xd0,0xb0,0x95,0x4c,0x98,0x99,0x51,
			0xb5,0x3d,0x27,0xa9,0xe9,0xa8,0x0d,0x00,0x64,0xc2,0x69,0xa0,
			0x64,0x0d,0x34,0x34,0xd3,0x10,0xf4,0x9a,0x06,0x80,0x34,0x4c,
			0x43,0x50,0x68,0x84,0xc4,0x35,0x03,0x46,0x08,0x18,0x40,0x64,
			0x06,0x41,0x84,0x64,0x64,0xc4,0xd3,0x4c,0x35,0x36,0x8a,0x46,
			0x22,0x7e,0xa6,0x53,0x4f,0x44,0x64,0xd0,0x00,0x0c,0x80,0x34,
			0x32,0x0d,0x0d,0x00,0x00,0xd3,0x4d,0x02,0x49,0x12,0x62,0x99,
			0xa6,0xa6,0x87,0xa8,0xd0,0x00,0x1a,0x00,0xf5,0x1a,0x18,0x8c,
			0x40,0x1a,0x00,0x06,0x80,0x2d,0xe9,0x6b,0x5d,0x6c,0xbd,0xae,
			0x2c,0xa3,0x6e,0x8d,0x46,0x2b,0xbb,0xca,0x7e,0x4f,0x75,0xfb,
			0x18,0x08,0x94,0xdc,0x28,0x7e,0xc4,0x8f,0x05,0x70,0x44,0x29,
			0xfe,0x41,0x2c,0x60,0xb7,0xc7,0xa9,0xba,0xd4,0x31,0xb2,0x24,
			0xca,0xfd,0x2c,0x65,0x5b,0x6b,0xcc,0xfa,0x4e,0x8e,0x46,0xce,
			0xf8,0x86,0x67,0x19,0x07,0x4c,0xfa,0x90,0x68,0x21,0xc8,0x52,
			0x93,0x97,0x56,0x18,0x9b,0x03,0xa8,0xb6,0xeb,0xd2,0xaf,0x81,
			0xdc,0x95,0x19,0x4e,0x48,0x88,0x46,0xaa,0xc8,0xe6,0x18,0xca,
			0x2e,0xa8,0x2d,0x31,0x7b,0x3d,0x15,0x1d,0x9e,0xb6,0x44,0x98,
			0x17,0x04,0xe5,0x31,0xa8,0xca,0x98,0x59,0x05,0x0a,0x5b,0xe5,
			0x42,0xa9,0x58,0xae,0x70,0x16,0x0e,0x12,0xc9,0xc4,0x47,0x1c,
			0xf9,0x38,0xcd,0x23,0x70,0x08,0x49,0xb3,0xdc,0x72,0x93,0x9a,
			0xa6,0x69,0x62,0xcc,0x39,0x7a,0x59,0xc5,0x82,0x48,0xc0,0xda,
			0x28,0xca,0x21,0x86,0x18,0xb4,0x71,0x8e,0x48,0x79,0xa0,0x32,
			0x06,0x04,0xc0,0xe9,0x41,0x90,0x3e,0xd4,0x09,0x2b,0xe0,0xc5,
			0x20,0x28,0x21,0xfb,0x10,0x14,0x90,0xd1,0x84,0x21,0x86,0x86,
			0x1e,0xf4,0x4e,0x62,0x22,0x9a,0x1e,0x5b,0x44,0xa8,0x88,0x99,
			0x19,0x00,0x4f,0x6c,0x9c,0xb8,0x70,0x2b,0x77,0x04,0x9d,0x85,
			0xd1,0x57,0x8a,0x1a,0x94,0x6d,0x17,0xbc,0x7c,0x1b,0x72,0x43,
			0x0e,0x2a,0x77,0xc6,0x0f,0x2c,0xc1,0xdf,0x9c,0x0a,0xc4,0xb7,
			0x8b,0xfe,0x93,0x63,0xf5,0x6a,0xd7,0x4d,0x7c,0xf7,0x9a,0xcd,
			0xea,0xed,0x92,0xf2,0xb4,0x51,0xac,0x78,0x2f,0x0f,0x55,0x98,
			0x74,0x17,0xbd,0x88,0x6b,0x91,0xc4,0x93,0xc6,0x4a,0xab,0x05,
			0x41,0x08,0x57,0x90,0x19,0x6d,0x80,0x67,0x3b,0xea,0x78,0x66,
			0x71,0xb6,0x8a,0x12,0x10,0x42,0x04,0x43,0x3d,0x60,0x95,0x04,
			0x2f,0x08,0x92,0xd3,0x80,0xb3,0x0e,0x18,0x85,0x63,0x0e,0x42,
			0x39,0x8d,0x00,0x99,0x84,0x8d,0xec,0x81,0x24,0xf0,0x78,0x46,
			0x4a,0x03,0x0a,0x19,0xc0,0xab,0xc1,0x16,0x94,0x0b,0x85,0x28,
			0x1a,0x9c,0xdd,0xa9,0xcf,0x6c,0x2a,0x29,0xcb,0x46,0x27,0x10,
			0x20,0x91,0x49,0x30,0xea,0x8f,0xee,0x28,0x4c,0x98,0xfa,0x55,
			0x5c,0x32,0xb3,0x84,0xc9,0x7d,0xaa,0x40,0xb3,0xd1,0x14,0x96,
			0xac,0x39,0x26,0xe6,0x7e,0x32,0x0b,0x72,0x8b,0xba,0xc8,0x49,
			0x33,0xc3,0xdb,0x0a,0x98,0xb2,0x46,0xd7,0x4c,0xa2,0x73,0x53,
			0x9b,0x3d,0xed,0x5f,0x78,0x15,0xae,0x18,0x46,0xc4,0x64,0xba,
			0x41,0x19,0x91,0x16,0x16,0x72,0xaa,0xb8,0xa4,0x03,0xd0,0x96,
			0x81,0xc4,0xca,0xb2,0xd0,0x68,0xb1,0xb2,0x20,0x03,0x2e,0x3b,
			0x86,0x1c,0x95,0x10,0x07,0xa2,0x2e,0x0a,0x4a,0xe6,0x22,0xc2,
			0x5d,0x22,0xfc,0x75,0x9d,0xc2,0xb7,0x0f,0x00,0xb8,0xeb,0x20,
			0xc2,0x98,0xa1,0xdd,0xc1,0xde,0x24,0x07,0x9c,0x3a,0x45,0x28,
			0xca,0xe4,0x25,0xa2,0x23,0x46,0x0a,0x3c,0xf0,0x84,0x72,0xa4,
			0xce,0x70,0x25,0x2b,0x4a,0x2d,0x01,0x9a,0xfa,0x99,0xe4,0x26,
			0x2e,0x31,0x60,0x01,0x43,0x30,0x7b,0xe8,0x66,0x0c,0x30,0xc5,
			0xbf,0xa0,0xe2,0xca,0xe3,0x94,0x3a,0xaa,0x56,0x44,0xb6,0xad,
			0xe3,0x7e,0x72,0x33,0x03,0xb9,0x4c,0xd6,0x24,0xcb,0x01,0xe7,
			0x46,0x04,0x5f,0xa3,0x22,0x9b,0xc2,0xd0,0x03,0x0a,0x59,0x8d,
			0x58,0x61,0x8b,0x0e,0x3b,0xa3,0x41,0x27,0xe5,0x50,0x25,0x41,
			0x19,0xaa,0x8f,0x08,0x8a,0xf8,0x8e,0x69,0x00,0xa2,0x1a,0x44,
			0x34,0x13,0x68,0x56,0x11,0x3c,0x06,0x1c,0x2a,0x6e,0xfb,0xfc,
			0xfd,0xfe,0xff,0x17,0x72,0x45,0x38,0x50,0x90,0xdb,0x11,0x65,
			0x23,
		};
		std::vector<std::byte> out(sizeof(bytes));
		for(std::size_t i = 0; i != sizeof(bytes); ++i)
			out[i] = static_cast<std::byte>(bytes[i]);
		return out;
	}();
	return compressed;
}

/** Everything a case needs in order to talk to the archive layer. */
struct Bzip2ArchiveFixture {
	/*
	 * The plugin opens its own file with OpenLocalInputStream(), which
	 * asks IsUringInputPluginAvailable() first (src/input/LocalOpen.cxx).
	 * With liburing compiled in -- HAVE_URING is on whenever the library
	 * was found, and it is found here -- that function runs
	 * BlockingCall(*uring_input_event_loop, ...) on a pointer which only
	 * InitUringInputPlugin() ever sets (src/input/plugins/
	 * UringInputPlugin.cxx:35,212).  Starting the event loop and
	 * initialising the input plugins is therefore not decoration: without
	 * them the first open() dereferences a null EventLoop.
	 */
	EventThread thread;
	const ConfigData config;
	const ScopeArchivePluginsInit archive_plugins_init{config};
	const ScopeInputPluginsInit input_plugins_init{config,
		thread.GetEventLoop()};
	Mutex mutex;

	std::filesystem::path root_path;
	std::string root;

	Bzip2ArchiveFixture() {
		thread.Start();

		std::error_code ec;
		/* remove_all() first: a case which crashed leaves the tree
		   behind, and a stale payload.txt.bz2 would then be read
		   instead of the one this case is about to write */
		root_path = std::filesystem::temp_directory_path(ec)
			/ "mpd-test-archive";
		if(ec)
			throw std::runtime_error("no temporary directory");

		std::filesystem::remove_all(root_path, ec);
		std::filesystem::create_directories(root_path, ec);
		if(ec)
			throw std::runtime_error("cannot create the test tree");

		root = root_path.generic_string();

		Write("payload.txt.bz2", CompressedPayload());
		Write("payload.bin", CompressedPayload());
		Write(".bz2", CompressedPayload());
		/* a name which claims bzip2, holding the uncompressed text */
		Write("plain.txt.bz2", AsBytes(kPlaintext));
		/* the first 64 bytes of a real stream: a valid header with no
		   end-of-stream block behind it */
		const auto &c = CompressedPayload();
		Write("trunc.txt.bz2", {c.begin(), c.begin() + 64});
		Write("empty.txt.bz2", {});
	}

	~Bzip2ArchiveFixture() noexcept {
		std::error_code ec;
		std::filesystem::remove_all(root_path, ec);
	}

	Bzip2ArchiveFixture(const Bzip2ArchiveFixture &) = delete;
	Bzip2ArchiveFixture &operator=(const Bzip2ArchiveFixture &) = delete;

	AllocatedPath Utf8(std::string_view suffix) const {
		/* the cases name a file relative to the fixture root, so the
		   separator is added here rather than at every call site */
		return AllocatedPath::FromUTF8Throw(root + "/" + std::string{suffix});
	}

	static std::vector<std::byte> AsBytes(std::string_view s) {
		const auto *p = reinterpret_cast<const std::byte *>(s.data());
		return {p, p + s.size()};
	}

	void Write(std::string_view name, std::span<const std::byte> data) const {
		std::ofstream out{root_path / std::string{name},
			std::ios::out | std::ios::binary};
		if(!out)
			throw std::runtime_error("cannot create a test file");
		if(!data.empty())
			out.write(reinterpret_cast<const char *>(data.data()),
				data.size());
		if(!out)
			throw std::runtime_error("cannot write a test file");
	}

	/** Opens the fixture archive through the plugin, bypassing the input
	 * layer. */
	std::unique_ptr<ArchiveFile> OpenArchive(std::string_view name) const {
		return bz2_archive_plugin.open(Utf8(name));
	}

	/** Opens one member of an already open archive. */
	InputStreamPtr OpenMember(ArchiveFile &archive,
		std::string_view name) {
		return archive.OpenStream(std::string{name}.c_str(), mutex);
	}

	/**
	 * Reads to the end in chunks of @a chunk_size bytes.  Takes the mutex
	 * itself, so a case which holds one must read through Read() instead.
	 * Not const: locking the fixture mutex is a mutation of it.
	 */
	std::string ReadAll(InputStream &is, std::size_t chunk_size) {
		std::vector<std::byte> buffer(chunk_size);
		std::string out;
		std::unique_lock lock{mutex};
		while(true) {
			const std::size_t n = is.Read(lock,
				{buffer.data(), buffer.size()});
			if(n == 0)
				break;
			out.append(reinterpret_cast<const char *>(buffer.data()), n);
			/* a stream which yields neither data nor the end would
			   hang ctest rather than fail it */
			if(out.size() > 4 * kPlaintext.size() + 4096)
				throw std::runtime_error("read does not terminate");
		}
		return out;
	}
};

/** Collects the names an #ArchiveFile reports. */
class EntryCollector final : public ArchiveVisitor {
public:
	std::vector<std::string> entries;

	void VisitArchiveEntry(const char *path_utf8) override {
		entries.emplace_back(path_utf8);
	}
};

} // namespace

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: registration and suffixes")
{
	CHECK(bz2_archive_plugin.init == nullptr);
	CHECK(bz2_archive_plugin.finish == nullptr);

	/* the suffix list is a null-terminated array of const char * */
	REQUIRE(bz2_archive_plugin.suffixes != nullptr);
	CHECK(bz2_archive_plugin.suffixes[0] == std::string_view{"bz2"});
	CHECK(bz2_archive_plugin.suffixes[1] == nullptr);

	/* the registry offers only plugins which archive_plugin_init_all()
	   enabled, which is what the fixture just did */
	CHECK(archive_plugin_from_suffix("bz2") == &bz2_archive_plugin);
	/* StringArrayContainsCase(), because mpd.conf may name the suffix in
	   any case */
	CHECK(archive_plugin_from_suffix("BZ2") == &bz2_archive_plugin);
	/* a suffix no built plugin claims -- "zip" would be a moving target,
	   ENABLE_ZZIP adds exactly that one */
	CHECK(archive_plugin_from_suffix("7z") == nullptr);

	CHECK(archive_plugin_from_name(bz2_archive_plugin.name)
		== &bz2_archive_plugin);
	CHECK(archive_plugin_from_name("nonexistent") == nullptr);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: an archive holds one entry named after the file")
{
	const auto archive = OpenArchive("payload.txt.bz2");
	REQUIRE(archive != nullptr);

	EntryCollector visitor;
	archive->Visit(visitor);

	REQUIRE(visitor.entries.size() == 1);
	/* the .bz2 suffix is stripped by the Bzip2ArchiveFile constructor, so
	   this is the name a caller passes back to OpenStream() */
	CHECK(visitor.entries[0] == "payload.txt");
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: a whole-archive read returns the payload")
{
	const auto archive = OpenArchive("payload.txt.bz2");
	REQUIRE(archive != nullptr);
	const auto is = OpenMember(*archive, "payload.txt");
	REQUIRE(is != nullptr);

	CHECK_FALSE(is->IsSeekable());
	/* the decompressed size is unknown before reading: the plugin never
	   decompresses the stream in order to learn it.  KnownSize() is the
	   only public way to say so -- UNKNOWN_SIZE is protected, and
	   GetSize() asserts on an unknown size rather than reporting it. */
	CHECK_FALSE(is->KnownSize());

	CHECK(ReadAll(*is, 64 << 10) == kPlaintext);
	CHECK(is->GetOffset()
		== static_cast<InputStream::offset_type>(kPlaintext.size()));
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: the chunk size does not change the bytes")
{
	/*
	 * 5000 is the size of Bzip2InputStream::buffer, so a 5000-byte
	 * destination is neither smaller nor larger than what one FillBuffer()
	 * can hand to libbz2; 1337 is the odd chunk size the meson iso9660
	 * test picked for the same reason; 1 checks that a byte at a time is
	 * still the same stream.
	 */
	static constexpr std::size_t chunk_sizes[] = {1, 1337, 4096, 5000, 65536};

	for(const std::size_t chunk_size : chunk_sizes) {
		const auto archive = OpenArchive("payload.txt.bz2");
		REQUIRE(archive != nullptr);
		const auto is = OpenMember(*archive, "payload.txt");
		REQUIRE(is != nullptr);

		std::string out;
		std::vector<std::byte> buffer(chunk_size);
		InputStream::offset_type offset_seen = 0;
		std::unique_lock lock{mutex};
		while(true) {
			const std::size_t n = is->Read(lock,
				{buffer.data(), buffer.size()});
			if(n == 0)
				break;
			out.append(reinterpret_cast<const char *>(buffer.data()), n);
			/* the stream must account for every byte it hands out */
			CHECK(is->GetOffset() == offset_seen
				+ static_cast<InputStream::offset_type>(n));
			offset_seen = is->GetOffset();
			if(out.size() > 4 * kPlaintext.size() + 4096)
				break;
		}

		CHECK_MESSAGE(out == kPlaintext,
			"chunk_size=" << chunk_size << " got " << out.size()
			<< " bytes");
		CHECK(offset_seen
			== static_cast<InputStream::offset_type>(kPlaintext.size()));
	}
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: reading past the end yields no more bytes")
{
	const auto archive = OpenArchive("payload.txt.bz2");
	REQUIRE(archive != nullptr);
	const auto is = OpenMember(*archive, "payload.txt");
	REQUIRE(is != nullptr);

	std::vector<std::byte> buffer(64 << 10);
	std::string out;
	std::unique_lock lock{mutex};
	while(!is->IsEOF()) {
		const std::size_t n = is->Read(lock, {buffer.data(), buffer.size()});
		if(n == 0)
			break;
		out.append(reinterpret_cast<const char *>(buffer.data()), n);
		if(out.size() > 4 * kPlaintext.size() + 4096)
			FAIL("the stream never reaches its end");
	}

	CHECK(out == kPlaintext);
	/* IsEOF() is what the caller stops on, and a further Read() must
	   return zero instead of throwing or repeating the tail */
	CHECK(is->IsEOF());
	CHECK(is->Read(lock, {buffer.data(), 16}) == 0);
	CHECK(is->Read(lock, {buffer.data(), 16}) == 0);
	CHECK(is->GetOffset()
		== static_cast<InputStream::offset_type>(kPlaintext.size()));
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: seeking is refused, not silently wrong")
{
	const auto archive = OpenArchive("payload.txt.bz2");
	REQUIRE(archive != nullptr);
	const auto is = OpenMember(*archive, "payload.txt");
	REQUIRE(is != nullptr);

	CHECK_FALSE(is->IsSeekable());
	std::unique_lock lock{mutex};
	/* Bzip2InputStream does not override Seek(), so the base class refuses
	   -- a decoder which tries must get an exception rather than a stream
	   which lies about its position */
	CHECK_THROWS_AS(is->Seek(lock, 100), std::runtime_error);
	CHECK(is->GetOffset() == 0);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: a file which is not bzip2 data fails on read")
{
	/* open() only opens the file -- Bzip2ArchiveFile never looks at the
	   magic bytes -- so the failure belongs to the first Read() */
	const auto archive = OpenArchive("plain.txt.bz2");
	REQUIRE(archive != nullptr);

	EntryCollector visitor;
	archive->Visit(visitor);
	REQUIRE(visitor.entries.size() == 1);
	CHECK(visitor.entries[0] == "plain.txt");

	const auto is = OpenMember(*archive, "plain.txt");
	REQUIRE(is != nullptr);
	std::vector<std::byte> buffer(4096);
	std::unique_lock lock{mutex};
	CHECK_THROWS_AS(is->Read(lock, {buffer.data(), buffer.size()}),
		std::runtime_error);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: a truncated stream fails on read")
{
	/* 64 bytes carry a valid header, so libbz2 accepts the stream and
	   notices the missing tail only once the data runs out */
	const auto archive = OpenArchive("trunc.txt.bz2");
	REQUIRE(archive != nullptr);
	const auto is = OpenMember(*archive, "trunc.txt");
	REQUIRE(is != nullptr);

	std::vector<std::byte> buffer(4096);
	std::unique_lock lock{mutex};
	CHECK_THROWS_AS(is->Read(lock, {buffer.data(), buffer.size()}),
		std::runtime_error);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: an empty archive fails on read")
{
	const auto archive = OpenArchive("empty.txt.bz2");
	REQUIRE(archive != nullptr);
	const auto is = OpenMember(*archive, "empty.txt");
	REQUIRE(is != nullptr);

	std::vector<std::byte> buffer(4096);
	std::unique_lock lock{mutex};
	CHECK_THROWS_AS(is->Read(lock, {buffer.data(), buffer.size()}),
		std::runtime_error);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: the last four name characters are cut unseen")
{
	/*
	 * Bzip2ArchiveFile erases name.length() - 4 whenever the name is longer
	 * than four characters, without comparing those characters to ".bz2":
	 * under a name the plugin was never meant to see, the entry loses
	 * ".bin" as readily as it loses the suffix.  Nothing in the server
	 * reaches this through the input layer -- ArchiveInputPlugin picks the
	 * plugin by extension, so the name always really does end in .bz2 --
	 * which is why the case pins the behaviour instead of the intention.
	 */
	const auto archive = OpenArchive("payload.bin");
	REQUIRE(archive != nullptr);

	EntryCollector visitor;
	archive->Visit(visitor);
	REQUIRE(visitor.entries.size() == 1);
	CHECK(visitor.entries[0] == "payload");

	/* OpenStream() ignores the member name and decompresses the single
	   stream the archive holds, so even a name the listing never reported
	   yields the payload */
	const auto is = OpenMember(*archive, "payload.bin");
	REQUIRE(is != nullptr);
	CHECK(ReadAll(*is, 4096) == kPlaintext);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: a name exactly as long as the suffix keeps it")
{
	/* name.erase(len - 4) with len == 4 would erase the whole name and
	   report an empty entry; the "len > 4" guard is what this file exists
	   to hold */
	const auto archive = OpenArchive(".bz2");
	REQUIRE(archive != nullptr);

	EntryCollector visitor;
	archive->Visit(visitor);
	REQUIRE(visitor.entries.size() == 1);
	CHECK(visitor.entries[0] == ".bz2");

	const auto is = OpenMember(*archive, ".bz2");
	REQUIRE(is != nullptr);
	CHECK(ReadAll(*is, 4096) == kPlaintext);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] bz2 plugin: a missing file fails at open")
{
	CHECK_THROWS_AS(bz2_archive_plugin.open(Utf8("missing.txt.bz2")),
		std::system_error);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] input layer: a path below an archive reads the member")
{
	/* the assertion the meson script made with a shell and a diff, in one
	   call: OpenArchiveInputStream() walks the path up to a real file,
	   takes its extension and asks the plugin registry */
	const auto is = OpenArchiveInputStream(
		Utf8("payload.txt.bz2/payload.txt"), mutex);
	REQUIRE(is != nullptr);
	CHECK(ReadAll(*is, 1337) == kPlaintext);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] input layer: a local path inside an archive resolves")
{
	/* the route mpd actually takes for a file inside an archive: the plain
	   local open fails with ENOTDIR and LocalOpen falls back to the
	   archive input plugin (src/input/LocalOpen.cxx:39) */
	const auto is = OpenLocalInputStream(
		Utf8("payload.txt.bz2/payload.txt"), mutex);
	REQUIRE(is != nullptr);
	CHECK(ReadAll(*is, 1337) == kPlaintext);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] input layer: an unknown suffix is not an archive")
{
	Write("payload.7z", CompressedPayload());
	CHECK(OpenArchiveInputStream(Utf8("payload.7z/payload"), mutex) == nullptr);
}

TEST_CASE_FIXTURE(Bzip2ArchiveFixture, "[archive] input layer: a plain file is not an archive")
{
	/* LookupFile() finds the file itself and nothing below it, so the
	   answer is "not an archive" rather than an exception */
	CHECK(OpenArchiveInputStream(Utf8("plain.txt.bz2"), mutex) == nullptr);
}

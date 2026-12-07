// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "encoder/EncoderList.hxx"
#include "encoder/EncoderPlugin.hxx"
#include "encoder/EncoderInterface.hxx"
#include "pcm/AudioFormat.hxx"
#include "config/Block.hxx"
#include "tag/Tag.hxx"
#include "tag/Builder.hxx"

#include <ogg/ogg.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/*
 * Port of the meson-era gtest suite (test/TestOggEncoder.cxx, the
 * TestOggEncoder entry of the reference test/meson.build), moved next to the
 * area it covers and replacing the original.
 *
 * What it guards: the encoder is read through a buffer far smaller than an Ogg
 * page, which is the shape every real output plugin uses (the httpd client
 * buffer is 32 kB).  Feed it a comment header bigger than that buffer and a
 * bug in the page-splitting path shows up as a corrupt or truncated page -- so
 * the whole stream is re-parsed with libogg afterwards and the comment header
 * must arrive whole.
 *
 * Two deliberate differences from the original:
 *
 * - It ran GTEST_SKIP() when no Opus encoder was built in.  doctest 2.5.3 has
 *   no runtime skip, and "not compiled in" is a configure-time question
 *   anyway -- the CMake gate around this binary is exactly that answer -- so a
 *   missing plugin here is a REQUIRE failure, not a skip.
 * - The original looked for the title as a plain substring of the reassembled
 *   packet bytes.  That survives a corrupt Vorbis comment: the byte order can
 *   be perfect while every 4-byte length field is wrong, and a demuxer reads
 *   only those fields.  So the comment header is parsed here, entry by entry,
 *   independently of the encoder which wrote it.
 */

namespace {

/* The read buffer is deliberately smaller than an Ogg page.  It is named here
   because the case checks against it: a page body which does not exceed it
   would mean the oversized-page path was never exercised. */
static constexpr std::size_t read_buffer_size = 1000;

/* Read everything from the encoder through a buffer smaller than some Ogg
   pages -- that undersized read is the point of the case, not an accident. */
static void
Drain(Encoder &encoder, std::vector<std::byte> &output) {
	std::byte buffer[read_buffer_size];

	while (true) {
		const auto r = encoder.Read(buffer);
		if (r.empty())
			break;

		output.insert(output.end(), r.begin(), r.end());
	}
}

/* Parse a Vorbis comment the way a demuxer has to: length-prefixed fields and
   nothing else to lean on.  Anything malformed, and any byte left over at the
   end of the packet, is a failure here. */
static std::vector<std::string>
ParseVorbisComment(const unsigned char *data, std::size_t size) {
	std::vector<std::string> comments;

	const auto u32 = [](const unsigned char *p) {
		return (uint32_t) p[0] | ((uint32_t) p[1] << 8) |
			((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24);
	};

	REQUIRE(size >= 16);
	REQUIRE(memcmp(data, "OpusTags", 8) == 0);

	std::size_t pos = 8;

	REQUIRE(pos + 4 <= size);
	const uint32_t vendor_length = u32(data + pos);
	pos += 4;
	REQUIRE(vendor_length <= size - pos);
	pos += vendor_length;

	REQUIRE(pos + 4 <= size);
	const uint32_t count = u32(data + pos);
	pos += 4;

	for (uint32_t i = 0; i < count; ++i) {
		REQUIRE(pos + 4 <= size);
		const uint32_t length = u32(data + pos);
		pos += 4;

		/* a length which runs past the packet is a truncated comment
		   header, one which falls short leaves garbage behind */
		REQUIRE(length <= size - pos);
		comments.emplace_back((const char *) (data + pos), length);
		pos += length;
	}

	REQUIRE(pos == size);
	return comments;
}

struct OggParseResult {
	unsigned pages = 0;
	/* pages carrying audio, i.e. with a granule position past zero */
	unsigned audio_pages = 0;
	unsigned packets_seen = 0;
	/* the very first packet of the stream must be the stream head -- a
	   demuxer reads packets in order and has no other way in */
	bool starts_with_head = false;
	/* number of Vorbis comment entries seen in comment headers */
	unsigned comments = 0;
	std::size_t largest_page_body = 0;
	bool found_title = false;
	bool all_bytes_consumed = false;
};

/* Walk the stream the way a demuxer would.  Every page must survive
   ogg_sync_pageseek() (0 means garbage, negative means a page which promises
   more bytes than the stream carries) and every packet must be reassembled by
   ogg_stream_packetout(). */
static OggParseResult
ParseOgg(const std::vector<std::byte> &output,
	 std::string_view expected_comment) {
	OggParseResult result;

	ogg_sync_state sync;
	ogg_sync_init(&sync);

	char *p = ogg_sync_buffer(&sync, (long) output.size());
	memcpy(p, output.data(), output.size());
	ogg_sync_wrote(&sync, (long) output.size());

	ogg_stream_state stream;
	bool stream_initialized = false;

	ogg_page page;
	while (true) {
		const int r = ogg_sync_pageseek(&sync, &page);
		REQUIRE(r >= 0);
		if (r == 0)
			break;

		++result.pages;
		if (ogg_page_granulepos(&page) > 0)
			++result.audio_pages;
		result.largest_page_body =
			std::max(result.largest_page_body,
				 (std::size_t) page.body_len);

		if (ogg_page_bos(&page)) {
			if (stream_initialized)
				ogg_stream_clear(&stream);
			ogg_stream_init(&stream, ogg_page_serialno(&page));
			stream_initialized = true;
		}

		REQUIRE(stream_initialized);
		REQUIRE(ogg_stream_pagein(&stream, &page) == 0);

		ogg_packet packet;
		while (ogg_stream_packetout(&stream, &packet) == 1) {
			const bool is_head = packet.bytes >= 8 &&
				memcmp(packet.packet, "OpusHead", 8) == 0;
			if (is_head && result.packets_seen == 0)
				result.starts_with_head = true;

			++result.packets_seen;

			if (packet.bytes <= 8 ||
			    memcmp(packet.packet, "OpusTags", 8) != 0)
				continue;

			const auto comments = ParseVorbisComment(
				packet.packet, (std::size_t) packet.bytes);
			for (const auto &comment: comments) {
				++result.comments;
				if (comment == expected_comment)
					result.found_title = true;
			}
		}
	}

	result.all_bytes_consumed = sync.returned == sync.fill;

	if (stream_initialized)
		ogg_stream_clear(&stream);
	ogg_sync_clear(&sync);

	return result;
}

} // namespace

TEST_CASE("[encoder] Ogg: a comment header larger than the read buffer")
{
	static constexpr std::byte zero[3840]{};
	static const std::string title(40000, 'x');

	const auto plugin = encoder_plugin_get("opus");
	/* the configure-time gate guarantees Opus; nullptr means the gate and
	   the plugin list disagree, which is a bug, not a skip */
	REQUIRE(plugin != nullptr);

	const ConfigBlock block;
	std::unique_ptr<PreparedEncoder> p_encoder(encoder_init(*plugin, block));
	REQUIRE(p_encoder != nullptr);

	AudioFormat audio_format(48000, SampleFormat::S16, 2);
	std::unique_ptr<Encoder> encoder(p_encoder->Open(audio_format));
	REQUIRE(encoder != nullptr);

	std::vector<std::byte> output;
	Drain(*encoder, output);

	encoder->Write(std::span{zero});
	Drain(*encoder, output);

	/* a tag which produces a comment header page larger than the buffer
	   passed to Read() (and larger than the 32 kB buffers used by the
	   output plugins) */
	Tag tag;
	{
		TagBuilder tag_builder;
		tag_builder.AddItem(TAG_TITLE, std::string{title});
		tag_builder.Commit(tag);
	}

	encoder->PreTag();
	Drain(*encoder, output);
	encoder->SendTag(tag);
	Drain(*encoder, output);

	encoder->Write(std::span{zero});
	encoder->End();
	Drain(*encoder, output);

	/* mpd upper-cases the tag name, so this is the exact comment a demuxer
	   must be able to read back out of the packet */
	const std::string expected_comment = "TITLE=" + title;

	const auto parsed = ParseOgg(output, expected_comment);
	/* the header really did come out as a page bigger than the buffer --
	   without this the case could decay into reading a small page and
	   still report success */
	CHECK(parsed.largest_page_body > read_buffer_size);
	/* audio is written before PreTag() and after it, and the tag flush
	   puts a page boundary between the two groups -- so exactly two pages
	   carry audio, each of them both audio packets of its group (measured:
	   6-byte bodies, granule position past zero) */
	CHECK_EQ(parsed.audio_pages, 2U);
	/* a demuxer reads packets in order and has no other way in: the first
	   packet of the stream must be the stream head, not a comment header
	   and not audio */
	CHECK(parsed.starts_with_head);
	CHECK(parsed.all_bytes_consumed);
	CHECK(parsed.pages > 0U);
	CHECK(parsed.found_title);
	CHECK_EQ(parsed.comments, 1U);
}

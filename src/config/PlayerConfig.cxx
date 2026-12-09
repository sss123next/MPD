// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "PartitionConfig.hxx"
#include "Registry.hxx"
#include "Domain.hxx"
#include "Parser.hxx"
#include "pcm/AudioParser.hxx"
#include "lib/fmt/RuntimeError.hxx"
#include "Log.hxx"
#include "MusicChunk.hxx"

static constexpr
size_t MIN_BUFFER_SIZE = std::max(CHUNK_SIZE * 32,
				  64_KiB);

static unsigned
GetBufferChunks()
{
	size_t buffer_size = PlayerConfig::DEFAULT_BUFFER_SIZE;
	const char *buf_s = ConfigRegistry::Instance().GetString("audio_buffer_size");
	if (buf_s != nullptr) {
		size_t result = ParseSize(buf_s, KIBI);
		if (result <= 0)
			throw FmtRuntimeError("buffer size {:?} is not a "
					      "positive integer", buf_s);

		if (result < MIN_BUFFER_SIZE) {
			FmtWarning(config_domain, "buffer size {} is too small, using {} bytes instead",
				   result, MIN_BUFFER_SIZE);
			result = MIN_BUFFER_SIZE;
		}

		buffer_size = result;
	}

	unsigned buffer_chunks = buffer_size / CHUNK_SIZE;
	if (buffer_chunks >= 1 << 15)
		throw FmtRuntimeError("buffer size {} is too big",
				      buffer_size);

	return buffer_chunks;
}

PlayerConfig::PlayerConfig()
	:buffer_chunks(GetBufferChunks()),
	 audio_format([]() noexcept {
		 const char *s = ConfigRegistry::Instance().GetString("audio_output_format");
		 if (s == nullptr)
			 return AudioFormat::Undefined();

		 return ParseAudioFormat(s, true);
	 }()),
	 replay_gain(),
	 mixramp_analyzer(ConfigRegistry::Instance().GetBool("mixramp_analyzer", false))
{
}

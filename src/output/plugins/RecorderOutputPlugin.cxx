// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "RecorderOutputPlugin.hxx"
#include "../OutputAPI.hxx"
#include "config/Registry.hxx"
#include "lib/fmt/PathFormatter.hxx"
#include "tag/Format.hxx"
#include "encoder/ToOutputStream.hxx"
#include "encoder/EncoderInterface.hxx"
#include "encoder/Configured.hxx"
#include "config/Path.hxx"
#include "Log.hxx"
#include "fs/AllocatedPath.hxx"
#include "io/FileOutputStream.hxx"
#include "util/Domain.hxx"
#include "util/ScopeExit.hxx"

#include <cassert>
#include <memory>
#include <stdexcept>

#include <stdlib.h>
#include "config/Templates.hxx"
/* --- param descriptors for this plugin --- */
  inline constexpr ConfigBlockParam audio_output_params_recorder[] = {
    	{ "name", ConfigType::STRING,
    	  "Name of this audio output",
    	  nullptr },
    	{ "encoder", ConfigType::STRING,
    	  "Encoder: vorbis, lame, wave, opus, flac",
    	  "" },
    	{ "path", ConfigType::PATH,
    	  "Output file path (or pattern with %Y/%D/…)",
    	  "" },
    	{ "format_path", ConfigType::STRING,
    	  "Format string for output path",
    	  "" },
    	{ "format", ConfigType::STRING,
    	  "Audio format (sample_rate:bits:channels)",
    	  "" },
    	{ "quality", ConfigType::STRING,
    	  "Encoder quality (not used with bitrate)",
    	  "" },
    	{ "bitrate", ConfigType::POSITIVE,
    	  "Encoder bitrate in kbps (not used with quality)",
    	  "" },
    	{ "compression", ConfigType::UNSIGNED,
    	  "FLAC compression level (0-8)",
    	  "5" },
    	{ "oggchaining", ConfigType::BOOL,
    	  "Enable FLAC OGG chaining",
    	  "no" },
    	{ "oggflac", ConfigType::BOOL,
    	  "Enable OGG FLAC output",
    	  "no" },
    	{ "opustags", ConfigType::BOOL,
    	  "Enable Opus tags (replaygain)",
    	  "no" },
    	{ "complexity", ConfigType::UNSIGNED,
    	  "Opus encoder complexity (0-10)",
    	  "10" },
    	{ "signal", ConfigType::STRING,
    	  "Opus signal type: auto, voice, music",
    	  "auto" },
    	{ "vbr", ConfigType::STRING,
    	  "Opus VBR mode: yes, no, constrained",
    	  "yes" },
    	{ "packet_loss", ConfigType::UNSIGNED,
    	  "Opus expected packet loss percentage (0-100)",
    	  "0" },
    	{ "filters", ConfigType::STRING,
    	  "Filter chain for this output",
    	  "" },
    	{ "mixer_type", ConfigType::STRING,
    	  "Mixer type: hardware, software, none",
    	  "none" },
    	{ "mixer_enabled", ConfigType::BOOL,
    	  "Enable mixer (deprecated)",
    	  "yes" },
    	{ "replay_gain_handler", ConfigType::STRING,
    	  "ReplayGain handler: software, mixer, none",
    	  "software" },
    	{ "enabled", ConfigType::BOOL,
    	  "Enable this output",
    	  "yes" },
    	{ "tags", ConfigType::BOOL,
    	  "Send tags to this output",
    	  "yes" },
    	{ "always_on", ConfigType::BOOL,
    	  "Keep device open even when idle",
    	  "no" },
    	{ "always_off", ConfigType::BOOL,
    	  "Do not auto-open device",
    	  "no" },
    	{ nullptr, ConfigType::STRING, nullptr, nullptr },
    };
    


static constexpr Domain recorder_domain("recorder");

class RecorderOutput final : AudioOutput {
	/**
	 * The configured encoder plugin.
	 */
	std::unique_ptr<PreparedEncoder> prepared_encoder;
	std::unique_ptr<Encoder> encoder;

	/**
	 * The destination file name.
	 */
	AllocatedPath path = nullptr;

	/**
	 * A string that will be used with FormatTag() to build the
	 * destination path.
	 */
	std::string format_path;

	/**
	 * The #AudioFormat that is currently active.  This is used
	 * for switching to another file.
	 */
	AudioFormat effective_audio_format;

	/**
	 * The destination file.
	 */
	std::unique_ptr<FileOutputStream> file;

	explicit RecorderOutput(BlockView block);

public:
	static std::unique_ptr<AudioOutput> Create(EventLoop &,
BlockView block) {
		return std::unique_ptr<AudioOutput>(new RecorderOutput(block));
	}

private:
	void Open(AudioFormat &audio_format) override;
	void Close() noexcept override;

	/**
	 * Writes pending data from the encoder to the output file.
	 */
	void EncoderToFile();

	void SendTag(const Tag &tag) override;

	std::size_t Play(std::span<const std::byte> src) override;

	[[nodiscard]] [[gnu::pure]]
	bool HasDynamicPath() const noexcept {
		return !format_path.empty();
	}

	/**
	 * Finish the encoder and commit the file.
	 *
	 * Throws on error.
	 */
	void Commit();

	void FinishFormat();
	void ReopenFormat(AllocatedPath &&new_path);
};

RecorderOutput::RecorderOutput(BlockView block)
	:AudioOutput(0),
	 prepared_encoder(CreateConfiguredEncoder(*block.GetRawBlock()))
{
	/* read configuration */

	path = block.GetPath("path");

	const char *fmt = block.GetValue("format_path", nullptr);
	if (fmt != nullptr)
		format_path = fmt;

	if (path.IsNull() && fmt == nullptr)
		throw std::runtime_error("'path' not configured");

	if (!path.IsNull() && fmt != nullptr)
		throw std::runtime_error("Cannot have both 'path' and 'format_path'");
}

inline void
RecorderOutput::EncoderToFile()
{
	assert(file != nullptr);

	EncoderToOutputStream(*file, *encoder);
}

void
RecorderOutput::Open(AudioFormat &audio_format)
{
	/* create the output file */

	if (!HasDynamicPath()) {
		assert(!path.IsNull());

		file = std::make_unique<FileOutputStream>(path);
	} else {
		/* don't open the file just yet; wait until we have
		   a tag that we can use to build the path */
		assert(path.IsNull());

		file.reset();
	}

	/* open the encoder */

	try {
		encoder = prepared_encoder->Open(audio_format);
	} catch (...) {
		file.reset();
		throw;
	}

	if (!HasDynamicPath()) {
		try {
			EncoderToFile();
		} catch (...) {
			encoder.reset();
			throw;
		}
	} else {
		/* remember the AudioFormat for ReopenFormat() */
		effective_audio_format = audio_format;

		/* close the encoder for now; it will be opened as
		   soon as we have received a tag */
		encoder.reset();
	}
}

inline void
RecorderOutput::Commit()
{
	assert(!path.IsNull());

	/* flush the encoder and write the rest to the file */

	try {
		encoder->End();
		EncoderToFile();
	} catch (...) {
		encoder.reset();
		throw;
	}

	/* now really close everything */

	encoder.reset();

	try {
		file->Commit();
	} catch (...) {
		file.reset();
		throw;
	}

	file.reset();
}

void
RecorderOutput::Close() noexcept
{
	if (file == nullptr) {
		/* not currently encoding to a file; nothing needs to
		   be done now */
		assert(HasDynamicPath());
		assert(path.IsNull());
		return;
	}

	try {
		Commit();
	} catch (...) {
		LogError(std::current_exception());
	}

	if (HasDynamicPath()) {
		assert(!path.IsNull());
		path.SetNull();
	}
}

void
RecorderOutput::FinishFormat()
{
	assert(HasDynamicPath());

	if (file == nullptr)
		return;

	try {
		Commit();
	} catch (...) {
		LogError(std::current_exception());
	}

	file.reset();
	path.SetNull();
}

inline void
RecorderOutput::ReopenFormat(AllocatedPath &&new_path)
{
	assert(HasDynamicPath());
	assert(path.IsNull());
	assert(file == nullptr);

	auto new_file = std::make_unique<FileOutputStream>(new_path);

	AudioFormat new_audio_format = effective_audio_format;

	/* #new_file is released automatically when this function
	   throws below */
	encoder = prepared_encoder->Open(new_audio_format);

	/* reopening the encoder must always result in the same
	   AudioFormat as before */
	assert(new_audio_format == effective_audio_format);

	try {
		EncoderToOutputStream(*new_file, *encoder);
	} catch (...) {
		encoder.reset();
		throw;
	}

	path = std::move(new_path);
	file = std::move(new_file);

	FmtDebug(recorder_domain, "Recording to {:?}", path);
}

void
RecorderOutput::SendTag(const Tag &tag)
{
	if (HasDynamicPath()) {
		char *p = FormatTag(tag, format_path.c_str());
		if (p == nullptr || *p == 0) {
			/* no path could be composed with this tag:
			   don't write a file */
			free(p);
			FinishFormat();
			return;
		}

		AtScopeExit(p) { free(p); };

		AllocatedPath new_path = nullptr;

		try {
			new_path = ParsePath(p);
		} catch (...) {
			LogError(std::current_exception());
			FinishFormat();
			return;
		}

		if (new_path != path) {
			FinishFormat();

			try {
				ReopenFormat(std::move(new_path));
			} catch (...) {
				LogError(std::current_exception());
				return;
			}
		}
	}

	encoder->PreTag();
	EncoderToFile();
	encoder->SendTag(tag);
}

std::size_t
RecorderOutput::Play(std::span<const std::byte> src)
{
	if (file == nullptr) {
		/* not currently encoding to a file; discard incoming
		   data */
		assert(HasDynamicPath());
		assert(path.IsNull());
		return src.size();
	}

	encoder->Write(src);

	EncoderToFile();

	return src.size();
}

const struct AudioOutputPlugin recorder_output_plugin = {
	"recorder",
	nullptr,
	&RecorderOutput::Create,
	nullptr,
	audio_output_params_recorder,
};

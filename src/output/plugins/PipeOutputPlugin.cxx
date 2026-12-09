// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "PipeOutputPlugin.hxx"
#include "../OutputAPI.hxx"
#include "config/Registry.hxx"
#include "lib/fmt/SystemError.hxx"

#include <string>
#include <stdexcept>

#include <stdio.h>
#include "config/Templates.hxx"
/* --- param descriptors for this plugin --- */
  inline constexpr ConfigBlockParam audio_output_params_pipe[] = {
    	{ "name", ConfigType::STRING,
    	  "Name of this audio output",
    	  nullptr },
    	{ "command", ConfigType::STRING,
    	  "Shell command to pipe PCM data to",
    	  "" },
    	{ "format", ConfigType::STRING,
    	  "Audio format (sample_rate:bits:channels)",
    	  "" },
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
    


class PipeOutput final : AudioOutput {
	const std::string cmd;
	FILE *fh;

	explicit PipeOutput(BlockView block);

public:
	static std::unique_ptr<AudioOutput> Create(EventLoop &,
BlockView block) {
		return std::unique_ptr<AudioOutput>(new PipeOutput(block));
	}

private:
	void Open(AudioFormat &audio_format) override;

	void Close() noexcept override {
		pclose(fh);
	}

	std::size_t Play(std::span<const std::byte> src) override;
};

PipeOutput::PipeOutput(BlockView block)
	:AudioOutput(0),
	 cmd(block.GetValue("command", ""))
{
	if (cmd.empty())
		throw std::runtime_error("No \"command\" parameter specified");
}

inline void
PipeOutput::Open([[maybe_unused]] AudioFormat &audio_format)
{
	fh = popen(cmd.c_str(), "w");
	if (fh == nullptr)
		throw FmtErrno("Error opening pipe {:?}", cmd);
}

std::size_t
PipeOutput::Play(std::span<const std::byte> src)
{
	size_t nbytes = fwrite(src.data(), 1, src.size(), fh);
	if (nbytes == 0)
		throw MakeErrno("Write error on pipe");

	return nbytes;
}

const struct AudioOutputPlugin pipe_output_plugin = {
	"pipe",
	nullptr,
	&PipeOutput::Create,
	nullptr,
	audio_output_params_pipe,
};

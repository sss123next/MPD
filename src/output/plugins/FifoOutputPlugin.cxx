// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "FifoOutputPlugin.hxx"
#include "../OutputAPI.hxx"
#include "config/Registry.hxx"
#include "../Timer.hxx"
#include "lib/fmt/PathFormatter.hxx"
#include "lib/fmt/RuntimeError.hxx"
#include "fs/AllocatedPath.hxx"
#include "fs/FileSystem.hxx"
#include "fs/FileInfo.hxx"
#include "lib/fmt/SystemError.hxx"
#include "io/UniqueFileDescriptor.hxx"
#include "util/ByteSizes.hxx"
#include "util/Domain.hxx"
#include "Log.hxx"
#include "open.h"

#include <cerrno>
#include <optional>

#include <sys/stat.h>
#include <unistd.h>
#include "config/Templates.hxx"
/* --- param descriptors for this plugin --- */
  inline constexpr ConfigBlockParam audio_output_params_fifo[] = {
    	{ "name", ConfigType::STRING,
    	  "Name of this audio output",
    	  nullptr },
    	{ "path", ConfigType::PATH,
    	  "FIFO path (e.g. /tmp/mpd.fifo)",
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
    


class FifoOutput final : AudioOutput {
	const AllocatedPath path;

	UniqueFileDescriptor input, output;

	bool created = false;
	std::optional<Timer> timer;

public:
	explicit FifoOutput(BlockView block);

	~FifoOutput() override {
		CloseFifo();
	}

	FifoOutput(const FifoOutput &) = delete;
	FifoOutput &operator=(const FifoOutput &) = delete;

	static std::unique_ptr<AudioOutput> Create(EventLoop &,
BlockView block) {
		return std::unique_ptr<AudioOutput>(new FifoOutput(block));
	}

private:
	void Create();
	void Delete();

	void OpenFifo();
	void CloseFifo();

	void Open(AudioFormat &audio_format) override;
	void Close() noexcept override;

	[[nodiscard]] std::chrono::steady_clock::duration Delay() const noexcept override;
	std::size_t Play(std::span<const std::byte> src) override;
	void Cancel() noexcept override;
};

static constexpr Domain fifo_output_domain("fifo_output");

FifoOutput::FifoOutput(BlockView block)
	:AudioOutput(0),
	 path(block.GetPath("path"))
{
	if (path.IsNull())
		throw std::runtime_error("No \"path\" parameter specified");

	OpenFifo();
}

inline void
FifoOutput::Delete()
{
	FmtDebug(fifo_output_domain,
		 "Removing FIFO {:?}", path);

	try {
		RemoveFile(path);
	} catch (...) {
		LogError(std::current_exception(), "Could not remove FIFO");
		return;
	}

	created = false;
}

void
FifoOutput::CloseFifo()
{
	input.Close();
	output.Close();

	FileInfo fi;
	if (created && GetFileInfo(path, fi))
		Delete();
}

inline void
FifoOutput::Create()
{
	if (!MakeFifo(path, 0666))
		throw FmtErrno("Couldn't create FIFO {:?}", path);

	created = true;
}

inline void
FifoOutput::OpenFifo()
try {
	input = OpenFile(path, O_RDONLY|O_NONBLOCK|O_BINARY|O_NOFOLLOW, 0);
	if (!input.IsDefined()) {
		if (errno == ENOENT) {
			Create();
			input = OpenFile(path, O_RDONLY|O_NONBLOCK|O_BINARY|O_NOFOLLOW, 0);
		}

		if (!input.IsDefined())
			throw FmtErrno("Could not open FIFO {:?} for reading",
				       path);
	}

	if (!input.IsPipe())
		throw FmtRuntimeError("{:?} is not a FIFO", path);

	output = OpenFile(path, O_WRONLY|O_NONBLOCK|O_BINARY|O_NOFOLLOW, 0);
	if (!output.IsDefined())
		throw FmtErrno("Could not open FIFO {:?} for writing",
			       path);

	if (!output.IsPipe())
		throw FmtRuntimeError("{:?} is not a FIFO", path);
} catch (...) {
	CloseFifo();
	throw;
}

void
FifoOutput::Open(AudioFormat &audio_format)
{
	timer.emplace(audio_format);
}

void
FifoOutput::Close() noexcept
{
	timer.reset();
}

void
FifoOutput::Cancel() noexcept
{
	timer->Reset();

	ssize_t bytes;
	do {
		std::byte buffer[16_KiB];
		bytes = input.Read(buffer);
	} while (bytes > 0 && errno != EINTR);

	if (bytes < 0 && errno != EAGAIN) {
		FmtError(fifo_output_domain,
			 "Flush of FIFO {:?} failed: {}",
			 path, strerror(errno));
	}
}

std::chrono::steady_clock::duration
FifoOutput::Delay() const noexcept
{
	return timer->IsStarted()
		? timer->GetDelay()
		: std::chrono::steady_clock::duration::zero();
}

std::size_t
FifoOutput::Play(std::span<const std::byte> src)
{
	if (!timer->IsStarted())
		timer->Start();
	timer->Add(src.size());

	while (true) {
		ssize_t bytes = output.Write(src);
		if (bytes > 0)
			return (std::size_t)bytes;

		if (bytes < 0) {
			switch (errno) {
			case EAGAIN:
				/* The pipe is full, so empty it */
				Cancel();
				continue;
			case EINTR:
				continue;
			}

			throw FmtErrno("Failed to write to FIFO {}", path);
		}
	}
}

const struct AudioOutputPlugin fifo_output_plugin = {
	"fifo",
	nullptr,
	&FifoOutput::Create,
	nullptr,
	audio_output_params_fifo,
};

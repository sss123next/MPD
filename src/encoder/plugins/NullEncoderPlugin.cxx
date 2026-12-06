// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "NullEncoderPlugin.hxx"
#include "../EncoderAPI.hxx"
#include "util/ByteSizes.hxx"
#include "util/DynamicFifoBuffer.hxx"

#include <memory>

class NullEncoder final : public Encoder {
	DynamicFifoBuffer<std::byte> buffer{8_KiB};

public:
	NullEncoder()
		:Encoder(false) {}

	/* virtual methods from class Encoder */
	void Write(std::span<const std::byte> src) override {
		buffer.Append(src);
	}

	std::span<const std::byte> Read(std::span<std::byte> b) noexcept override {
		return b.first(buffer.Read(b.data(), b.size()));
	}
};

class PreparedNullEncoder final : public PreparedEncoder {
public:
	/* virtual methods from class PreparedEncoder */
	std::unique_ptr<Encoder> Open(AudioFormat &) override {
		return std::make_unique<NullEncoder>();
	}
};

static std::unique_ptr<PreparedEncoder>
null_encoder_init([[maybe_unused]] const ConfigBlock &block)
{
	return std::make_unique<PreparedNullEncoder>();
}

const EncoderPlugin null_encoder_plugin = {
	"null",
	null_encoder_init,
};

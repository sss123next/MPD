// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "AudioFormat.hxx"
#include "lib/fmt/ToBuffer.hxx"
#include "util/StringBuffer.hxx"

#include <cassert>
#include <string_view>

void
AudioFormat::ApplyMask(AudioFormat mask) noexcept
{
	assert(IsValid());
	assert(mask.IsMaskValid());

	if (mask.sample_rate != 0)
		sample_rate = mask.sample_rate;

	if (mask.format != SampleFormat::UNDEFINED)
		format = mask.format;

	if (mask.channels != 0)
		channels = mask.channels;

	assert(IsValid());
}

StringBuffer<24>
ToString(const AudioFormat af) noexcept
{
	/* FmtBuffer() formats the entire string, so build the
	   "sample_rate:format:" prefix separately */
	StringBuffer<24> prefix;

	if (af.format == SampleFormat::DSD && af.sample_rate > 0 &&
	    af.sample_rate % 44100 == 0) {
		/* use shortcuts such as "dsd64" which implies the
		   sample rate */
		FmtToBuffer(prefix, "dsd{}:", af.sample_rate * 8 / 44100u);
	} else {
		const std::string_view sample_format = af.format != SampleFormat::UNDEFINED
			? std::string_view{sample_format_to_string(af.format)}
			: "*";

		if (af.sample_rate > 0)
			FmtToBuffer(prefix, "{}:{}:", af.sample_rate, sample_format);
		else
			FmtToBuffer(prefix, "*:{}:", sample_format);
	}

	if (af.channels > 0)
		return FmtBuffer<24>("{}{}", prefix.c_str(), unsigned{af.channels});

	return FmtBuffer<24>("{}*", prefix.c_str());
}

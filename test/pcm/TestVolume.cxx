// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "pcm/Volume.hxx"
#include "pcm/Traits.hxx"
#include "util/SpanCast.hxx"
#include "PcmTestUtil.hxx"

#include <algorithm>
#include <cmath>

#include <string.h>

namespace {

template<SampleFormat F, class Traits=SampleTraits<F>,
	 typename G=RandomInt<typename Traits::value_type>>
static void
TestVolume(G g=G())
{
	using value_type = typename Traits::value_type;

	PcmVolume pv;
	CHECK_EQ(pv.Open(F, false), F);

	constexpr size_t N = 509;
	static value_type zero[N];
	const auto _src = TestDataBuffer<value_type, N>(g);
	const std::span<const std::byte> src = _src;

	pv.SetVolume(0);
	auto dest = pv.Apply(src);
	CHECK_EQ(src.size(), dest.size());
	CHECK_EQ(0, memcmp(dest.data(), zero, sizeof(zero)));

	pv.SetVolume(PCM_VOLUME_1);
	dest = pv.Apply(src);
	CHECK_EQ(src.size(), dest.size());
	CHECK_EQ(0, memcmp(dest.data(), src.data(), src.size()));

	pv.SetVolume(PCM_VOLUME_1 / 2);
	dest = pv.Apply(src);
	CHECK_EQ(src.size(), dest.size());

	const auto _dest = FromBytesStrict<const value_type>(dest);
	for (unsigned i = 0; i < N; ++i) {
		const auto expected = (_src[i] + 1) / 2;
		CHECK_GE(_dest[i], expected - 4);
		CHECK_LE(_dest[i], expected + 4);
	}

	pv.Close();
}

} // namespace

TEST_CASE("[pcm] PcmVolume: 8 bit")
{
	TestVolume<SampleFormat::S8>();
}

TEST_CASE("[pcm] PcmVolume: 16 bit")
{
	TestVolume<SampleFormat::S16>();
}

TEST_CASE("[pcm] PcmVolume: 16 bit input, 32 bit output")
{
	constexpr SampleFormat F = SampleFormat::S16;
	using value_type = int16_t;
	RandomInt<value_type> g;

	PcmVolume pv;
	CHECK_EQ(pv.Open(F, true), SampleFormat::S24_P32);

	constexpr size_t N = 509;
	static value_type zero[N];
	const auto _src = TestDataBuffer<value_type, N>(g);
	const std::span<const std::byte> src = _src;

	pv.SetVolume(0);
	auto dest = pv.Apply(src);
	CHECK_EQ(src.size() * 2, dest.size());
	CHECK_EQ(0, memcmp(dest.data(), zero, sizeof(zero)));

	pv.SetVolume(PCM_VOLUME_1);
	dest = pv.Apply(src);
	CHECK_EQ(src.size() * 2, dest.size());
	auto s = FromBytesStrict<const int16_t>(src);
	auto d = FromBytesStrict<const int32_t>(dest);
	for (size_t i = 0; i < N; ++i)
		CHECK_EQ(d[i], s[i] << 8);

	pv.SetVolume(PCM_VOLUME_1 / 2);
	dest = pv.Apply(src);
	CHECK_EQ(src.size() * 2, dest.size());

	s = FromBytesStrict<const int16_t>(src);
	d = FromBytesStrict<const int32_t>(dest);
	for (unsigned i = 0; i < N; ++i) {
		const int32_t expected = (s[i] << 8) / 2;
		CHECK_EQ(d[i], expected);
	}

	pv.Close();
}

TEST_CASE("[pcm] PcmVolume: 24 bit")
{
	TestVolume<SampleFormat::S24_P32>(RandomInt24());
}

TEST_CASE("[pcm] PcmVolume: 32 bit")
{
	TestVolume<SampleFormat::S32>();
}

TEST_CASE("[pcm] PcmVolume: float")
{
	PcmVolume pv;
	pv.Open(SampleFormat::FLOAT, false);

	constexpr size_t N = 509;
	static float zero[N];
	const auto _src = TestDataBuffer<float, N>(RandomFloat());
	const std::span<const std::byte> src = _src;

	pv.SetVolume(0);
	auto dest = pv.Apply(src);
	CHECK_EQ(src.size(), dest.size());
	CHECK_EQ(0, memcmp(dest.data(), zero, sizeof(zero)));

	pv.SetVolume(PCM_VOLUME_1);
	dest = pv.Apply(src);
	CHECK_EQ(src.size(), dest.size());
	CHECK_EQ(0, memcmp(dest.data(), src.data(), src.size()));

	pv.SetVolume(PCM_VOLUME_1 / 2);
	dest = pv.Apply(src);
	CHECK_EQ(src.size(), dest.size());

	const auto _dest = FromBytesStrict<const float>(dest);
	for (unsigned i = 0; i < N; ++i)
		CHECK(std::abs(double(_src[i]) / 2. - double(_dest[i])) <= 1.);

	pv.Close();
}

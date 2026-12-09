// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "HttpdOutputPlugin.hxx"
#include "HttpdInternal.hxx"
#include "HttpdClient.hxx"
#include "output/OutputAPI.hxx"
#include "config/Registry.hxx"
#include "encoder/EncoderInterface.hxx"
#include "encoder/Configured.hxx"
#include "net/UniqueSocketDescriptor.hxx"
#include "net/SocketAddress.hxx"
#include "Page.hxx"
#include "IcyMetaDataServer.hxx"
#include "event/Call.hxx"
#include "net/DscpParser.hxx"
#include "util/ByteSizes.hxx"
#include "util/Domain.hxx"
#include "util/DeleteDisposer.hxx"
#include "config/Net.hxx"

#include <cassert>
#include <stdexcept>

#include <cstring>
#include "config/Templates.hxx"
/* --- param descriptors for this plugin --- */
  inline constexpr ConfigBlockParam audio_output_params_httpd[] = {
    	{ "name", ConfigType::STRING,
    	  "Name of this audio output",
    	  "Set name in config" },
    	{ "encoder", ConfigType::STRING,
    	  "Encoder: vorbis, lame, wave, opus, flac",
    	  "" },
    	{ "port", ConfigType::POSITIVE,
    	  "TCP port to listen on",
    	  "" },
    	{ "bind_to_address", ConfigType::STRING,
    	  "IP address to bind to",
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
    	{ "max_clients", ConfigType::POSITIVE,
    	  "Maximum clients (0 = unlimited)",
    	  "0" },
    	{ "genre", ConfigType::STRING,
    	  "Stream genre",
    	  "" },
    	{ "website", ConfigType::STRING,
    	  "Stream website URL",
    	  "" },
    	{ "dscp_class", ConfigType::STRING,
    	  "DSCP class for IP packets",
    	  "" },
    	{ "filters", ConfigType::STRING,
    	  "Filter chain for this output",
    	  "" },
    	{ "mixer_type", ConfigType::STRING,
    	  "Mixer type: hardware, software, none",
    	  "software" },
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
    


const Domain httpd_output_domain("httpd_output");

inline
HttpdOutput::HttpdOutput(EventLoop &_loop, BlockView block)
	:AudioOutput(FLAG_ENABLE_DISABLE|FLAG_PAUSE),
	 ServerSocket(_loop),
	 prepared_encoder(CreateConfiguredEncoder(*block.GetRawBlock())),
	 defer_broadcast(_loop, BIND_THIS_METHOD(OnDeferredBroadcast)),
	 name(block.GetValue("name", "Set name in config")),
	 genre(block.GetValue("genre", "Set genre in config")),
	 website(block.GetValue("website", "Set website in config")),
	 clients_max(block.GetPositive("max_clients", 0))
{
	/* DSCP is an IP-only concept: ServerSocket::SetDscpClass() exists only
	 * with HAVE_TCP, and so does ParseDscpClass() -- DscpParser.cxx is not
	 * even compiled without TCP.  Upstream leaves this call unguarded and
	 * therefore cannot build "httpd" with tcp=false; the plugin itself does
	 * work without TCP (bind_to_address may name a local socket), so guard
	 * the parameter instead of dropping the whole plugin. */
#ifdef HAVE_TCP
	if (const char *dscp = block.GetValue("dscp_class")) {
		const int value = ParseDscpClass(dscp);
		if (value < 0)
			throw std::runtime_error("Not a valid DSCP class");

		ServerSocket::SetDscpClass(value);
	}
#endif

	/* set up bind_to_address */

	const unsigned port = block.GetPositive("port", 8000);
	ServerSocketAddGeneric(*this, block.GetValue("bind_to_address"), port);

	/* determine content type */
	content_type = prepared_encoder->GetMimeType();
	if (content_type == nullptr)
		content_type = "application/octet-stream";
}

inline void
HttpdOutput::Bind()
{
	open = false;

	BlockingCall(GetEventLoop(), [this](){
			ServerSocket::Open();
		});
}

inline void
HttpdOutput::Unbind() noexcept
{
	assert(!open);

	BlockingCall(GetEventLoop(), [this](){
			ServerSocket::Close();
		});
}

/**
 * Creates a new #HttpdClient object and adds it into the
 * HttpdOutput.clients linked list.
 */
inline void
HttpdOutput::AddClient(UniqueSocketDescriptor fd) noexcept
{
	auto *client = new HttpdClient(*this, std::move(fd), GetEventLoop(),
				       !encoder->ImplementsTag());
	clients.push_front(*client);

	/* pass metadata to client */
	if (metadata != nullptr)
		clients.front().PushMetaData(metadata);
}

void
HttpdOutput::OnDeferredBroadcast() noexcept
{
	/* this method runs in the IOThread; it broadcasts pages from
	   our own queue to all clients */

	const std::lock_guard protect{mutex};

	while (!pages.empty()) {
		PagePtr page = std::move(pages.front());
		pages.pop();

		for (auto &client : clients)
			client.PushPage(page);
	}

	/* wake up the client that may be waiting for the queue to be
	   flushed */
	cond.notify_all();
}

void
HttpdOutput::OnAccept(UniqueSocketDescriptor fd,
		      SocketAddress) noexcept
{
	/* the listener socket has become readable - a client has
	   connected */

	const std::lock_guard protect{mutex};

	/* can we allow additional client */
	if (open && (clients_max == 0 || clients.size() < clients_max))
		AddClient(std::move(fd));
}

PagePtr
HttpdOutput::ReadPage() noexcept
{
	if (unflushed_input >= 64_KiB) {
		/* we have fed a lot of input into the encoder, but it
		   didn't give anything back yet - flush now to avoid
		   buffer underruns */
		try {
			encoder->Flush();
		} catch (...) {
			/* ignore */
		}

		unflushed_input = 0;
	}

	std::byte buffer[32_KiB];

	size_t size = 0;
	do {
		const auto b = std::span{buffer}.subspan(size);
		const auto r = encoder->Read(b);
		if (r.empty())
			break;

		unflushed_input = 0;

		if (r.data() != b.data()) {
			if (size == 0 && r.size() >= sizeof(buffer) / 2)
				/* if the returned memory area is
				   large (and nothing has been written
				   to the stack buffer yet), copy
				   right from the returned memory
				   area, avoiding the copy into the
				   buffer*/
				return std::make_shared<Page>(r);

			if (r.size() > b.size()) {
				/* doesn't fit into the stack buffer:
				   allocate a page for both */
				auto page = std::make_shared<Page>(std::span{buffer, size});
				page->Append(r);
				return page;
			}

			/* if the encoder did not write to the given
			   buffer but instead returned its own buffer,
			   we need to copy it so we have a contiguous
			   buffer */
			std::copy(r.begin(), r.end(), b.begin());
		}

		size += r.size();
	} while (size < sizeof(buffer));

	if (size == 0)
		return nullptr;

	return std::make_shared<Page>(std::span{buffer, size});
}

PagePtr
HttpdOutput::ReadAll() noexcept
{
	PagePtr page = ReadPage();
	if (page == nullptr)
		return nullptr;

        while (const auto next = ReadPage())
		page->Append(*next);

        return page;
}

inline void
HttpdOutput::OpenEncoder(AudioFormat &audio_format)
{
	encoder = prepared_encoder->Open(audio_format);

	/* we have to remember the encoder header, i.e. the encoder
	   output after opening it, because it has to be sent to
	   every new client */
	header = ReadAll();

	unflushed_input = 0;
}

void
HttpdOutput::Open(AudioFormat &audio_format)
{
	assert(!open);
	assert(clients.empty());

	const std::lock_guard protect{mutex};

	OpenEncoder(audio_format);

	/* initialize other attributes */

	timer.emplace(audio_format);

	open = true;
	pause = false;
}

void
HttpdOutput::Close() noexcept
{
	assert(open);

	timer.reset();

	BlockingCall(GetEventLoop(), [this](){
			defer_broadcast.Cancel();

			const std::lock_guard protect{mutex};
			open = false;
			clients.clear_and_dispose(DeleteDisposer());
		});

	header.reset();

	encoder.reset();
}

void
HttpdOutput::RemoveClient(HttpdClient &client) noexcept
{
	assert(!clients.empty());

	clients.erase_and_dispose(clients.iterator_to(client),
				  DeleteDisposer());
}

void
HttpdOutput::SendHeader(HttpdClient &client) const noexcept
{
	const std::lock_guard protect{mutex};

	if (header != nullptr)
		client.PushPage(header);
}

std::chrono::steady_clock::duration
HttpdOutput::Delay() const noexcept
{
	if (!LockHasClients() && pause) {
		/* if there's no client and this output is paused,
		   then Pause() will not do anything, it will not fill
		   the buffer and it will not update the timer;
		   therefore, we reset the timer here */
		timer->Reset();

		/* some arbitrary delay that is long enough to avoid
		   consuming too much CPU, and short enough to notice
		   new clients quickly enough */
		return std::chrono::seconds(1);
	}

	return timer->IsStarted()
		? timer->GetDelay()
		: std::chrono::steady_clock::duration::zero();
}

void
HttpdOutput::BroadcastPage(PagePtr page) noexcept
{
	assert(page != nullptr);

	{
		const std::lock_guard lock{mutex};
		pages.emplace(std::move(page));
	}

	defer_broadcast.Schedule();
}

void
HttpdOutput::BroadcastFromEncoder() noexcept
{
	/* synchronize with the IOThread */
	{
		std::unique_lock lock{mutex};
		cond.wait(lock, [this]{ return pages.empty(); });
	}

	bool empty = true;

	PagePtr page;
	while ((page = ReadPage()) != nullptr) {
		const std::lock_guard lock{mutex};
		pages.emplace(std::move(page));
		empty = false;
	}

	if (!empty)
		defer_broadcast.Schedule();
}

inline void
HttpdOutput::EncodeAndPlay(std::span<const std::byte> src)
{
	encoder->Write(src);

	unflushed_input += src.size();

	BroadcastFromEncoder();
}

std::size_t
HttpdOutput::Play(std::span<const std::byte> src)
{
	pause = false;

	if (LockHasClients())
		EncodeAndPlay(src);

	if (!timer->IsStarted())
		timer->Start();
	timer->Add(src.size());

	return src.size();
}

bool
HttpdOutput::Pause()
{
	pause = true;

	if (LockHasClients()) {
		static constexpr std::byte silence[1020]{};
		Play(std::span{silence});
	}

	return true;
}

void
HttpdOutput::SendTag(const Tag &tag)
{
	if (encoder->ImplementsTag()) {
		/* embed encoder tags */

		/* flush the current stream, and end it */

		try {
			encoder->PreTag();
		} catch (...) {
			/* ignore */
		}

		BroadcastFromEncoder();

		/* send the tag to the encoder - which starts a new
		   stream now */

		try {
			encoder->SendTag(tag);
			encoder->Flush();
		} catch (...) {
			/* ignore */
		}

		/* the data generated by the encoder now will be used
		   as the new "header" page, which is sent to all new
		   clients */

		auto page = ReadAll();
		if (page != nullptr) {
			{
				const std::lock_guard protect{mutex};
				header = page;
			}

			BroadcastPage(page);
		}
	} else {
		/* use Icy-Metadata */

		static constexpr TagType types[] = {
			TAG_ALBUM, TAG_ARTIST, TAG_TITLE,
			TAG_NUM_OF_ITEM_TYPES
		};

		auto page = icy_server_metadata_page(tag, &types[0]);

		const std::lock_guard protect{mutex};
		metadata = std::move(page);
		if (metadata != nullptr) {
			for (auto &client : clients)
				client.PushMetaData(metadata);
		}
	}
}

inline void
HttpdOutput::CancelAllClients() noexcept
{
	const std::lock_guard protect{mutex};

	while (!pages.empty()) {
		PagePtr page = std::move(pages.front());
		pages.pop();
	}

	for (auto &client : clients)
		client.CancelQueue();

	cond.notify_all();
}

void
HttpdOutput::Cancel() noexcept
{
	BlockingCall(GetEventLoop(), [this](){
			CancelAllClients();
		});
}

const struct AudioOutputPlugin httpd_output_plugin = {
	"httpd",
	nullptr,
	&HttpdOutput::Create,
	nullptr,
audio_output_params_httpd,
};

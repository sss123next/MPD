// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_CONFIG_PLUGIN_PARAMS_HXX
#define MPD_CONFIG_PLUGIN_PARAMS_HXX

#include "Templates.hxx"

/**
 * Central registry of block-parameter descriptors for all plugins.
 *
 * Each array is `inline constexpr` so it can be referenced from
 * multiple translation units (C++17 inline semantics).
 *
 * Arrays are nullptr-terminated (last entry has name == nullptr).
 * A plugin's .cxx sets `.block_params = params_for_xxx` to make
 * its parameters discoverable by the ConfigRegistry.
 */

/* ------------------------------------------------------------------ */
/*  audio_output plugins                                               */
/* ------------------------------------------------------------------ */

inline constexpr ConfigBlockParam audio_output_params_alsa[] = {
	{ "device", ConfigType::STRING,
	  "ALSA device (e.g. hw:0,0, default, or plug:dmix)",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "" },
	{ "mixer_device", ConfigType::STRING,
	  "Mixer device name",
	  "" },
	{ "mixer_control", ConfigType::STRING,
	  "Mixer control (e.g. PCM, Master)",
	  "" },
	{ "mixer_index", ConfigType::STRING,
	  "Mixer control index",
	  "" },
	{ "auto_resample", ConfigType::BOOL,
	  "Enable automatic sample rate conversion",
	  "yes" },
	{ "auto_channels", ConfigType::BOOL,
	  "Enable automatic channel conversion",
	  "yes" },
	{ "auto_format", ConfigType::BOOL,
	  "Enable automatic format conversion",
	  "yes" },
	{ "dop", ConfigType::BOOL,
	  "Enable DSD over PCM (DoP) mode",
	  "no" },
	{ "stop_dsd_silence", ConfigType::BOOL,
	  "Play silence between DSD tracks",
	  "no" },
	{ "close_on_pause", ConfigType::BOOL,
	  "Close device during pause to save power",
	  "yes" },
	{ "allowed_formats", ConfigType::STRING,
	  "Restrict output to specific formats",
	  "" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_pulse[] = {
	{ "server", ConfigType::STRING,
	  "PulseAudio server address",
	  "" },
	{ "sink", ConfigType::STRING,
	  "PulseAudio sink name",
	  "" },
	{ "media_role", ConfigType::STRING,
	  "PulseAudio media role property",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_httpd[] = {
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
	{ "max_clients", ConfigType::POSITIVE,
	  "Maximum clients (0 = unlimited)",
	  "0" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "software" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_fifo[] = {
	{ "path", ConfigType::PATH,
	  "FIFO path (e.g. /tmp/mpd.fifo)",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "none" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_pipe[] = {
	{ "command", ConfigType::STRING,
	  "Shell command to pipe PCM data to",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "none" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_null[] = {
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "none" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_shout[] = {
	{ "encoder", ConfigType::STRING,
	  "Encoder: vorbis, lame, opus, flac",
	  "" },
	{ "host", ConfigType::STRING,
	  "Icecast server hostname",
	  "" },
	{ "port", ConfigType::POSITIVE,
	  "Icecast TCP port",
	  "8000" },
	{ "mount", ConfigType::STRING,
	  "Icecast mount point (e.g. /mpd.ogg)",
	  "" },
	{ "password", ConfigType::STRING,
	  "Icecast source password",
	  "" },
	{ "quality", ConfigType::STRING,
	  "Encoder quality (not used with bitrate)",
	  "" },
	{ "bitrate", ConfigType::POSITIVE,
	  "Encoder bitrate in kbps (not used with quality)",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "protocol", ConfigType::STRING,
	  "Icecast protocol: icecast1, icecast2, shoutcast",
	  "icecast2" },
	{ "user", ConfigType::STRING,
	  "Icecast source user",
	  "source" },
	{ "description", ConfigType::STRING,
	  "Stream description",
	  "" },
	{ "url", ConfigType::STRING,
	  "Stream URL",
	  "" },
	{ "genre", ConfigType::STRING,
	  "Stream genre",
	  "" },
	{ "public", ConfigType::BOOL,
	  "Mark stream as public",
	  "no" },
	{ "timeout", ConfigType::POSITIVE,
	  "Connection timeout in seconds",
	  "2" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "software" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_recorder[] = {
	{ "encoder", ConfigType::STRING,
	  "Encoder: vorbis, lame, wave, opus, flac",
	  "" },
	{ "path", ConfigType::PATH,
	  "Output file path",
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
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "none" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_oss[] = {
	{ "device", ConfigType::STRING,
	  "OSS device (e.g. /dev/dsp)",
	  "/dev/dsp" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "" },
	{ "mixer_device", ConfigType::STRING,
	  "Mixer device (e.g. /dev/mixer)",
	  "/dev/mixer" },
	{ "mixer_control", ConfigType::STRING,
	  "Mixer control name",
	  "PCM" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_jack[] = {
	{ "ports", ConfigType::STRING,
	  "JACK port names (comma-separated)",
	  "left,right" },
	{ "server_name", ConfigType::STRING,
	  "JACK server name",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "software" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_pipewire[] = {
	{ "media_role", ConfigType::STRING,
	  "PipeWire media role property",
	  "" },
	{ "stream_name", ConfigType::STRING,
	  "PipeWire stream name",
	  "" },
	{ "target", ConfigType::STRING,
	  "PipeWire target node name",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "software" },
	{ "dsd", ConfigType::BOOL,
	  "Enable DSD over PCM (DoP) mode",
	  "no" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_sndio[] = {
	{ "device", ConfigType::STRING,
	  "sndio device name",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_openal[] = {
	{ "device", ConfigType::STRING,
	  "OpenAL device name",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "software" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam audio_output_params_osx[] = {
	{ "device", ConfigType::STRING,
	  "OS X audio device name",
	  "" },
	{ "channel_map", ConfigType::STRING,
	  "Channel map (-1 = disable, e.g. -1,-1,0,1)",
	  "" },
	{ "format", ConfigType::STRING,
	  "Audio format (sample_rate:bits:channels)",
	  "" },
	{ "mixer_type", ConfigType::STRING,
	  "Mixer type: hardware, software, none",
	  "" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

/* ------------------------------------------------------------------ */
/*  decoder plugins                                                    */
/* ------------------------------------------------------------------ */

inline constexpr ConfigBlockParam decoder_params_ffmpeg[] = {
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam decoder_params_fluidsynth[] = {
	{ "soundfont", ConfigType::PATH,
	  "SoundFont file to load",
	  "" },
	{ "gain", ConfigType::STRING,
	  "Gain level (e.g. 0.5 .. 1.0)",
	  "" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam decoder_params_openmpt[] = {
	{ "repeat_count", ConfigType::UNSIGNED,
	  "Module repeat count (-1 = infinite)",
	  "0" },
	{ "stereo_separation", ConfigType::UNSIGNED,
	  "Stereo separation in percent",
	  "100" },
	{ "interpolation_filter", ConfigType::UNSIGNED,
	  "Interpolation filter: 1=default, 2=zero, 3=linear, 4=cubic",
	  "0" },
	{ "volume_ramping", ConfigType::STRING,
	  "Volume ramping strength",
	  "-1" },
	{ "sync_samples", ConfigType::BOOL,
	  "Enable sample synchronisation",
	  "yes" },
	{ "at_end", ConfigType::STRING,
	  "Behaviour at song end: fadeout, continue, stop",
	  "fadeout" },
	{ "emulate_amiga", ConfigType::BOOL,
	  "Enable Amiga audio emulation (for Amiga modules)",
	  "yes" },
	{ "emulate_amiga_type", ConfigType::STRING,
	  "Amiga emulation type: auto, a500, a1200",
	  "auto" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam decoder_params_modplug[] = {
	{ "resampling_mode", ConfigType::STRING,
	  "Resampling mode: fir, spline, linear, nearest",
	  "fir" },
	{ "loop_count", ConfigType::UNSIGNED,
	  "Module repeat count",
	  "0" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam decoder_params_mikmod[] = {
	{ "loop", ConfigType::BOOL,
	  "Enable module looping",
	  "no" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam decoder_params_sidplay[] = {
	{ "default_genre", ConfigType::STRING,
	  "Default genre for SID tunes",
	  "" },
	{ "filter", ConfigType::BOOL,
	  "Enable SID filter emulation",
	  "yes" },
	{ "all_files_are_containers", ConfigType::BOOL,
	  "Treat all files as song containers",
	  "no" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam decoder_params_vgmstream[] = {
	{ "ignore_loop", ConfigType::BOOL,
	  "Ignore loop points and play once",
	  "no" },
	{ "force_loop", ConfigType::BOOL,
	  "Force looping even if file has no loop points",
	  "no" },
	{ "really_force_loop", ConfigType::BOOL,
	  "Really force loop playback",
	  "no" },
	{ "ignore_fade", ConfigType::BOOL,
	  "Ignore fade information in the file",
	  "no" },
	{ "loop_count", ConfigType::STRING,
	  "Number of loops (double, e.g. 2.0)",
	  "2.0" },
	{ "fade_time", ConfigType::STRING,
	  "Fade-out time in seconds (double)",
	  "10.0" },
	{ "fade_delay", ConfigType::STRING,
	  "Delay before fade in seconds (double)",
	  "0.0" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam decoder_params_mpg123[] = {
	{ "full_scan", ConfigType::BOOL,
	  "Perform full scan of the file (slower but more accurate)",
	  "no" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam decoder_params_dsdiff[] = {
	{ "lsbitfirst", ConfigType::BOOL,
	  "DSD data is LSB first instead of MSB first",
	  "no" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

/* ------------------------------------------------------------------ */
/*  input plugins                                                      */
/* ------------------------------------------------------------------ */

inline constexpr ConfigBlockParam input_params_curl[] = {
	{ "proxy", ConfigType::STRING,
	  "HTTP proxy URL (e.g. http://proxy:8080)",
	  "" },
	{ "proxy_port", ConfigType::POSITIVE,
	  "HTTP proxy port",
	  "" },
	{ "proxy_user", ConfigType::STRING,
	  "HTTP proxy username",
	  "" },
	{ "proxy_password", ConfigType::STRING,
	  "HTTP proxy password",
	  "" },
	{ "cacert", ConfigType::PATH,
	  "CA certificate file path for HTTPS",
	  "" },
	{ "verify_peer", ConfigType::BOOL,
	  "Verify HTTPS peer certificate",
	  "yes" },
	{ "verify_host", ConfigType::BOOL,
	  "Verify HTTPS hostname",
	  "yes" },
	{ "verbose", ConfigType::BOOL,
	  "Enable verbose curl logging",
	  "no" },
	{ "low_speed_limit", ConfigType::POSITIVE,
	  "Low speed limit in bytes/second",
	  "1" },
	{ "low_speed_time", ConfigType::POSITIVE,
	  "Low speed timeout in seconds",
	  "30" },
	{ "tcp_keepalive", ConfigType::BOOL,
	  "Enable TCP keepalive probes",
	  "yes" },
	{ "tcp_keepidle", ConfigType::POSITIVE,
	  "TCP keepalive idle time in seconds",
	  "30" },
	{ "tcp_keepintvl", ConfigType::POSITIVE,
	  "TCP keepalive interval in seconds",
	  "5" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam input_params_qobuz[] = {
	{ "base_url", ConfigType::STRING,
	  "Qobuz API base URL",
	  "" },
	{ "app_id", ConfigType::STRING,
	  "Qobuz application ID",
	  "" },
	{ "app_secret", ConfigType::STRING,
	  "Qobuz application secret",
	  "" },
	{ "device_manufacturer_id", ConfigType::STRING,
	  "Qobuz device manufacturer ID",
	  "" },
	{ "username", ConfigType::STRING,
	  "Qobuz username or email",
	  "" },
	{ "email", ConfigType::STRING,
	  "Qobuz email (alternative to username)",
	  "" },
	{ "password", ConfigType::STRING,
	  "Qobuz password",
	  "" },
	{ "format_id", ConfigType::STRING,
	  "Qobuz audio format ID (5=320kbps MP3, 6=FLAC 16/44.1, ...)",
	  "5" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam input_params_cdio_paranoia[] = {
	{ "default_byte_order", ConfigType::STRING,
	  "Default byte order for CD audio: little_endian, big_endian",
	  "" },
	{ "speed", ConfigType::POSITIVE,
	  "CD-ROM read speed",
	  "0" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

/* ------------------------------------------------------------------ */
/*  database plugins                                                   */
/* ------------------------------------------------------------------ */

inline constexpr ConfigBlockParam database_params_simple[] = {
	{ "path", ConfigType::PATH,
	  "Database file path",
	  "" },
	{ "cache_directory", ConfigType::PATH,
	  "Cache directory for mount databases",
	  "" },
	{ "compress", ConfigType::BOOL,
	  "Enable zlib compression (requires zlib)",
	  "yes" },
	{ "hide_playlist_targets", ConfigType::BOOL,
	  "Hide playlist targets in the database",
	  "yes" },
	{ "low_memory", ConfigType::BOOL,
	  "Keep database unloaded when idle to save memory",
	  "no" },
	{ "idle_unload_timeout", ConfigType::POSITIVE,
	  "Idle timeout in seconds before unloading (0 = never)",
	  "0" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam database_params_proxy[] = {
	{ "host", ConfigType::STRING,
	  "MPD proxy hostname",
	  "" },
	{ "password", ConfigType::STRING,
	  "MPD proxy password",
	  "" },
	{ "port", ConfigType::UNSIGNED,
	  "MPD proxy TCP port",
	  "0" },
	{ "keepalive", ConfigType::BOOL,
	  "Enable TCP keepalive",
	  "no" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

inline constexpr ConfigBlockParam database_params_upnp[] = {
	{ "interface", ConfigType::STRING,
	  "Network interface for UPnP discovery",
	  "" },
	{ nullptr, ConfigType::STRING, nullptr, nullptr },
};

#endif

// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "Templates.hxx"
#include "Option.hxx"

#include <iterator>

#include <cstring>

const ConfigTemplate config_param_templates[] = {
	{ "music_directory", ConfigType::PATH,
	  "Directory where music files are stored" },
	{ "playlist_directory", ConfigType::PATH,
	  "Directory for saved playlists" },
	{ "follow_inside_symlinks", ConfigType::BOOL,
	  "Follow symlinks inside the music directory" },
	{ "follow_outside_symlinks", ConfigType::BOOL,
	  "Follow symlinks pointing outside the music directory" },
	{ "db_file", ConfigType::PATH,
	  "Database file location" },
	{ "sticker_file", ConfigType::PATH,
	  "Sticker database location" },
	{ "log_file", ConfigType::PATH,
	  "Log file location (special value: \"syslog\" for syslog)" },
	{ "pid_file", ConfigType::PATH,
	  "PID file location", false, true },
	{ "state_file", ConfigType::PATH,
	  "State file for restoring MPD state across restarts" },
	{ "state_file_interval", ConfigType::DURATION,
	  "State file save interval in seconds" },
	{ "restore_paused", ConfigType::BOOL,
	  "Start MPD in paused state after startup" },
	{ "user", ConfigType::STRING,
	  "(removed) User to switch to after startup", false, true },
	{ "group", ConfigType::STRING,
	  "(removed) Group to switch to after startup", false, true },
	{ "bind_to_address", ConfigType::STRING,
	  "Network address or Unix socket to listen on", true },
	{ "port", ConfigType::POSITIVE,
	  "TCP port for the daemon (default: 6600)" },
	{ "log_level", ConfigType::STRING,
	  "Log threshold: notice, info, verbose, warning, error" },
	{ "zeroconf_name", ConfigType::STRING,
	  "Zeroconf/Avahi service name (%h = hostname)" },
	{ "zeroconf_enabled", ConfigType::BOOL,
	  "Enable Zeroconf/Avahi service publishing" },
	{ "password", ConfigType::STRING,
	  "Password with permissions for client access", true },
	{ "host_permissions", ConfigType::STRING,
	  "Permissions for specific hosts", true },
	{ "local_permissions", ConfigType::STRING,
	  "Permissions for local clients" },
	{ "default_permissions", ConfigType::STRING,
	  "Default permissions for unauthenticated clients" },
	{ "audio_output_format", ConfigType::STRING,
	  "Global audio output format (sample_rate:bits:channels)" },
	{ "mixer_type", ConfigType::STRING,
	  "Default mixer type: hardware, software, none" },
	{ "replaygain", ConfigType::STRING,
	  "ReplayGain mode: off, album, track, auto" },
	{ "replaygain_preamp", ConfigType::STRING,
	  "ReplayGain preamplification in dB" },
	{ "replaygain_missing_preamp", ConfigType::STRING,
	  "ReplayGain preamp for files without tag",
	  false, true },
	{ "replaygain_limit", ConfigType::BOOL,
	  "Enable ReplayGain limiting to prevent clipping" },
	{ "volume_normalization", ConfigType::BOOL,
	  "Enable volume normalization (ReplayGain)" },
	{ "samplerate_converter", ConfigType::STRING,
	  "Libsamplerate/SoXR converter quality setting" },
	{ "audio_buffer_size", ConfigType::SIZE,
	  "Audio buffer size in bytes (supports K, M, G suffix)" },
	{ "buffer_before_play", ConfigType::SIZE,
	  "Audio buffer fill before playback",
	  false, true },
	{ "http_proxy_host", ConfigType::STRING,
	  "HTTP proxy host for streaming",
	  false, true },
	{ "http_proxy_port", ConfigType::STRING,
	  "HTTP proxy port",
	  false, true },
	{ "http_proxy_user", ConfigType::STRING,
	  "HTTP proxy user",
	  false, true },
	{ "http_proxy_password", ConfigType::STRING,
	  "HTTP proxy password",
	  false, true },
	{ "connection_timeout", ConfigType::POSITIVE,
	  "Client connection timeout in seconds" },
	{ "max_connections", ConfigType::POSITIVE,
	  "Maximum number of client connections" },
	{ "max_playlist_length", ConfigType::POSITIVE,
	  "Deprecated — use queue { max_playlist_length ... }",
	  false, true },
	{ "lazy_queue", ConfigType::BOOL,
	  "Deprecated — use queue { lazy_queue ... }",
	  false, true },
	{ "max_loaded_tail", ConfigType::UNSIGNED,
	  "Deprecated — use queue { max_loaded_tail ... }",
	  false, true },
	{ "max_loaded_lookahead", ConfigType::UNSIGNED,
	  "Deprecated — use queue { max_loaded_lookahead ... }",
	  false, true },
	{ "max_command_list_size", ConfigType::POSITIVE,
	  "Maximum command list size" },
	{ "max_output_buffer_size", ConfigType::POSITIVE,
	  "Maximum output buffer size in bytes" },
	{ "filesystem_charset", ConfigType::STRING,
	  "Filesystem character encoding" },
	{ "id3v1_encoding", ConfigType::STRING,
	  "ID3v1 tag encoding",
	  false, true },
	{ "metadata_to_use", ConfigType::STRING,
	  "Tag types to extract (comma-separated, +name to add to defaults)" },
	{ "save_absolute_paths_in_playlists", ConfigType::BOOL,
	  "Use absolute paths in saved playlists" },
	{ "gapless_mp3_playback", ConfigType::BOOL,
	  "Gapless MP3 playback",
	  false, true },
	{ "auto_update", ConfigType::BOOL,
	  "Automatically update database when files change (Linux only)" },
	{ "auto_update_depth", ConfigType::UNSIGNED,
	  "Directory depth limit for auto_update (0 = music dir only)" },
	{ "mixramp_analyzer", ConfigType::BOOL,
	  "Enable MixRamp analyzer for gapless playback" },
	{ "inhibit_idle", ConfigType::BOOL,
	  "Inhibit system idle/suspend while playing (requires D-Bus)" },
};

static constexpr unsigned n_config_param_templates =
	std::size(config_param_templates);

static_assert(n_config_param_templates == unsigned(ConfigOption::MAX),
	      "Wrong number of config_param_templates");

const ConfigTemplate config_block_templates[] = {
	{ "audio_output", ConfigType::BLOCK,
	  "Audio output device configuration",
	  true },
	{ "decoder", ConfigType::BLOCK,
	  "Per-decoder plugin configuration",
	  true },
	{ "input", ConfigType::BLOCK,
	  "Input plugin configuration",
	  true },
	{ "input_cache", ConfigType::BLOCK,
	  "Input cache configuration" },
	{ "archive_plugin", ConfigType::BLOCK,
	  "Archive plugin configuration",
	  true },
	{ "playlist_plugin", ConfigType::BLOCK,
	  "Playlist plugin configuration",
	  true },
	{ "resampler", ConfigType::BLOCK,
	  "Resampler configuration" },
	{ "filter", ConfigType::BLOCK,
	  "Audio filter configuration",
	  true },
	{ "database", ConfigType::BLOCK,
	  "Database configuration" },
	{ "neighbors", ConfigType::BLOCK,
	  "Neighbor discovery configuration",
	  true },
	{ "partition", ConfigType::BLOCK,
	  "Partition configuration",
	  true },
	{ "queue", ConfigType::BLOCK,
	  "Queue configuration.  Flat options max_playlist_length, lazy_queue, "
	  "max_loaded_tail, max_loaded_lookahead are deprecated — move them here.",
	  false },
};

static constexpr unsigned n_config_block_templates =
	std::size(config_block_templates);

static_assert(n_config_block_templates == unsigned(ConfigBlockOption::MAX),
	      "Wrong number of config_block_templates");

[[gnu::pure]]
static inline unsigned
ParseConfigTemplateName(const ConfigTemplate templates[], unsigned count,
			const char *name) noexcept
{
	unsigned i = 0;
	for (; i < count; ++i)
		if (strcmp(templates[i].name, name) == 0)
			break;

	return i;
}

ConfigOption
ParseConfigOptionName(const char *name) noexcept
{
	return ConfigOption(ParseConfigTemplateName(config_param_templates,
						    n_config_param_templates,
						    name));
}

ConfigBlockOption
ParseConfigBlockOptionName(const char *name) noexcept
{
	return ConfigBlockOption(ParseConfigTemplateName(config_block_templates,
							 n_config_block_templates,
							 name));
}

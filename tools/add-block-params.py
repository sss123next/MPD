#!/usr/bin/env python3
"""
Add #include "config/PluginParams.hxx" and .block_params = <array> to
each plugin .cxx file, based on the mapping defined below.

Usage: python3 tools/add-block-params.py <src_dir>
"""

import sys
import os
import re

# Mapping: (block_type, plugin_name) -> array_name -> file_path
# file_path is relative to src_dir
PLUGIN_MAP = [
    # Output plugins
    ("audio_output", "alsa",    "audio_output_params_alsa",    "output/plugins/AlsaOutputPlugin.cxx"),
    ("audio_output", "pulse",   "audio_output_params_pulse",   "output/plugins/PulseOutputPlugin.cxx"),
    ("audio_output", "httpd",   "audio_output_params_httpd",   "output/plugins/httpd/HttpdOutputPlugin.cxx"),
    ("audio_output", "fifo",    "audio_output_params_fifo",    "output/plugins/FifoOutputPlugin.cxx"),
    ("audio_output", "pipe",    "audio_output_params_pipe",    "output/plugins/PipeOutputPlugin.cxx"),
    ("audio_output", "null",    "audio_output_params_null",    "output/plugins/NullOutputPlugin.cxx"),
    ("audio_output", "shout",   "audio_output_params_shout",   "output/plugins/ShoutOutputPlugin.cxx"),
    ("audio_output", "recorder","audio_output_params_recorder","output/plugins/RecorderOutputPlugin.cxx"),
    ("audio_output", "oss",     "audio_output_params_oss",     "output/plugins/OssOutputPlugin.cxx"),
    ("audio_output", "jack",    "audio_output_params_jack",    "output/plugins/JackOutputPlugin.cxx"),
    ("audio_output", "pipewire","audio_output_params_pipewire","output/plugins/PipeWireOutputPlugin.cxx"),
    ("audio_output", "sndio",   "audio_output_params_sndio",   "output/plugins/SndioOutputPlugin.cxx"),
    ("audio_output", "openal",  "audio_output_params_openal",  "output/plugins/OpenALOutputPlugin.cxx"),
    ("audio_output", "osx",     "audio_output_params_osx",     "output/plugins/OSXOutputPlugin.cxx"),
    # Decoder plugins
    ("decoder", "ffmpeg",       "decoder_params_ffmpeg",       "decoder/plugins/FfmpegDecoderPlugin.cxx"),
    ("decoder", "fluidsynth",   "decoder_params_fluidsynth",   "decoder/plugins/FluidsynthDecoderPlugin.cxx"),
    ("decoder", "openmpt",      "decoder_params_openmpt",      "decoder/plugins/OpenmptDecoderPlugin.cxx"),
    ("decoder", "modplug",      "decoder_params_modplug",      "decoder/plugins/ModplugDecoderPlugin.cxx"),
    ("decoder", "mikmod",       "decoder_params_mikmod",       "decoder/plugins/MikmodDecoderPlugin.cxx"),
    ("decoder", "sidplay",      "decoder_params_sidplay",      "decoder/plugins/SidplayDecoderPlugin.cxx"),
    ("decoder", "vgmstream",    "decoder_params_vgmstream",    "decoder/plugins/VgmstreamDecoderPlugin.cxx"),
    ("decoder", "mpg123",       "decoder_params_mpg123",       "decoder/plugins/Mpg123DecoderPlugin.cxx"),
    ("decoder", "dsdiff",       "decoder_params_dsdiff",       "decoder/plugins/DsdiffDecoderPlugin.cxx"),
    # Input plugins
    ("input", "curl",           "input_params_curl",           "input/plugins/CurlInputPlugin.cxx"),
    ("input", "qobuz",          "input_params_qobuz",          "input/plugins/QobuzInputPlugin.cxx"),
    ("input", "cdio_paranoia",  "input_params_cdio_paranoia",  "input/plugins/CdioParanoiaInputPlugin.cxx"),
]


def add_block_params(filepath, array_name):
    """Add #include and .block_params = <array_name> to a plugin .cxx file."""
    with open(filepath, 'r') as f:
        content = f.read()

    # 1. Add #include "config/PluginParams.hxx" if not present
    include_line = '#include "config/PluginParams.hxx"'
    if include_line not in content:
        # Find a good insertion point: after the last #include "..." line
        lines = content.split('\n')
        last_include_idx = -1
        for i, line in enumerate(lines):
            if line.startswith('#include') and 'PluginParams' not in line:
                last_include_idx = i
        if last_include_idx >= 0:
            # Insert after the last regular include
            indent = ''
            lines.insert(last_include_idx + 1, include_line)
            content = '\n'.join(lines)
            modified = True
        else:
            print(f"  WARN: no #include found in {filepath}")
            modified = False
    else:
        modified = False

    # 2. Add .block_params = <array_name>, before closing };
    # The struct ends with "};" on its own line (possibly with trailing comma)
    bp_line = f'\t.block_params = {array_name},'
    if bp_line.strip() in content:
        print(f"  SKIP {filepath}: block_params already present")
        return False

    # Look for the closing "};" of the plugin struct
    # We need to find it after "output_plugin =" or "input_plugin_" or "decoder_plugin"
    marker_patterns = ['output_plugin =', 'input_plugin_', 'decoder_plugin =']
    struct_start = -1
    for pat in marker_patterns:
        idx = content.find(pat)
        if idx >= 0:
            struct_start = idx
            break

    if struct_start < 0:
        print(f"  WARN: cannot find plugin struct marker in {filepath}")
        return False

    # Find the matching "};" after struct_start
    close_pos = content.find('};', struct_start)
    if close_pos < 0:
        print(f"  WARN: cannot find '}};' closing struct in {filepath}")
        return False

    # Insert block_params line before "};"
    indent = '\t'
    before = content[:close_pos]
    # Strip trailing whitespace from before
    before = before.rstrip()
    after = content[close_pos:]

    content = before + '\n' + indent + '.block_params = ' + array_name + ',\n' + after

    with open(filepath, 'w') as f:
        f.write(content)

    print(f"  UPDATED {filepath}")
    return True


def main():
    src_dir = sys.argv[1] if len(sys.argv) > 1 else '.'
    count = 0
    for block_type, plugin_name, array_name, rel_path in PLUGIN_MAP:
        full_path = os.path.join(src_dir, rel_path)
        if not os.path.exists(full_path):
            print(f"  MISSING {full_path}")
            continue
        if add_block_params(full_path, array_name):
            count += 1

    print(f"\nUpdated {count} files.")


if __name__ == '__main__':
    main()

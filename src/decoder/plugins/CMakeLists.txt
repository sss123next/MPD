# Decoder plugins
set(DECODER_PLUGIN_SOURCES
  PcmDecoderPlugin.cxx
)
set(DECODER_PLUGIN_DEPS)

if(ENABLE_DSD)
  list(APPEND DECODER_PLUGIN_SOURCES
    DsdiffDecoderPlugin.cxx
    DsfDecoderPlugin.cxx
    DsdLib.cxx
  )
  if(ENABLE_ID3TAG)
    list(APPEND DECODER_PLUGIN_DEPS id3tag)
  endif()
endif()

if(ENABLE_FFMPEG)
  list(APPEND DECODER_PLUGIN_SOURCES
    FfmpegIo.cxx
    FfmpegMetaData.cxx
    FfmpegDecoderPlugin.cxx
  )
endif()

if(ENABLE_ADPLUG)
  list(APPEND DECODER_PLUGIN_SOURCES AdPlugDecoderPlugin.cxx)
endif()

if(ENABLE_FLAC)
  list(APPEND DECODER_PLUGIN_SOURCES
    FlacDecoderPlugin.cxx
    FlacInput.cxx
    FlacPcm.cxx
    FlacDomain.cxx
    FlacCommon.cxx
  )
endif()

if(ENABLE_VORBIS_DECODER OR ENABLE_TREMOR)
  list(APPEND DECODER_PLUGIN_SOURCES
    VorbisDecoderPlugin.cxx
    VorbisDomain.cxx
  )
endif()

if(ENABLE_OPUS)
  list(APPEND DECODER_PLUGIN_SOURCES
    OpusDecoderPlugin.cxx
    OpusDomain.cxx
    OpusHead.cxx
    OpusTags.cxx
  )
endif()

if(OGG_FOUND)
  list(APPEND DECODER_PLUGIN_SOURCES OggDecoder.cxx)
endif()

if(OGG_FOUND)
  list(APPEND DECODER_PLUGIN_SOURCES OggCodec.cxx)
endif()

if(ENABLE_FLUIDSYNTH)
  list(APPEND DECODER_PLUGIN_SOURCES FluidsynthDecoderPlugin.cxx)
endif()

if(ENABLE_AUDIOFILE)
  list(APPEND DECODER_PLUGIN_SOURCES AudiofileDecoderPlugin.cxx)
endif()

if(ENABLE_FAAD)
  list(APPEND DECODER_PLUGIN_SOURCES FaadDecoderPlugin.cxx)
endif()

if(ENABLE_GME)
  list(APPEND DECODER_PLUGIN_SOURCES GmeDecoderPlugin.cxx)
endif()

if(ENABLE_VGMSTREAM)
  list(APPEND DECODER_PLUGIN_SOURCES VgmstreamDecoderPlugin.cxx)
endif()

if(ENABLE_MAD)
  list(APPEND DECODER_PLUGIN_SOURCES MadDecoderPlugin.cxx)
  if(ENABLE_ID3TAG)
    list(APPEND DECODER_PLUGIN_DEPS id3tag)
  endif()
endif()

if(ENABLE_MIKMOD)
  list(APPEND DECODER_PLUGIN_SOURCES MikmodDecoderPlugin.cxx)
endif()

if(ENABLE_MODPLUG)
  list(APPEND DECODER_PLUGIN_SOURCES
    ModplugDecoderPlugin.cxx
    ModCommon.cxx
  )
endif()

if(ENABLE_OPENMPT)
  list(APPEND DECODER_PLUGIN_SOURCES
    OpenmptDecoderPlugin.cxx
    ModCommon.cxx
  )
endif()

if(ENABLE_MPCDEC)
  list(APPEND DECODER_PLUGIN_SOURCES MpcdecDecoderPlugin.cxx)
endif()

if(ENABLE_MPG123)
  list(APPEND DECODER_PLUGIN_SOURCES Mpg123DecoderPlugin.cxx)
  if(ENABLE_ID3TAG)
    list(APPEND DECODER_PLUGIN_DEPS id3tag)
  endif()
endif()

if(ENABLE_SNDFILE)
  list(APPEND DECODER_PLUGIN_SOURCES SndfileDecoderPlugin.cxx)
endif()

if(ENABLE_WAVPACK)
  list(APPEND DECODER_PLUGIN_SOURCES WavpackDecoderPlugin.cxx)
endif()

if(ENABLE_WILDMIDI)
  list(APPEND DECODER_PLUGIN_SOURCES WildmidiDecoderPlugin.cxx)
endif()

if(ENABLE_SIDPLAY)
  list(APPEND DECODER_PLUGIN_SOURCES SidplayDecoderPlugin.cxx)
  include(CheckIncludeFileCXX)
  set(CMAKE_REQUIRED_INCLUDES ${SIDPLAYFP_INCLUDE_DIRS})
  check_include_file_cxx("sidplayfp/builders/residfp.h" HAVE_RESID_BUILDER)
  unset(CMAKE_REQUIRED_INCLUDES)
  if(HAVE_RESID_BUILDER)
    add_compile_definitions(HAVE_RESID_BUILDER=1)
  endif()
endif()

if(ENABLE_PSGPLAY)
  list(APPEND DECODER_PLUGIN_SOURCES PsgplayDecoderPlugin.cxx)
endif()

add_library(decoder_plugins STATIC ${DECODER_PLUGIN_SOURCES})
target_include_directories(decoder_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_include_directories(decoder_plugins SYSTEM PUBLIC ${OPUS_INCLUDE_DIRS})
# input_glue is a real dependency, not decoration: OpusDecoderPlugin.cxx:484 and
# VorbisDecoderPlugin.cxx:373 construct InputStreamReader, whose vtable is
# emitted into libinput_glue.a from src/input/CMakeLists.txt:39.  The meson
# reference never named it because meson resolves the whole closure inside a
# link group; CMake emits a static library's PUBLIC deps after the archive
# itself, so a consumer that names input_glue itself (the playlist-plugins test
# does) gets it placed to the left of the archive which needs it and links with
# "undefined reference to vtable for InputStreamReader".  src/mpd never noticed
# because its libraries are wrapped in --start-group.
target_link_libraries(decoder_plugins PUBLIC
  ${DECODER_PLUGIN_DEPS}
  input_glue
  log
  decoder_api
  pcm
  crypto
  tag
)
if(ENABLE_OPUS)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${OPUS_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${OPUS_LIBRARIES})
endif()
if(OGG_FOUND)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${OGG_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${OGG_LIBRARIES})
endif()
if(ENABLE_FLAC)
  target_link_libraries(decoder_plugins PUBLIC flac)
endif()
if(ENABLE_VORBIS_DECODER OR ENABLE_TREMOR)
  target_link_libraries(decoder_plugins PUBLIC vorbis)
endif()
if(ENABLE_ADPLUG)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${ADPLUG_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${ADPLUG_LIBRARIES})
endif()
if(ENABLE_MAD)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${MAD_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${MAD_LIBRARY})
endif()
if(ENABLE_MPG123)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${MPG123_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${MPG123_LIBRARY})
endif()
if(ENABLE_FAAD)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${FAAD_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${FAAD_LIBRARY} ${FAAD_LIBRARIES})
endif()
if(FFMPEG_FOUND)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${FFMPEG_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${FFMPEG_LIBRARIES})
endif()
if(ENABLE_FLUIDSYNTH)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${FLUIDSYNTH_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${FLUIDSYNTH_LIBRARIES})
endif()
if(ENABLE_GME)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${GME_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${GME_LIBRARIES})
endif()
if(ENABLE_SNDFILE)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${SNDFILE_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${SNDFILE_LIBRARIES})
endif()
if(ENABLE_WAVPACK)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${WAVPACK_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${WAVPACK_LIBRARIES})
endif()
if(ENABLE_MODPLUG)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${MODPLUG_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${MODPLUG_LIBRARIES})
endif()
if(ENABLE_OPENMPT)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${OPENMPT_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${OPENMPT_LIBRARIES})
endif()
if(ENABLE_MIKMOD)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${MIKMOD_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${MIKMOD_LIBRARIES})
endif()
if(ENABLE_SIDPLAY)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${SIDPLAYFP_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${SIDPLAYFP_LIBRARIES})
endif()
if(ENABLE_WILDMIDI)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${WILDMIDI_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${WILDMIDI_LIBRARIES})
endif()
if(ENABLE_AUDIOFILE)
  target_include_directories(decoder_plugins SYSTEM PUBLIC ${AUDIOFILE_INCLUDE_DIRS})
  target_link_libraries(decoder_plugins PUBLIC ${AUDIOFILE_LIBRARIES})
endif()
if(MPCDEC_LIBRARY)
  target_link_libraries(decoder_plugins PUBLIC ${MPCDEC_LIBRARY})
endif()
if(VGMSTREAM_LIBRARY)
  target_link_libraries(decoder_plugins PUBLIC ${VGMSTREAM_LIBRARY})
endif()
if(ENABLE_PSGPLAY)
  target_link_libraries(decoder_plugins PUBLIC psgplay)
endif()
mpd_add_compile_flags(decoder_plugins)

# Features.h is generated in src/decoder/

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

if(ENABLE_VORBIS_DECODER)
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

if(XIPH_SOURCES)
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
  include(CheckIncludeFile)
  check_include_file("sidplayfp/builders/residfp.h" HAVE_RESID_BUILDER)
  if(HAVE_RESID_BUILDER)
    add_compile_definitions(HAVE_RESID_BUILDER=1)
  endif()
endif()

if(ENABLE_PSGPLAY)
  list(APPEND DECODER_PLUGIN_SOURCES PsgplayDecoderPlugin.cxx)
endif()

add_library(decoder_plugins STATIC ${DECODER_PLUGIN_SOURCES})
target_include_directories(decoder_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(decoder_plugins PUBLIC
  ${DECODER_PLUGIN_DEPS}
  log
  decoder_api
  pcm
  crypto
  tag
)
mpd_add_compile_flags(decoder_plugins)

# Features.h is generated in src/decoder/

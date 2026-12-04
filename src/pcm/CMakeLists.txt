# PCM library
# pcm_basic
set(PCM_BASIC_SOURCES
  CheckAudioFormat.cxx
  AudioFormat.cxx
  AudioParser.cxx
  SampleFormat.cxx
  Interleave.cxx
  Buffer.cxx
  Export.cxx
  Dop.cxx
  Volume.cxx
  Silence.cxx
  Mix.cxx
  Pack.cxx
  Order.cxx
  Dither.cxx
)

if(ENABLE_DSD)
  list(APPEND PCM_BASIC_SOURCES
    Dsd16.cxx
    Dsd32.cxx
    PcmDsd.cxx
    Dsd2Pcm.cxx
  )
endif()

add_library(pcm_basic STATIC ${PCM_BASIC_SOURCES})
target_include_directories(pcm_basic PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(pcm_basic PUBLIC util fmt::fmt)
mpd_add_compile_flags(pcm_basic)

# pcm main
set(PCM_SOURCES
  Convert.cxx
  PcmChannels.cxx
  PcmFormat.cxx
  FormatConverter.cxx
  ChannelsConverter.cxx
  GlueResampler.cxx
  FallbackResampler.cxx
  ConfiguredResampler.cxx
  Normalizer.cxx
  ReplayGainAnalyzer.cxx
  MixRampAnalyzer.cxx
  MixRampGlue.cxx
)

if(ENABLE_LIBSAMPLERATE)
  list(APPEND PCM_SOURCES LibsamplerateResampler.cxx)
endif()
if(ENABLE_SOXR)
  list(APPEND PCM_SOURCES SoxrResampler.cxx)
endif()

add_library(pcm STATIC ${PCM_SOURCES})
target_include_directories(pcm PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(pcm PUBLIC util pcm_basic log config)
if(ENABLE_LIBSAMPLERATE)
  target_link_libraries(pcm PUBLIC ${SAMPLERATE_LIBRARIES})
  target_include_directories(pcm SYSTEM PUBLIC ${SAMPLERATE_INCLUDE_DIRS})
endif()
if(ENABLE_SOXR)
  target_link_libraries(pcm PUBLIC ${SOXR_LIBRARIES})
  target_include_directories(pcm SYSTEM PUBLIC ${SOXR_INCLUDE_DIRS})
endif()
mpd_add_compile_flags(pcm)

# Generate Features.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)

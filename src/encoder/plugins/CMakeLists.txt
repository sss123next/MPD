# Encoder plugins
set(ENCODER_PLUGIN_SOURCES
  NullEncoderPlugin.cxx
)

if(OGG_FOUND)
  list(APPEND ENCODER_PLUGIN_SOURCES OggEncoder.cxx)
endif()

if(ENABLE_FLAC)
  list(APPEND ENCODER_PLUGIN_SOURCES FlacEncoderPlugin.cxx)
endif()

if(ENABLE_OPUS)
  list(APPEND ENCODER_PLUGIN_SOURCES OpusEncoderPlugin.cxx)
endif()

if(ENABLE_VORBISENC)
  list(APPEND ENCODER_PLUGIN_SOURCES VorbisEncoderPlugin.cxx)
endif()

if(ENABLE_LAME)
  list(APPEND ENCODER_PLUGIN_SOURCES LameEncoderPlugin.cxx)
endif()

if(ENABLE_TWOLAME)
  list(APPEND ENCODER_PLUGIN_SOURCES TwolameEncoderPlugin.cxx)
endif()

if(ENABLE_SHINE)
  list(APPEND ENCODER_PLUGIN_SOURCES ShineEncoderPlugin.cxx)
endif()

if(ENABLE_WAVE_ENCODER OR NEED_WAVE_ENCODER)
  list(APPEND ENCODER_PLUGIN_SOURCES WaveEncoderPlugin.cxx)
endif()

add_library(encoder_plugins STATIC ${ENCODER_PLUGIN_SOURCES})
target_include_directories(encoder_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
# config and tag are real dependencies, not decoration: every plugin reads its
# settings through ConfigBlock::GetBlockValue() and names its comments through
# tag_item_names.  The meson reference listed config_dep and tag_dep here too;
# without them src/mpd still linked only because libconfig.a and libtag.a
# happen to appear again further to the right, while a consumer that names
# them itself gets them placed before the archive that needs them (the encoder
# test did) -- an undefined reference out of thin air.
target_link_libraries(encoder_plugins PUBLIC
  config
  tag
  pcm_basic
  log
)
if(ENABLE_FLAC)
  target_link_libraries(encoder_plugins PUBLIC flac)
endif()
if(OGG_FOUND)
  target_link_libraries(encoder_plugins PUBLIC ogg)
endif()
if(ENABLE_OPUS)
  target_include_directories(encoder_plugins SYSTEM PUBLIC ${OPUS_INCLUDE_DIRS})
  target_link_libraries(encoder_plugins PUBLIC ${OPUS_LIBRARIES})
endif()
if(ENABLE_VORBISENC)
  target_include_directories(encoder_plugins SYSTEM PUBLIC ${VORBISENC_INCLUDE_DIRS} ${VORBIS_INCLUDE_DIRS})
  target_link_libraries(encoder_plugins PUBLIC ${VORBISENC_LIBRARIES} "-lvorbis")
endif()
if(ENABLE_LAME)
  target_include_directories(encoder_plugins SYSTEM PUBLIC ${LAME_INCLUDE_DIRS})
  target_link_libraries(encoder_plugins PUBLIC ${LAME_LIBRARY} mp3lame)
endif()
if(ENABLE_TWOLAME)
  target_include_directories(encoder_plugins SYSTEM PUBLIC ${TWOLAME_INCLUDE_DIRS})
  target_link_libraries(encoder_plugins PUBLIC ${TWOLAME_LIBRARIES})
endif()
if(ENABLE_SHINE)
  target_include_directories(encoder_plugins SYSTEM PUBLIC ${SHINE_INCLUDE_DIRS})
  target_link_libraries(encoder_plugins PUBLIC ${SHINE_LIBRARIES})
endif()
mpd_add_compile_flags(encoder_plugins)

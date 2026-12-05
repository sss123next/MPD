# Encoder library
set(NEED_ENCODER FALSE)
set(NEED_WAVE_ENCODER FALSE)

# Propagate need_encoder from output plugins
# (will be set by output plugins cmake via directory properties or global variables)
# For now, assume encoder is needed if any encoding output is enabled
if(ENABLE_HTTPD OR ENABLE_RECORDER OR ENABLE_SHOUT)
  set(NEED_ENCODER TRUE)
endif()
if(ENABLE_SNAPCAST)
  set(NEED_WAVE_ENCODER TRUE)
endif()

if(NOT NEED_ENCODER AND NOT NEED_WAVE_ENCODER)
  add_library(encoder_glue INTERFACE)
  configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/Features.h
  )
  return()
endif()

# Encoder API
add_library(encoder_api INTERFACE)

# Plugins
add_subdirectory(plugins)

# encoder_glue
if(NEED_WAVE_ENCODER AND NOT NEED_ENCODER)
  # Special case: only Wave encoder needed (for Snapcast)
  add_library(encoder_glue STATIC
    plugins/WaveEncoderPlugin.cxx
  )
  target_include_directories(encoder_glue PUBLIC ${INC_BASE} ${INC_BUILD})
  mpd_add_compile_flags(encoder_glue)
else()
  add_library(encoder_glue STATIC
    Configured.cxx
    ToOutputStream.cxx
    EncoderList.cxx
  )
  target_include_directories(encoder_glue PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(encoder_glue PUBLIC fmt::fmt encoder_plugins)
  mpd_add_compile_flags(encoder_glue)
endif()

# Generate Features.h
if(NEED_ENCODER OR NEED_WAVE_ENCODER)
  set(ENABLE_ENCODER 1)
  if(ENABLE_FLAC)
    set(ENABLE_FLAC_ENCODER 1)
  endif()
endif()
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)

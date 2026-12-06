# Decoder library

# decoder_api
add_library(decoder_api STATIC
  DecoderAPI.cxx
  Domain.cxx
  Reader.cxx
  DecoderBuffer.cxx
  DecoderPlugin.cxx
)
target_include_directories(decoder_api PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(decoder_api PUBLIC log pcm_basic)
mpd_add_compile_flags(decoder_api)

# Plugins
add_subdirectory(plugins)

# decoder_glue
add_library(decoder_glue STATIC
  DecoderList.cxx
)
target_include_directories(decoder_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(decoder_glue PUBLIC log decoder_api decoder_plugins)
mpd_add_compile_flags(decoder_glue)

# Generate Features.h
if(ENABLE_MIKMOD)
  set(ENABLE_LIBMIKMOD 1)
endif()
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)

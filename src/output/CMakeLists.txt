# Output library

# output_api
add_library(output_api STATIC
  OutputPlugin.cxx
  Interface.cxx
  Timer.cxx
)
target_include_directories(output_api PUBLIC ${INC_BASE} ${INC_BUILD})
mpd_add_compile_flags(output_api)

# output_registry
add_library(output_registry STATIC
  Registry.cxx
)
target_include_directories(output_registry PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(output_registry PUBLIC fmt::fmt)
mpd_add_compile_flags(output_registry)

# output_glue
add_library(output_glue STATIC
  Defaults.cxx
  Filtered.cxx
  AllOutputs.cxx
  MultipleOutputs.cxx
  SharedPipeConsumer.cxx
  Source.cxx
  Thread.cxx
  Domain.cxx
  Control.cxx
  State.cxx
  Print.cxx
  OutputCommand.cxx
  Init.cxx
)
target_include_directories(output_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(output_glue PUBLIC fmt::fmt output_registry output_plugins filter_plugins)
mpd_add_compile_flags(output_glue)

# Generate Features.h
if(ENABLE_AO)
  set(ENABLE_AO 1)
endif()
# Условия ниже задают и состав исходников output_plugins, и таблицу реестра:
# расхождение двух половин стоит как undefined symbol на линковке (под Windows
# fifo/pipe не собираются, а реестр на них ссылался).
if(ENABLE_FIFO AND NOT IS_WINDOWS)
  set(HAVE_FIFO 1)
endif()
if(ENABLE_HTTPD)
  set(ENABLE_HTTPD_OUTPUT 1)
endif()
if(ENABLE_JACK)
  set(ENABLE_JACK 1)
endif()
if(ENABLE_OPENAL)
  set(HAVE_OPENAL 1)
endif()
if(ENABLE_PIPE AND NOT IS_WINDOWS AND NOT IS_ANDROID)
  set(ENABLE_PIPE_OUTPUT 1)
endif()
if(ENABLE_PIPEWIRE)
  set(ENABLE_PIPEWIRE 1)
endif()
if(ENABLE_PULSE)
  set(ENABLE_PULSE 1)
endif()
if(ENABLE_RECORDER)
  set(ENABLE_RECORDER_OUTPUT 1)
endif()
if(ENABLE_SHOUT)
  set(HAVE_SHOUT 1)
endif()
if(IS_DARWIN)
  set(HAVE_OSX 1)
endif()
if(ENABLE_SNAPCAST)
  set(ENABLE_SNAPCAST_OUTPUT 1)
endif()
if(ENABLE_SOLARIS_OUTPUT)
  set(ENABLE_SOLARIS_OUTPUT 1)
endif()
if(ENABLE_SNDIO)
  set(ENABLE_SNDIO_OUTPUT 1)
endif()
if(IS_WINDOWS)
  set(ENABLE_WINMM_OUTPUT 1)
  set(ENABLE_WASAPI_OUTPUT 1)
endif()

configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)

# Плагины подключаются после макросов: plugins/CMakeLists.txt берёт те же
# HAVE_FIFO / ENABLE_PIPE_OUTPUT, которыми пользуется реестр.
add_subdirectory(plugins)

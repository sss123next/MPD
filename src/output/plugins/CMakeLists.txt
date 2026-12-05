# Output plugins
set(OUTPUT_PLUGIN_SOURCES
  NullOutputPlugin.cxx
)

set(OUTPUT_PLUGIN_DEPS
  output_api
  config
  tag
  log
)

set(NEED_ENCODER FALSE)
set(NEED_WAVE_ENCODER FALSE)

if(ENABLE_ALSA)
  list(APPEND OUTPUT_PLUGIN_SOURCES AlsaOutputPlugin.cxx)
  list(APPEND OUTPUT_PLUGIN_DEPS event)
endif()

if(ENABLE_AO)
  list(APPEND OUTPUT_PLUGIN_SOURCES AoOutputPlugin.cxx)
endif()

if(ENABLE_FIFO AND NOT IS_WINDOWS)
  list(APPEND OUTPUT_PLUGIN_SOURCES FifoOutputPlugin.cxx)
endif()

if(ENABLE_HTTPD)
  list(APPEND OUTPUT_PLUGIN_SOURCES
    httpd/IcyMetaDataServer.cxx
    httpd/HttpdClient.cxx
    httpd/HttpdOutputPlugin.cxx
  )
  list(APPEND OUTPUT_PLUGIN_DEPS event net)
  set(NEED_ENCODER TRUE)
endif()

if(ENABLE_JACK)
  list(APPEND OUTPUT_PLUGIN_SOURCES JackOutputPlugin.cxx)
endif()

if(ENABLE_OPENAL)
  list(APPEND OUTPUT_PLUGIN_SOURCES OpenALOutputPlugin.cxx)
endif()

if(ENABLE_OSS)
  list(APPEND OUTPUT_PLUGIN_SOURCES OssOutputPlugin.cxx)
endif()

if(IS_DARWIN)
  list(APPEND OUTPUT_PLUGIN_SOURCES OSXOutputPlugin.cxx)
endif()

if(ENABLE_PIPE AND NOT IS_WINDOWS AND NOT ANDROID)
  list(APPEND OUTPUT_PLUGIN_SOURCES PipeOutputPlugin.cxx)
endif()

if(ENABLE_PIPEWIRE)
  list(APPEND OUTPUT_PLUGIN_SOURCES PipeWireOutputPlugin.cxx)
endif()

if(ENABLE_PULSE)
  list(APPEND OUTPUT_PLUGIN_SOURCES PulseOutputPlugin.cxx)
endif()

if(ENABLE_RECORDER)
  list(APPEND OUTPUT_PLUGIN_SOURCES RecorderOutputPlugin.cxx)
  set(NEED_ENCODER TRUE)
endif()

if(ENABLE_SHOUT)
  list(APPEND OUTPUT_PLUGIN_SOURCES ShoutOutputPlugin.cxx)
  set(NEED_ENCODER TRUE)
endif()

if(ANDROID)
  list(APPEND OUTPUT_PLUGIN_SOURCES sles/SlesOutputPlugin.cxx)
endif()

if(ENABLE_SNDIO)
  list(APPEND OUTPUT_PLUGIN_SOURCES SndioOutputPlugin.cxx)
endif()

if(ENABLE_SNAPCAST)
  list(APPEND OUTPUT_PLUGIN_SOURCES
    snapcast/SnapcastOutputPlugin.cxx
    snapcast/Client.cxx
  )
  list(APPEND OUTPUT_PLUGIN_DEPS event net nlohmann_json zeroconf)
  set(NEED_WAVE_ENCODER TRUE)
endif()

if(ENABLE_SOLARIS_OUTPUT)
  list(APPEND OUTPUT_PLUGIN_SOURCES SolarisOutputPlugin.cxx)
endif()

if(ENABLE_TINYALSA)
  list(APPEND OUTPUT_PLUGIN_SOURCES TinyAlsaOutputPlugin.cxx)
  list(APPEND OUTPUT_PLUGIN_DEPS system)
endif()

if(IS_WINDOWS)
  list(APPEND OUTPUT_PLUGIN_SOURCES WinmmOutputPlugin.cxx)
  list(APPEND OUTPUT_PLUGIN_SOURCES
    wasapi/WasapiOutputPlugin.cxx
  )
endif()

add_library(output_plugins STATIC ${OUTPUT_PLUGIN_SOURCES})
target_include_directories(output_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(output_plugins PUBLIC ${OUTPUT_PLUGIN_DEPS})
if(ENABLE_ALSA)
  target_link_libraries(output_plugins PUBLIC alsa)
endif()
if(ENABLE_AO)
  target_link_libraries(output_plugins PUBLIC ${AO_LIBRARIES})
endif()
if(ENABLE_JACK)
  target_link_libraries(output_plugins PUBLIC ${JACK_LIBRARIES})
endif()
if(ENABLE_PIPEWIRE)
  target_link_libraries(output_plugins PUBLIC pipewire)
  target_link_libraries(output_plugins PUBLIC "-lpipewire-0.3")
endif()
if(ENABLE_PULSE)
  target_link_libraries(output_plugins PUBLIC pulse)
  target_link_libraries(output_plugins PUBLIC "-lpulse")
endif()
if(ENABLE_SHOUT)
  target_link_libraries(output_plugins PUBLIC ${SHOUT_LIBRARIES})
endif()
if(ENABLE_TINYALSA)
  target_link_libraries(output_plugins PUBLIC tinyalsa)
endif()
if(IS_WINDOWS)
  target_link_libraries(output_plugins PUBLIC winmm ksuser ole32 system_windows win32)
endif()
mpd_add_compile_flags(output_plugins)

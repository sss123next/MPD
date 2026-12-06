# Mixer plugins
set(MIXER_PLUGIN_SOURCES
  NullMixerPlugin.cxx
  SoftwareMixerPlugin.cxx
)

if(ENABLE_ALSA)
  list(APPEND MIXER_PLUGIN_SOURCES
    AlsaMixerPlugin.cxx
    VolumeMapping.cxx
  )
endif()

if(HAVE_OSS)
  list(APPEND MIXER_PLUGIN_SOURCES OssMixerPlugin.cxx)
endif()

if(IS_DARWIN)
  list(APPEND MIXER_PLUGIN_SOURCES OSXMixerPlugin.cxx)
endif()

if(ENABLE_PIPEWIRE)
  list(APPEND MIXER_PLUGIN_SOURCES PipeWireMixerPlugin.cxx)
endif()

if(ENABLE_PULSE)
  list(APPEND MIXER_PLUGIN_SOURCES PulseMixerPlugin.cxx)
endif()

if(ENABLE_SNDIO)
  list(APPEND MIXER_PLUGIN_SOURCES SndioMixerPlugin.cxx)
endif()

if(ENABLE_TINYALSA)
  list(APPEND MIXER_PLUGIN_SOURCES TinyAlsaMixerPlugin.cxx)
endif()

if(IS_WINDOWS)
  list(APPEND MIXER_PLUGIN_SOURCES
    WinmmMixerPlugin.cxx
    WasapiMixerPlugin.cxx
  )
endif()

if(IS_ANDROID)
  list(APPEND MIXER_PLUGIN_SOURCES AndroidMixerPlugin.cxx)
endif()

add_library(mixer_plugins STATIC ${MIXER_PLUGIN_SOURCES})
target_include_directories(mixer_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(mixer_plugins PUBLIC mixer_api log config)
if(ENABLE_ALSA)
  target_link_libraries(mixer_plugins PUBLIC alsa)
endif()
mpd_add_compile_flags(mixer_plugins)

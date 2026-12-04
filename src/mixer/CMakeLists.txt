# Mixer library

# mixer_api
add_library(mixer_api STATIC
  Mixer.cxx
  Control.cxx
)
target_include_directories(mixer_api PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(mixer_api PUBLIC thread)
mpd_add_compile_flags(mixer_api)

# Plugins
add_subdirectory(plugins)

# mixer_glue
add_library(mixer_glue STATIC
  Type.cxx
  All.cxx
)
target_include_directories(mixer_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(mixer_glue PUBLIC mixer_api log mixer_plugins)
mpd_add_compile_flags(mixer_glue)

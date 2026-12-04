# Filter plugins
set(FILTER_PLUGIN_SOURCES)
set(FILTER_PLUGIN_DEPS fmt::fmt)

if(HAVE_LIBAVFILTER)
  list(APPEND FILTER_PLUGIN_SOURCES
    FfmpegFilter.cxx
    FfmpegFilterPlugin.cxx
    HdcdFilterPlugin.cxx
  )
  list(APPEND FILTER_PLUGIN_DEPS ffmpeg)
endif()

add_library(filter_plugins STATIC
  NullFilterPlugin.cxx
  TwoFilters.cxx
  AutoConvertFilterPlugin.cxx
  ConvertFilterPlugin.cxx
  RouteFilterPlugin.cxx
  NormalizeFilterPlugin.cxx
  ReplayGainFilterPlugin.cxx
  VolumeFilterPlugin.cxx
  ${FILTER_PLUGIN_SOURCES}
)
target_include_directories(filter_plugins PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(filter_plugins PUBLIC
  ${FILTER_PLUGIN_DEPS}
  log
)
mpd_add_compile_flags(filter_plugins)

# Filter library

# filter_api
add_library(filter_api STATIC
  Observer.cxx
)
target_include_directories(filter_api PUBLIC ${INC_BASE} ${INC_BUILD})
mpd_add_compile_flags(filter_api)

# Plugins
add_subdirectory(plugins)

# filter_glue
add_library(filter_glue STATIC
  Registry.cxx
  Factory.cxx
  LoadOne.cxx
  LoadChain.cxx
)
target_include_directories(filter_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(filter_glue PUBLIC fmt::fmt filter_api filter_plugins)
mpd_add_compile_flags(filter_glue)

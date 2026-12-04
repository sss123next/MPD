# Neighbor library
if(NOT ENABLE_NEIGHBOR OR NOT ENABLE_DATABASE)
  add_compile_definitions(ENABLE_NEIGHBOR_PLUGINS=0)
  add_library(neighbor_glue INTERFACE)
  return()
endif()

add_library(neighbor_api INTERFACE)

# Plugins
add_subdirectory(plugins)

if(NOT ENABLE_NEIGHBOR_PLUGINS)
  add_compile_definitions(ENABLE_NEIGHBOR_PLUGINS=0)
  add_library(neighbor_glue INTERFACE)
  return()
endif()

add_compile_definitions(ENABLE_NEIGHBOR_PLUGINS=1)

# neighbor_glue
add_library(neighbor_glue STATIC
  Glue.cxx
  Registry.cxx
)
target_include_directories(neighbor_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(neighbor_glue PUBLIC fmt::fmt config)
mpd_add_compile_flags(neighbor_glue)

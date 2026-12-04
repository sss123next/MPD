# Storage library

# storage_api
add_library(storage_api STATIC
  StorageInterface.cxx
  StoragePlugin.cxx
  MemoryDirectoryReader.cxx
)
target_include_directories(storage_api PUBLIC ${INC_BASE} ${INC_BUILD})
mpd_add_compile_flags(storage_api)

# Plugins
add_subdirectory(plugins)

# storage_glue
add_library(storage_glue STATIC
  Registry.cxx
  CompositeStorage.cxx
  Configured.cxx
)
target_include_directories(storage_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(storage_glue PUBLIC uri log fs_glue storage_api storage_plugins)
mpd_add_compile_flags(storage_glue)

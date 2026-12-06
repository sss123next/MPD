# Archive library

# archive_api
add_library(archive_api STATIC
  ArchiveList.cxx
)
target_include_directories(archive_api PUBLIC ${INC_BASE} ${INC_BUILD})
mpd_add_compile_flags(archive_api)

# Plugins
add_subdirectory(plugins)

# Set found_archive_plugin from plugins
if(ENABLE_ISO9660 OR ENABLE_BZIP2 OR ENABLE_ZZIP)
  set(ENABLE_ARCHIVE TRUE)
  set(ENABLE_ARCHIVE TRUE PARENT_SCOPE)
else()
  set(ENABLE_ARCHIVE FALSE)
  set(ENABLE_ARCHIVE FALSE PARENT_SCOPE)
endif()

if(ENABLE_BZIP2)
  set(ENABLE_BZ2 1)
endif()

if(NOT ENABLE_ARCHIVE)
  # Generate Features.h with ENABLE_ARCHIVE=0
  configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/Features.h
  )
  # Provide an empty target so mpd can link against it
  add_library(archive_glue INTERFACE)
  return()
endif()

# archive_glue
add_library(archive_glue STATIC
  ArchivePlugin.cxx
  ../input/plugins/ArchiveInputPlugin.cxx
)
target_include_directories(archive_glue PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(archive_glue PUBLIC log)
mpd_add_compile_flags(archive_glue)

# Generate Features.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)

# Archive library

# archive_api
add_library(archive_api STATIC
  ArchiveList.cxx
)
target_include_directories(archive_api PUBLIC ${INC_BASE} ${INC_BUILD})
# config: archive_plugin_init_all() reads each plugin's "enabled" flag through
# ConfigData::FindBlock() (src/config/Data.cxx) and
# ConfigBlock::GetBlockValue() (src/config/Block.cxx), both in libconfig.a --
# taking a #ConfigData by reference is not the same as defining its members.
# Meson's archive_api named no dependency at all (mpd listed config_dep in its
# own closure), so the gap surfaced only for a consumer which pulls archive_api
# without naming config early enough on the link line.
target_link_libraries(archive_api PUBLIC config)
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
# input_glue: ArchivePlugin.cxx and ArchiveInputPlugin.cxx open the archive
# file itself with OpenLocalInputStream() and read it through InputStream, so
# the archive library is a caller, not just a callee.  input_glue names this
# library back (src/input/CMakeLists.txt) for the same reason -- Open.cxx and
# LocalOpen.cxx fall back to OpenArchiveInputStream() -- and the two archives
# really are mutually recursive: src/mpd has always wrapped them in
# --start-group (src/CMakeLists.txt).  Declaring both edges lets CMake emit
# that group itself, which is what makes a test target which links both
# (test-playlist) link at all once an archive plugin is enabled.
#
# archive_api and archive_plugins repeat meson's archive_glue_dep (meson
# reference, src/archive/meson.build before 174a842fc): ArchiveInputPlugin.cxx
# picks the plugin with archive_plugin_from_suffix() from ArchiveList.cxx, and
# that file's registry table holds the plugin symbols themselves.  Neither mpd
# nor meson noticed the gap -- the first names both targets by hand, the second
# expands the static closure on its own.
target_link_libraries(archive_glue PUBLIC
  log input_glue archive_api archive_plugins)
mpd_add_compile_flags(archive_glue)

# Generate Features.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)

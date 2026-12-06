# Filesystem library
# Sub-library: fs_path
add_library(fs_path STATIC Traits.cxx)
target_include_directories(fs_path PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(fs_path PUBLIC util uri fmt::fmt)
mpd_add_compile_flags(fs_path)

# Main fs library
set(FS_SOURCES
  Config.cxx
  Charset.cxx
  Glob.cxx
  Path.cxx
  Path2.cxx
  AllocatedPath.cxx
  NarrowPath.cxx
  FileSystem.cxx
  Open.cxx
  List.cxx
  LookupFile.cxx
  DirectoryReader.cxx
  FileInfo.cxx
)

if(IS_WINDOWS)
  list(APPEND FS_SOURCES ReservedName.cxx)
endif()

add_library(fs STATIC ${FS_SOURCES})
target_include_directories(fs PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(fs PUBLIC fs_path io icu fmt::fmt fmt_helpers)
if(IS_WINDOWS)
  target_link_libraries(fs PUBLIC shlwapi)
endif()
mpd_add_compile_flags(fs)

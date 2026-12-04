# Windows-specific code
if(IS_WINDOWS)
  add_library(win32 STATIC
    ComWorker.cxx
    HResult.cxx
    PropVariant.cxx
  )
  target_include_directories(win32 PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(win32 PUBLIC fmt::fmt util)
  mpd_add_compile_flags(win32)
else()
  add_library(win32 INTERFACE)
endif()

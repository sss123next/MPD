if(ENABLE_FFMPEG)
  add_library(ffmpeg STATIC
    Init.cxx
    LogCallback.cxx
    Error.cxx
    Domain.cxx
    Interleave.cxx
    Filter.cxx
    DetectFilterFormat.cxx
  )
  target_include_directories(ffmpeg PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(ffmpeg PUBLIC
    ${FFMPEG_LIBRARIES}
    fmt::fmt
  )
  target_include_directories(ffmpeg SYSTEM PUBLIC
    ${FFMPEG_INCLUDE_DIRS}
  )
  target_link_directories(ffmpeg PUBLIC ${FFMPEG_LIBRARY_DIRS})
  mpd_add_compile_flags(ffmpeg)
  add_compile_definitions(ENABLE_FFMPEG=1 HAVE_LIBAVUTIL=1)
else()
  add_library(ffmpeg INTERFACE)
endif()

# libavfilter (optional)
if(LIBAVFILTER_FOUND)
  add_compile_definitions(HAVE_LIBAVFILTER=1)
endif()

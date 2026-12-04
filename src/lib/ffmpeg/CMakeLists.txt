if(ENABLE_FFMPEG)
  add_library(ffmpeg STATIC
    FfmpegInit.cxx
    FfmpegLog.cxx
    FfmpegError.cxx
    FfmpegIo.cxx
    AvaioStream.cxx
    Domain.cxx
    FfmpegStream.cxx
  )
  target_include_directories(ffmpeg PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(ffmpeg PUBLIC
    ${LIBAVFORMAT_LIBRARIES}
    ${LIBAVCODEC_LIBRARIES}
    ${LIBAVUTIL_LIBRARIES}
  )
  target_include_directories(ffmpeg SYSTEM PUBLIC
    ${LIBAVFORMAT_INCLUDE_DIRS}
    ${LIBAVCODEC_INCLUDE_DIRS}
    ${LIBAVUTIL_INCLUDE_DIRS}
  )
  mpd_add_compile_flags(ffmpeg)
  add_compile_definitions(ENABLE_FFMPEG=1 HAVE_LIBAVUTIL=1)
else()
  add_library(ffmpeg INTERFACE)
endif()

# libavfilter (optional)
if(LIBAVFILTER_FOUND)
  add_compile_definitions(HAVE_LIBAVFILTER=1)
endif()

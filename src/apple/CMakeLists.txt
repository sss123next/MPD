# macOS-specific code
if(IS_DARWIN)
  find_library(AUDIO_TOOLBOX AudioToolbox)
  find_library(AUDIO_UNIT AudioUnit)
  find_library(CORE_AUDIO CoreAudio)
  find_library(CORE_FOUNDATION CoreFoundation)

  add_library(apple STATIC
    AudioObject.cxx
    Throw.cxx
  )
  target_include_directories(apple PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(apple PUBLIC
    ${AUDIO_TOOLBOX} ${AUDIO_UNIT} ${CORE_AUDIO} ${CORE_FOUNDATION}
    fmt::fmt
  )
  mpd_add_compile_flags(apple)
else()
  add_library(apple INTERFACE)
endif()

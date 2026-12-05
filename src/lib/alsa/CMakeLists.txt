if(ENABLE_ALSA)
  add_library(alsa STATIC
    Version.cxx
    Error.cxx
    AllowedFormat.cxx
    ChannelMap.cxx
    HwSetup.cxx
    NonBlock.cxx
    PcmCard.cxx
  )
  target_include_directories(alsa PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(alsa PUBLIC ${ALSA_LIBRARIES} pcm_basic log)
  target_include_directories(alsa SYSTEM PUBLIC ${ALSA_INCLUDE_DIRS})
  mpd_add_compile_flags(alsa)
  add_compile_definitions(ENABLE_ALSA=1)
else()
  add_library(alsa INTERFACE)
endif()

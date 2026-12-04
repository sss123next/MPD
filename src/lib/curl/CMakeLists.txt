if(ENABLE_CURL)
  add_library(curl STATIC
    Delegate.cxx
    Init.cxx
    Global.cxx
    AsyncRequest.cxx
    Setup.cxx
    Adapter.cxx
    Escape.cxx
    Form.cxx
    StringHandler.cxx
  )
  target_include_directories(curl PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(curl PUBLIC event log ${CURL_LIBRARIES})
  target_include_directories(curl SYSTEM PUBLIC ${CURL_INCLUDE_DIRS})
  mpd_add_compile_flags(curl)

  if(IS_WINDOWS)
    target_compile_definitions(curl PUBLIC -DCURL_STATICLIB)
  endif()
  add_compile_definitions(ENABLE_CURL=1)
else()
  add_library(curl INTERFACE)
endif()

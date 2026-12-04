if(ENABLE_CHROMAPRINT)
  add_library(chromaprint STATIC
    DecoderClient.cxx
  )
  target_include_directories(chromaprint PUBLIC ${INC_BASE} ${INC_BUILD})
  target_link_libraries(chromaprint PUBLIC ${CHROMAPRINT_LIBRARIES})
  target_include_directories(chromaprint SYSTEM PUBLIC ${CHROMAPRINT_INCLUDE_DIRS})
  mpd_add_compile_flags(chromaprint)
  add_compile_definitions(ENABLE_CHROMAPRINT=1)
else()
  add_library(chromaprint INTERFACE)
endif()

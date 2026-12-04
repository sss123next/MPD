# ICU / iconv support
set(ICU_SOURCES
  Canonicalize.cxx
  Compare.cxx
  Collate.cxx
  Converter.cxx
)

if(IS_WINDOWS)
  list(APPEND ICU_SOURCES Win32.cxx)
endif()

if(HAVE_ICU)
  list(APPEND ICU_SOURCES
    Init.cxx
    Util.cxx
    FoldCase.cxx
    Normalize.cxx
    Transliterator.cxx
  )
endif()

add_library(icu STATIC ${ICU_SOURCES})
target_include_directories(icu PUBLIC ${INC_BASE} ${INC_BUILD})
if(HAVE_ICU)
  target_link_libraries(icu PUBLIC ${ICU_I18N_LIBRARIES} ${ICU_UC_LIBRARIES})
  target_include_directories(icu SYSTEM PUBLIC ${ICU_I18N_INCLUDE_DIRS} ${ICU_UC_INCLUDE_DIRS})
endif()
if(HAVE_ICONV)
  target_link_libraries(icu PUBLIC ${ICONV_LIBRARIES})
endif()
target_link_libraries(icu PUBLIC fmt::fmt)
mpd_add_compile_flags(icu)

# Generate Features.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.h
)

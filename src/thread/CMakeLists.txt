# Thread library
# On Windows, avoid pthread dependency
if(NOT IS_WINDOWS)
  find_package(Threads REQUIRED)
endif()

include(CheckFunctionExists)
if(NOT IS_WINDOWS)
  check_function_exists(pthread_setname_np HAVE_PTHREAD_SETNAME_NP)
  if(HAVE_PTHREAD_SETNAME_NP)
    add_compile_definitions(HAVE_PTHREAD_SETNAME_NP=1)
  endif()
endif()

add_library(thread STATIC
  Util.cxx
  Thread.cxx
)
target_include_directories(thread PUBLIC ${INC_BASE} ${INC_BUILD})
if(NOT IS_WINDOWS)
  target_link_libraries(thread PUBLIC Threads::Threads)
endif()
target_link_libraries(thread PUBLIC fmt::fmt)
mpd_add_compile_flags(thread)

# System abstractions
# Sources depend on platform
set(SYSTEM_SOURCES EventPipe.cxx)

if(IS_LINUX)
  list(APPEND SYSTEM_SOURCES
    KernelVersion.cxx
    EventFD.cxx
    SignalFD.cxx
    EpollFD.cxx
    PageAllocator.cxx
  )
endif()

if(IS_WINDOWS)
  list(APPEND SYSTEM_SOURCES windows/Clock.cxx)
endif()

add_library(system STATIC ${SYSTEM_SOURCES})
target_include_directories(system PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(system PUBLIC fmt::fmt)
mpd_add_compile_flags(system)

# Winsock on Windows
if(IS_WINDOWS)
  target_link_libraries(system PUBLIC ws2_32)
endif()

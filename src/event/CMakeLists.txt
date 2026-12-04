# Event library
set(EVENT_SOURCES
  SignalMonitor.cxx
  TimerWheel.cxx
  TimerList.cxx
  CoarseTimerEvent.cxx
  FineTimerEvent.cxx
  InjectEvent.cxx
  DeferEvent.cxx
  MaskMonitor.cxx
  SocketEvent.cxx
  BufferedSocket.cxx
  FullyBufferedSocket.cxx
  MultiSocketMonitor.cxx
  ServerSocket.cxx
  Call.cxx
  Thread.cxx
  Loop.cxx
)

# Backend selection
if(IS_WINDOWS)
  list(APPEND EVENT_SOURCES WinSelectBackend.cxx)
elseif(NOT IS_LINUX OR NOT ENABLE_EPOLL)
  list(APPEND EVENT_SOURCES PollBackend.cxx)
endif()

# Inotify
if(ENABLE_INOTIFY_ACTUAL)
  list(APPEND EVENT_SOURCES
    InotifyEvent.cxx
    InotifyManager.cxx
  )
endif()

add_library(event STATIC ${EVENT_SOURCES})
target_include_directories(event PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(event PUBLIC log io uring)
mpd_add_compile_flags(event)

# Generate config.h
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/config.h.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/config.h
)

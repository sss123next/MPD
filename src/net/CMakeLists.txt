# Network library
# Features header generation
set(NET_SOURCES)

if(ENABLE_TCP)
  list(APPEND NET_SOURCES
    BareInetAddress.cxx
    MaskedInetAddress.cxx
    IPv4Address.cxx
    IPv6Address.cxx
    DscpParser.cxx
  )
endif()

if(ENABLE_LOCAL_SOCKET AND NOT IS_WINDOWS)
  list(APPEND NET_SOURCES
    LocalSocketAddress.cxx
    ChmodLocalSocket.cxx
  )
  include(CheckSymbolExists)
  include(CheckFunctionExists)
  check_symbol_exists(struct ucred "sys/socket.h" HAVE_STRUCT_UCRED)
  check_symbol_exists(SO_PEERCRED "sys/socket.h" HAVE_SO_PEERCRED)
  check_function_exists(getpeereid HAVE_GETPEEREID)
  if(HAVE_STRUCT_UCRED AND HAVE_SO_PEERCRED)
    add_compile_definitions(HAVE_STRUCT_UCRED=1)
  endif()
  if(HAVE_GETPEEREID)
    add_compile_definitions(HAVE_GETPEEREID=1)
  endif()
endif()

# Always-compiled sources
list(APPEND NET_SOURCES
  FormatAddress.cxx
  ToString.cxx
  HostParser.cxx
  Resolver.cxx
  AddressInfo.cxx
  StaticSocketAddress.cxx
  AllocatedSocketAddress.cxx
  SocketAddress.cxx
  SocketConfig.cxx
  SocketDescriptor.cxx
  SocketError.cxx
)

add_library(net STATIC ${NET_SOURCES})
target_include_directories(net PUBLIC ${INC_BASE} ${INC_BUILD})
target_link_libraries(net PUBLIC fmt::fmt)
target_link_libraries(net PUBLIC system io)
mpd_add_compile_flags(net)

# Detect UNIX domain socket support
if(NOT WIN32)
  set(HAVE_UN 1)
endif()

# Detect IPv6 support
include(CheckSymbolExists)
if(WIN32)
  check_symbol_exists(AF_INET6 "winsock2.h" HAVE_IPV6)
else()
  check_symbol_exists(AF_INET6 "sys/socket.h" HAVE_IPV6)
endif()

# HAVE_TCP — имя макроса, ENABLE_TCP — имя переменной; Features.hxx читает
# первую (#cmakedefine не умеет смотреть в другую переменную).
set(HAVE_TCP ${ENABLE_TCP})

# Generate Features.hxx
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.hxx.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.hxx
)

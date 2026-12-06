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

# HAVE_UN — meson: have_local_socket = not is_windows and get_option('local_socket').
# Голый NOT WIN32 определял макрос и при -DENABLE_LOCAL_SOCKET=OFF, т.е. признак
# был истинен при выключенной подсистеме (то же имя, что гейтит
# LocalSocketAddress.cxx выше, до этого условия не доходило).
if(NOT IS_WINDOWS AND ENABLE_LOCAL_SOCKET)
  set(HAVE_UN 1)
endif()

# IPv6 — meson вычисляет have_ipv6 только внутри have_tcp:
#   if have_tcp and not get_option('ipv6').disabled() ... else have_ipv6 = false
# Порт вынес проверку на верх, и AF_INET6 находился тоже при -DENABLE_TCP=OFF:
# SocketAddress.cxx гейтит include IPv4Address.hxx через HAVE_TCP, а тело
# UnmapV4() через HAVE_IPV6, поэтому вызов упирался в неполный тип.
# Сброс в "" обязателен и ради кэша: check_symbol_exists пишет HAVE_IPV6 в
# CMakeCache, и после -DENABLE_TCP=OFF в ранее настроенном каталоге там
# осталось бы TRUE.
# Meson при ipv6=enabled и отсутствующем AF_INET6 падает error(); здесь молча
# false, как при его значении по умолчанию auto: option() не различает ON по
# умолчанию и ON, выставленный вручную, а feature — различает.
include(CheckSymbolExists)
if(ENABLE_TCP AND ENABLE_IPV6)
  if(IS_WINDOWS)
    check_symbol_exists(AF_INET6 "winsock2.h" HAVE_IPV6)
  else()
    check_symbol_exists(AF_INET6 "sys/socket.h" HAVE_IPV6)
  endif()
endif()
if(NOT HAVE_IPV6)
  set(HAVE_IPV6 "")
endif()

# meson: if not have_tcp and not have_local_socket: error(...)
if(NOT ENABLE_TCP AND NOT (ENABLE_LOCAL_SOCKET AND NOT IS_WINDOWS))
  message(FATAL_ERROR "Must enable either ENABLE_TCP or ENABLE_LOCAL_SOCKET")
endif()

# HAVE_TCP — имя макроса, ENABLE_TCP — имя переменной; Features.hxx читает
# первую (#cmakedefine не умеет смотреть в другую переменную).
set(HAVE_TCP ${ENABLE_TCP})

# Generate Features.hxx
configure_file(
  ${CMAKE_CURRENT_SOURCE_DIR}/Features.hxx.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/Features.hxx
)

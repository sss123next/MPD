if(ENABLE_PCRE AND PCRE2_FOUND)
  # В meson это была static_library('pcre', 'Error.cxx', 'UniqueRegex.cxx') с
  # declare_dependency(compile_args: '-DPCRE2_CODE_UNIT_WIDTH=0').  В CMake-порте
  # цель стала INTERFACE без исходников, и «найти PCRE2» означало получить
  # пустую цель: UniqueRegex::operator= (зовётся из src/song/Filter.cxx) и
  # Pcre::error_category не компилировались вовсе.  PCRE2_CODE_UNIT_WIDTH при
  # этом обязателен и PUBLIC: pcre2.h сыплет #error без него, а заголовки
  # отсюда включаются потребителями (src/song/StringFilter.hxx).
  add_library(pcre STATIC Error.cxx UniqueRegex.cxx)
  target_link_libraries(pcre PUBLIC ${PCRE2_LIBRARIES} fmt::fmt)
  target_include_directories(pcre SYSTEM PUBLIC ${PCRE2_INCLUDE_DIRS})
  target_compile_definitions(pcre PUBLIC PCRE2_CODE_UNIT_WIDTH=0)
  # HAVE_PCRE определяет корневой CMakeLists.txt в config.h: отсюда
  # add_compile_definitions() до потребителей не доходит — это directory-
  # свойство, а читают его в src/song и src/command.
else()
  add_library(pcre INTERFACE)
endif()

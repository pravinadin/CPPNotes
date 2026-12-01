cmake_minimum_required(VERSION 3.20)
project(cppnotes_labs LANGUAGES CXX)

# Sanitizer selection: asan (ASan + UBSan, the default), tsan, or none.
# ASan and TSan can't be combined, so CI builds this tree twice.
set(SANITIZER "asan" CACHE STRING "asan | tsan | none")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)          # for clangd / clang-tidy
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Threads REQUIRED)
enable_testing()

add_library(lab_flags INTERFACE)
# The labs use assert() as their test harness: keep it active in every build type.
target_compile_options(lab_flags INTERFACE -UNDEBUG)
target_compile_options(lab_flags INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion
                       -Wno-sign-conversion $<$<BOOL:${WERROR}>:-Werror>)
target_link_libraries(lab_flags INTERFACE Threads::Threads)
if(SANITIZER STREQUAL "asan")
  target_compile_options(lab_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer
                         -fno-sanitize-recover=undefined)
  target_link_options(lab_flags INTERFACE -fsanitize=address,undefined)
elseif(SANITIZER STREQUAL "tsan")
  target_compile_options(lab_flags INTERFACE -fsanitize=thread)
  target_link_options(lab_flags INTERFACE -fsanitize=thread)
endif()

function(add_lab name)
  cmake_parse_arguments(L "" "STD" "SOURCES" ${ARGN})
  add_executable(${name} ${L_SOURCES})
  target_link_libraries(${name} PRIVATE lab_flags)
  if(L_STD)
    set_target_properties(${name} PROPERTIES CXX_STANDARD ${L_STD})
  endif()
  add_test(NAME ${name} COMMAND ${name})
endfunction()

# Module 00: deliberately buggy. Built, never registered as a test. Run it by hand.
add_executable(sanitizer_drill 00-toolchain/bugs.cpp)
target_link_libraries(sanitizer_drill PRIVATE lab_flags)
target_compile_options(sanitizer_drill PRIVATE -Wno-error -w)

add_lab(lab01_fundamentals SOURCES 01-fundamentals/lab.cpp)
add_lab(lab02_object_model SOURCES 02-object-model/lab.cpp)
add_lab(lab03_ownership    SOURCES 03-ownership/lab.cpp)
add_lab(lab04_polymorphism SOURCES 04-polymorphism/lab.cpp)
add_lab(lab05_memory_layout SOURCES 05-memory-layout/lab.cpp)
add_lab(lab06_callables    SOURCES 06-callables/lab.cpp)
add_lab(lab07_templates    SOURCES 07-templates/lab.cpp)
add_lab(lab08_stl          SOURCES 08-stl/lab.cpp)
# std::expected needs a C++23 library. Clang 18 + libstdc++ 13 doesn't expose it, so detect it.
include(CheckCXXSourceCompiles)
set(_saved_std ${CMAKE_CXX_STANDARD})
set(CMAKE_CXX_STANDARD 23)   # try_compile honours this; a raw -std flag would be overridden
check_cxx_source_compiles("#include <expected>\nint main(){ std::expected<int,int> e{1}; return *e - 1; }"
                          HAVE_STD_EXPECTED)
set(CMAKE_CXX_STANDARD ${_saved_std})
if(HAVE_STD_EXPECTED)
  add_lab(lab09_errors SOURCES 09-errors/lab.cpp STD 23)
else()
  message(STATUS "lab09_errors skipped: this toolchain has no std::expected (needs GCC 12+ or Clang 19+/libc++ 16+)")
endif()

foreach(ex amdahl jthread_cancellation locks condition_variable latch_barrier_semaphore
           futures atomics message_passing)
  add_lab(conc_${ex} SOURCES 10-concurrency/${ex}.cpp)
endforeach()
# Locked (non-lock-free) atomics need libatomic for the 24-byte example.
target_link_libraries(conc_atomics PRIVATE atomic)

add_library(rib STATIC 11-design/src/rib.cpp)
target_include_directories(rib PUBLIC 11-design/include)
target_link_libraries(rib PRIVATE lab_flags)
add_lab(lab11_design SOURCES 11-design/test_rib.cpp)
target_link_libraries(lab11_design PRIVATE rib)

# Playlist example programs (verbatim from the former MikeShahCpp repo).
# Same sanitizers as the labs, but without the strict warning set or -Werror.
add_library(example_flags INTERFACE)
target_link_libraries(example_flags INTERFACE Threads::Threads)
target_compile_options(example_flags INTERFACE -UNDEBUG)
if(SANITIZER STREQUAL "asan")
  target_compile_options(example_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer
                         -fno-sanitize-recover=undefined)
  target_link_options(example_flags INTERFACE -fsanitize=address,undefined)
elseif(SANITIZER STREQUAL "tsan")
  target_compile_options(example_flags INTERFACE -fsanitize=thread)
  target_link_options(example_flags INTERFACE -fsanitize=thread)
endif()

foreach(ex Vector array stdarray string stdmap stdumap uniq shared weak
           stdthread stdtrylock stdfuture stdasync)
  add_executable(ex_${ex} playlist-examples/${ex}.cpp)
  target_link_libraries(ex_${ex} PRIVATE example_flags)
  if(NOT ex STREQUAL "stdasync")            # stdasync runs ~20 s: build only
    add_test(NAME ex_${ex} COMMAND ex_${ex})
  endif()
endforeach()

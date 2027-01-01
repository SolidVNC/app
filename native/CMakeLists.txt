# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# The shared part of the two apps. docs/architecture.md tells how it works.
cmake_minimum_required(VERSION 3.24)
project(solidvnc-mobile VERSION 0.1.0 LANGUAGES C CXX)

option(SOLIDVNC_APP_TESTS "Build the tests and the test server" ${PROJECT_IS_TOP_LEVEL})
option(SOLIDVNC_APP_BENCH "Build the benchmarks" OFF)
option(SOLIDVNC_WERROR "Stop the build on a compiler warning" OFF)
set(SOLIDVNC_SANITIZE "" CACHE STRING "Sanitizers for all targets, for example address,undefined")

include(cmake/dependencies.cmake)
if(SOLIDVNC_SANITIZE)
  # The client and the core set these options for their own targets.
  add_compile_options(-fsanitize=${SOLIDVNC_SANITIZE} -fno-sanitize-recover=all -g)
  add_link_options(-fsanitize=${SOLIDVNC_SANITIZE})
endif()

# The license notices of the other projects. The apps show them.
file(READ "${CMAKE_BINARY_DIR}/third-party.txt" solidvnc_notices)
configure_file(src/notices.cpp.in notices.cpp @ONLY)

add_library(solidvnc_mobile STATIC
  ${CMAKE_CURRENT_BINARY_DIR}/notices.cpp
  src/app_data.cpp
  src/c_api.cpp
  src/key_input.cpp
  src/touch_control.cpp
  src/viewer.cpp
  src/viewport.cpp)
target_include_directories(solidvnc_mobile PUBLIC include PRIVATE src)
target_link_libraries(solidvnc_mobile PUBLIC solidvnc_viewer)
solidvnc_options(solidvnc_mobile)

if(APPLE)
  # Xcode gets one file that has all of the libraries.
  set(solidvnc_parts solidvnc_mobile solidvnc_viewer solidvnc_rfb solidvnc_rdp_native solidvnc_ica
    solidvnc_record solidvnc_print solidvnc_p2p solidvnc_video solidvnc_files solidvnc_sso solidvnc_tls solidvnc_base solidvnc_mbedtls solidvnc_zlib
    solidvnc_zstd solidvnc_opus)
  list(TRANSFORM solidvnc_parts REPLACE "(.+)" "$<TARGET_FILE:\\1>" OUTPUT_VARIABLE solidvnc_files)
  add_custom_target(solidvnc_mobile_all
    COMMAND libtool -static -no_warning_for_no_symbols -o ${CMAKE_BINARY_DIR}/libSolidVNCMobile.a ${solidvnc_files}
    DEPENDS ${solidvnc_parts})
endif()

if(SOLIDVNC_APP_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
if(SOLIDVNC_APP_BENCH)
  add_executable(bench_touch bench/bench_touch.cpp)
  target_include_directories(bench_touch PRIVATE src)
  target_link_libraries(bench_touch PRIVATE solidvnc_mobile)
  solidvnc_options(bench_touch)
endif()

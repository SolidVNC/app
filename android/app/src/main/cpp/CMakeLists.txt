# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
cmake_minimum_required(VERSION 3.24)
project(solidvnc-android LANGUAGES C CXX)

# Gradle builds for each processor at the same time, thus each one needs its own directory.
if(DEFINED ENV{FETCHCONTENT_BASE_DIR})
  set(FETCHCONTENT_BASE_DIR "$ENV{FETCHCONTENT_BASE_DIR}/${ANDROID_ABI}-${CMAKE_BUILD_TYPE}")
endif()
add_subdirectory(../../../../../native native EXCLUDE_FROM_ALL)

add_library(solidvnc_jni SHARED jni.cpp picture_renderer.cpp)
target_link_libraries(solidvnc_jni PRIVATE solidvnc_mobile GLESv3 log)
solidvnc_options(solidvnc_jni)
# Android 15 and later can have memory pages of 16 KB.
target_link_options(solidvnc_jni PRIVATE -Wl,-z,max-page-size=16384 -Wl,--exclude-libs,ALL -Wl,--gc-sections)

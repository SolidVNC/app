# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
#
# Each dependency has a fixed commit, thus all builds use the same source.
# docs/dependencies.md gives the licenses.
if(DEFINED ENV{FETCHCONTENT_BASE_DIR} AND NOT DEFINED FETCHCONTENT_BASE_DIR)
  # CI keeps this directory for the next run.
  set(FETCHCONTENT_BASE_DIR "$ENV{FETCHCONTENT_BASE_DIR}" CACHE PATH "The dependencies")
endif()
include(FetchContent)

# The viewer library of the desktop client. It gets the core itself. To use a
# local copy, set FETCHCONTENT_SOURCE_DIR_SOLIDVNC_CLIENT.
FetchContent_Declare(solidvnc_client
  GIT_REPOSITORY https://github.com/SolidVNC/client.git
  GIT_TAG 2d4e474349fce94ae30972da63365e31504d87b0
  EXCLUDE_FROM_ALL)

# Get the client without its programs and tests. The variables of a function
# have no effect on the options of this project.
function(solidvnc_get_client)
  foreach(option GUI TESTS BENCH RDP)
    set(SOLIDVNC_${option} OFF)
  endforeach()
  FetchContent_MakeAvailable(solidvnc_client)
endfunction()
solidvnc_get_client()

if(SOLIDVNC_APP_TESTS)
  FetchContent_Declare(doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG 2d0a9359a60c51affe2a9bebb1be1dca47868151 # v2.5.3
    SOURCE_SUBDIR solidvnc-not-used
    EXCLUDE_FROM_ALL)
  FetchContent_MakeAvailable(doctest)
  add_library(solidvnc_doctest INTERFACE)
  target_include_directories(solidvnc_doctest SYSTEM INTERFACE ${doctest_SOURCE_DIR})
endif()

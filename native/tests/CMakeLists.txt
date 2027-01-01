# SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
add_library(solidvnc_mobile_test_support STATIC support/test_desktop.cpp)
target_include_directories(solidvnc_mobile_test_support PUBLIC support)
target_link_libraries(solidvnc_mobile_test_support PUBLIC solidvnc::rfb)
solidvnc_options(solidvnc_mobile_test_support)

# The server for the tests of the two apps.
add_executable(test_server support/test_server.cpp)
target_link_libraries(test_server PRIVATE solidvnc_mobile_test_support)
solidvnc_options(test_server)

add_executable(test_mobile main.cpp test_app_data.cpp test_c_api.cpp test_key_input.cpp test_touch_control.cpp
  test_viewport.cpp)
target_include_directories(test_mobile PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(test_mobile PRIVATE solidvnc_mobile solidvnc_mobile_test_support solidvnc_doctest)
solidvnc_options(test_mobile)
add_test(NAME mobile COMMAND test_mobile)

# An example viewer for tests/tigervnc.sh.
add_executable(c_viewer support/c_viewer.c)
target_link_libraries(c_viewer PRIVATE solidvnc_mobile)

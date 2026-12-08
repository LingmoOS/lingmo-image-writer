# SPDX-FileCopyrightText: 2026 LingmoOS Contributors
# SPDX-License-Identifier: GPL-3.0-or-later

add_executable(lingmo-image-writer-capture capture.cpp)
target_include_directories(lingmo-image-writer-capture PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(lingmo-image-writer-capture PRIVATE writer-ui Lingmo::SDK Lingmo::Files)

add_test(NAME image-writer-preview
         COMMAND lingmo-image-writer-capture ${CMAKE_CURRENT_BINARY_DIR}/preview)

add_executable(image-writer-device-test devicewriter_test.cpp)
target_link_libraries(image-writer-device-test PRIVATE writer-core)

add_test(NAME image-writer-device COMMAND image-writer-device-test)

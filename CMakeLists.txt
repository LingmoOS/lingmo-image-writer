# SPDX-FileCopyrightText: 2026 LingmoOS Contributors
# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.16)

project(lingmo-image-writer VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(LingmoSDK REQUIRED)
find_package(LingmoFiles REQUIRED)

add_library(writer-core STATIC
    src/devicewriter.cpp
)
target_include_directories(writer-core PUBLIC src)
target_link_libraries(writer-core PUBLIC Lingmo::SDKBase Lingmo::Files)

add_library(writer-ui STATIC
    src/writerwindow.cpp
    src/globalmenu.cpp
)
target_include_directories(writer-ui PUBLIC src)
target_link_libraries(writer-ui PUBLIC writer-core Lingmo::SDK Lingmo::Files)

add_executable(${PROJECT_NAME} src/main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE IMAGE_WRITER_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE writer-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

lingmo_add_translations(lingmo-image-writer SOURCES src DESKTOP_FILES lingmo-image-writer.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/lingmo-image-writer.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

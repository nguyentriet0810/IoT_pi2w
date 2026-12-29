# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.16)
project(libbox1 LANGUAGES CXX)
include(GNUInstallDirs)
find_package(nlohmann_json 3.10 REQUIRED)

add_library(box1 SHARED
    src/core.cpp
    src/config.cpp
    src/hal/device.cpp
    src/hal/gpio.cpp
    src/hal/hardware.cpp
    src/ipc.cpp
    src/logging.cpp
    src/runtime.cpp
)
set_target_properties(box1 PROPERTIES SOVERSION 1 CXX_EXTENSIONS OFF)
target_compile_features(box1 PUBLIC cxx_std_17)
target_include_directories(box1 PUBLIC include PRIVATE src)
target_link_libraries(box1 PUBLIC nlohmann_json::nlohmann_json)

# Only standalone builds (Yocto) install the library and SDK headers.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    install(TARGETS box1 LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
endif()

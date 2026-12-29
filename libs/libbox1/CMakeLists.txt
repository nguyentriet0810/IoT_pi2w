# SPDX-License-Identifier: MIT
add_library(box1 SHARED src/device.cpp src/runtime.cpp src/hardware.cpp src/gpio.cpp)
set_target_properties(box1 PROPERTIES SOVERSION 1)
target_include_directories(box1 PUBLIC include/box1)
target_link_libraries(box1 PUBLIC nlohmann_json::nlohmann_json)
target_precompile_headers(box1 PRIVATE <box1.hpp>)

# SPDX-License-Identifier: MIT
foreach(role status network modem collector rfid qr display input storage mqtt auth controller)
    add_executable(box1-${role} box1-${role}/src/main.cpp)
    target_link_libraries(box1-${role} PRIVATE box1)
    configure_file("../configs/defaults/${role}.json" "${CMAKE_BINARY_DIR}/etc/box1/${role}.json" COPYONLY)
endforeach()

find_package(SQLite3 REQUIRED)
find_path(MOSQUITTO_INCLUDE mosquitto.h REQUIRED)
find_library(MOSQUITTO_LIB mosquitto REQUIRED)
target_include_directories(box1-mqtt PRIVATE ${MOSQUITTO_INCLUDE})
target_link_libraries(box1-mqtt PRIVATE ${MOSQUITTO_LIB})
target_link_libraries(box1-storage PRIVATE SQLite::SQLite3)
# Enable directory-backed storage only in native host test binaries.
if(BUILD_TESTING)
    target_compile_definitions(box1-storage PRIVATE BOX1_HOST_TEST)
endif()

find_package(OpenSSL REQUIRED COMPONENTS Crypto)
target_link_libraries(box1-auth PRIVATE OpenSSL::Crypto)

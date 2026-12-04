cmake_minimum_required(VERSION 3.16)

project(BlackSharpNativeHardwareLinux LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR
        "The native backend requires Linux. "
        "Configure UnitTests/Native to build the portable native tests on other systems.")
endif()

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../Versions/LINUX_NATIVE.VERSION" BLACKSHARP_LINUX_NATIVE_VERSION)
string(STRIP "${BLACKSHARP_LINUX_NATIVE_VERSION}" BLACKSHARP_LINUX_NATIVE_VERSION)

if(NOT BLACKSHARP_LINUX_NATIVE_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
    message(FATAL_ERROR "Invalid Linux-native version: ${BLACKSHARP_LINUX_NATIVE_VERSION}")
endif()

set(BLACKSHARP_LINUX_NATIVE_VERSION_MAJOR "${CMAKE_MATCH_1}")
set(BLACKSHARP_LINUX_NATIVE_VERSION_MINOR "${CMAKE_MATCH_2}")
set(BLACKSHARP_LINUX_NATIVE_VERSION_PATCH "${CMAKE_MATCH_3}")

include(CTest)

find_package(Threads REQUIRED)
include(CheckIncludeFileCXX)

check_include_file_cxx("linux/i2c-dev.h" BLACKSHARP_HAS_LINUX_I2C_DEV_H)

if(NOT BLACKSHARP_HAS_LINUX_I2C_DEV_H)
    message(FATAL_ERROR
        "The Linux I2C development header linux/i2c-dev.h is missing. "
        "On Ubuntu, install it with: sudo apt install linux-libc-dev")
endif()

add_library(BlackSharp.NativeHardware SHARED
    src/BlackSharpNativeHardware.cpp)

target_compile_features(BlackSharp.NativeHardware PRIVATE cxx_std_17)
target_compile_definitions(BlackSharp.NativeHardware PRIVATE
    _GNU_SOURCE
    BLACKSHARP_LINUX_NATIVE_VERSION_MAJOR=${BLACKSHARP_LINUX_NATIVE_VERSION_MAJOR}
    BLACKSHARP_LINUX_NATIVE_VERSION_MINOR=${BLACKSHARP_LINUX_NATIVE_VERSION_MINOR}
    BLACKSHARP_LINUX_NATIVE_VERSION_PATCH=${BLACKSHARP_LINUX_NATIVE_VERSION_PATCH})
target_include_directories(BlackSharp.NativeHardware PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../Shared/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../BlackSharp.Kernel.Linux/include)
target_compile_options(BlackSharp.NativeHardware PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -fvisibility=hidden)
target_link_options(BlackSharp.NativeHardware PRIVATE
    -static-libgcc
    -static-libstdc++)
target_link_libraries(BlackSharp.NativeHardware PRIVATE Threads::Threads)

if(BUILD_TESTING)
    add_subdirectory(
        "${CMAKE_CURRENT_SOURCE_DIR}/../UnitTests/Native"
        "${CMAKE_CURRENT_BINARY_DIR}/unit-tests")
endif()

set_target_properties(BlackSharp.NativeHardware PROPERTIES
    VERSION "${BLACKSHARP_LINUX_NATIVE_VERSION}"
    SOVERSION "${BLACKSHARP_LINUX_NATIVE_VERSION_MAJOR}"
    OUTPUT_NAME "BlackSharp.NativeHardware"
    PREFIX "lib")

install(TARGETS BlackSharp.NativeHardware
    LIBRARY DESTINATION lib)

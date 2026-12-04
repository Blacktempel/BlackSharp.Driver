cmake_minimum_required(VERSION 3.16)

project(BlackSharpDriverNativeTests LANGUAGES C CXX)

include(CTest)

if(NOT BUILD_TESTING)
    return()
endif()

find_package(Threads REQUIRED)

get_filename_component(BLACKSHARP_REPOSITORY_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(BLACKSHARP_SHARED_TEST_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../Shared/Native")
set(BLACKSHARP_LINUX_TEST_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/../Linux")
set(BLACKSHARP_TEST_INFRASTRUCTURE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/TestInfrastructure")

# Apply the common compiler settings, include paths and CTest registration to each native test executable.
function(add_blacksharp_native_test target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE c_std_11 cxx_std_17)
    target_include_directories(${target} PRIVATE
        "${BLACKSHARP_REPOSITORY_DIRECTORY}"
        "${BLACKSHARP_REPOSITORY_DIRECTORY}/Shared"
        "${BLACKSHARP_REPOSITORY_DIRECTORY}/Shared/include"
        "${BLACKSHARP_REPOSITORY_DIRECTORY}/BlackSharp.Kernel.Linux/include")
    target_link_libraries(${target} PRIVATE Threads::Threads)

    if(MSVC)
        target_include_directories(${target} PRIVATE
            "${BLACKSHARP_TEST_INFRASTRUCTURE_DIRECTORY}/Windows"
            "${BLACKSHARP_TEST_INFRASTRUCTURE_DIRECTORY}/KernelShim")
        target_compile_options(${target} PRIVATE /W4 /WX)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME ${target} COMMAND ${target})
endfunction()

add_blacksharp_native_test(BlackSharp.NativeHardware.PolicyTests
    NativePolicyTests.cpp
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/EmbeddedController/EcCommandPolicyTests.cpp"
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/EmbeddedController/LenovoLegionEcTests.cpp"
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/EmbeddedController/LenovoLegionEcKernelTests.c"
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/IPMI/IPMIProtocolTests.cpp"
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/SuperIO/Ite8883BridgeTests.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/../HAWK/Native/FirmwareTests.cpp"
    "${BLACKSHARP_LINUX_TEST_DIRECTORY}/Native/BackendContextTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.AmdSmuCommandPolicyTests
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/CPU/AmdSmuCommandPolicyTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.NvidiaMemoryTemperatureTests
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/GPU/NvidiaGpuMemoryTemperatureTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.AmdMemoryTemperatureTests
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/GPU/AmdGpuMemoryTemperatureTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.AmdCedarGpuTelemetryTests
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/GPU/AmdCedarGpuTelemetryTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.AmdLegacyCpuTests
    "${BLACKSHARP_LINUX_TEST_DIRECTORY}/Native/AmdLegacyCpuTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.AmdSmnTransportTests
    "${BLACKSHARP_LINUX_TEST_DIRECTORY}/Native/AmdSmnTransportTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.SkylakeImcTransportTests
    "${BLACKSHARP_LINUX_TEST_DIRECTORY}/Native/SkylakeImcTransportTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.DellSmiTransportTests
    "${BLACKSHARP_LINUX_TEST_DIRECTORY}/Native/DellSmiTransportTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.DellSmiPolicyTests
    "${BLACKSHARP_SHARED_TEST_DIRECTORY}/EmbeddedController/DellSmiPolicyTests.cpp")

add_blacksharp_native_test(BlackSharp.NativeHardware.SuperIoConfigurationTests
    "${BLACKSHARP_LINUX_TEST_DIRECTORY}/Kernel/SuperIoConfigurationTests.cpp")
target_include_directories(BlackSharp.NativeHardware.SuperIoConfigurationTests BEFORE PRIVATE
    "${BLACKSHARP_TEST_INFRASTRUCTURE_DIRECTORY}/KernelShim")

add_blacksharp_native_test(BlackSharp.NativeHardware.GigabyteIteSessionTests
    "${BLACKSHARP_LINUX_TEST_DIRECTORY}/Kernel/GigabyteIteSessionTests.cpp")
target_include_directories(BlackSharp.NativeHardware.GigabyteIteSessionTests BEFORE PRIVATE
    "${BLACKSHARP_TEST_INFRASTRUCTURE_DIRECTORY}/KernelShim")

# The Linux library integration suite needs the production target from the parent build.
if(TARGET BlackSharp.NativeHardware)
    add_blacksharp_native_test(BlackSharp.NativeHardware.SmokeTests
        "${BLACKSHARP_LINUX_TEST_DIRECTORY}/Native/BackendSmokeTests.cpp")
    target_link_libraries(BlackSharp.NativeHardware.SmokeTests PRIVATE BlackSharp.NativeHardware)
endif()

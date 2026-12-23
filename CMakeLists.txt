# SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
# (c) 2026 norxs Technology LLC. All rights reserved.
cmake_minimum_required(VERSION 3.20)
project(automotive-idps-agent
        VERSION 2.1.1
        DESCRIPTION "SOME/IP intrusion detection and prevention for a zonal gateway"
        LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(IDPS_ENABLE_SANITIZERS "AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(IDPS_ENABLE_COVERAGE   "Instrumentation for gcov" OFF)
option(IDPS_ENABLE_BENCHMARK  "Build the latency benchmark" OFF)
option(IDPS_ENABLE_FUZZING    "Build the libFuzzer target (Clang only)" OFF)

add_compile_options(
    -Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wsign-conversion
    -Wold-style-cast -Wcast-qual -Wformat=2 -Wnon-virtual-dtor)

if(IDPS_ENABLE_SANITIZERS)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()
if(IDPS_ENABLE_COVERAGE)
    add_compile_options(--coverage -O0)
    add_link_options(--coverage)
endif()

# Decoder, rules and records: no function of the operating system.
add_library(idps_core STATIC
    src/ActionEngine.cpp
    src/E2eProfile4.cpp
    src/EthernetDecoder.cpp
    src/FrameInspector.cpp
    src/RuleEngine.cpp
    src/SomeIpDissector.cpp)
target_include_directories(idps_core PUBLIC include)
if(IDPS_ENABLE_FUZZING)
    target_compile_options(idps_core PUBLIC -fsanitize=fuzzer-no-link)
endif()

# Linux: receive ring, transmission, main loop.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_library(idps_agent STATIC
        src/FrameTransmitter.cpp
        src/IdpsAgent.cpp
        src/InterfaceIndex.cpp
        src/PacketCapture.cpp
        src/RxRing.cpp)
    target_link_libraries(idps_agent PUBLIC idps_core)

    add_executable(automotive-idps-agent src/main.cpp)
    target_link_libraries(automotive-idps-agent PRIVATE idps_agent)
    # The process reads data of the network: position independent, full RELRO, checked libc calls.
    set_target_properties(automotive-idps-agent PROPERTIES POSITION_INDEPENDENT_CODE ON)
    target_compile_options(idps_core PRIVATE -fPIE -fstack-protector-strong)
    target_compile_options(idps_agent PRIVATE -fPIE -fstack-protector-strong)
    target_link_options(automotive-idps-agent PRIVATE -pie -Wl,-z,relro,-z,now)

    include(GNUInstallDirs)
    install(TARGETS automotive-idps-agent RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES deploy/automotive-idps-agent.service DESTINATION lib/systemd/system)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(GTest REQUIRED)
    include(GoogleTest)
    add_executable(idps_tests
        tests/action_engine_test.cpp
        tests/e2e_profile4_test.cpp
        tests/ethernet_decoder_test.cpp
        tests/frame_inspector_test.cpp
        tests/rule_engine_test.cpp
        tests/rx_ring_test.cpp
        tests/someip_dissector_test.cpp)
    target_link_libraries(idps_tests PRIVATE idps_agent GTest::gtest GTest::gtest_main)
    set_target_properties(idps_tests PROPERTIES CXX_STANDARD 17) # For recent versions of GoogleTest
    gtest_discover_tests(idps_tests)
endif()

if(IDPS_ENABLE_BENCHMARK)
    add_executable(idps_benchmark tests/benchmark.cpp)
    target_link_libraries(idps_benchmark PRIVATE idps_core)
endif()

if(IDPS_ENABLE_FUZZING)
    add_executable(fuzz_inspector tests/fuzz_inspector.cpp)
    target_link_libraries(fuzz_inspector PRIVATE idps_core -fsanitize=fuzzer)
endif()

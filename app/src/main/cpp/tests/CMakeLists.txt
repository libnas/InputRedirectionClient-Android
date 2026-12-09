cmake_minimum_required(VERSION 3.15)
project(transmitter_unit_tests C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use an installed CppUTest or pass its installation prefix with CMAKE_PREFIX_PATH.
find_path(CPPUTEST_INCLUDE_DIR NAMES CppUTest/TestHarness.h)
find_library(CPPUTEST_LIBRARY NAMES CppUTest)

if(NOT CPPUTEST_INCLUDE_DIR OR NOT CPPUTEST_LIBRARY)
    message(FATAL_ERROR
        "CppUTest not found. Install libcpputest-dev (Linux) or cpputest (Homebrew), "
        "or set -DCMAKE_PREFIX_PATH to its installation prefix.")
endif()

add_executable(transmitter_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../Transmitter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../LocalRoute.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../cJSON.c
    main.cpp
    TestTransmitterSetters.cpp
    TestTransmitterConfig.cpp
    TestTransmitterKeyMapping.cpp
    TestTransmitterFrame.cpp
    TestTransmitterIO.cpp
    TestTransmitterFunctional.cpp
    TestUnifiedDpad.cpp
    TestTransmitterRangePercent.cpp
    TestTransmitterInputOptions.cpp
    TestTransmitterSendTiming.cpp
    TestStickSwap.cpp
    TestLocalTraffic.cpp
    TestLocalRoute.cpp
    TestHomeRemoved.cpp
)

target_include_directories(transmitter_tests BEFORE PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CPPUTEST_INCLUDE_DIR})
target_compile_definitions(transmitter_tests PRIVATE UNIT_TESTING)
target_link_libraries(transmitter_tests ${CPPUTEST_LIBRARY} m)

enable_testing()
add_test(NAME transmitter_tests COMMAND transmitter_tests)

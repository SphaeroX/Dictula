# Host-Tests für den portablen Firmware-Kern (dictula_core).
# Aufruf: cmake -S tests/firmware -B tests/firmware/build -G Ninja && cmake --build tests/firmware/build && ctest --test-dir tests/firmware/build --output-on-failure
cmake_minimum_required(VERSION 3.20)
project(dictula_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CORE_DIR ${CMAKE_CURRENT_LIST_DIR}/../../firmware/components/dictula_core)
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${CORE_DIR}/src/*.c)

add_library(unity STATIC third_party/unity/unity.c)
target_include_directories(unity PUBLIC third_party/unity)
target_compile_definitions(unity PUBLIC UNITY_INCLUDE_DOUBLE UNITY_SUPPORT_64)

add_library(dictula_core STATIC ${CORE_SOURCES})
target_include_directories(dictula_core PUBLIC ${CORE_DIR}/include)
target_compile_options(dictula_core PRIVATE -Wall -Wextra -Werror -Wconversion -Wno-sign-conversion)

file(GLOB SUPPORT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/support/*.c)
add_library(test_support STATIC ${SUPPORT_SOURCES})
target_include_directories(test_support PUBLIC ${CMAKE_CURRENT_LIST_DIR}/support)
target_link_libraries(test_support PUBLIC dictula_core)

enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/test_*.c)
foreach(src ${TEST_SOURCES})
    get_filename_component(name ${src} NAME_WE)
    add_executable(${name} ${src})
    target_link_libraries(${name} PRIVATE test_support dictula_core unity)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_LIST_DIR}/support ${CMAKE_CURRENT_LIST_DIR}/../vectors)
    target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR})
endforeach()

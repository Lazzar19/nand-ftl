cmake_minimum_required(VERSION 3.20)

project(nand-ftl LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(ftl_warnings -Wall -Wextra -Wpedantic -Werror)
set(ftl_sanitize -fsanitize=address,undefined)

function(ftl_target name)
    target_compile_options(${name} PRIVATE ${ftl_warnings})
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_options(${name} PRIVATE ${ftl_sanitize} -fno-omit-frame-pointer)
        target_link_options(${name} PRIVATE ${ftl_sanitize})
    endif()
endfunction()

add_library(ftl src/nand.cpp src/ftl.cpp src/workload.cpp src/report.cpp)
target_include_directories(ftl PUBLIC include)
ftl_target(ftl)

add_executable(ftl-tests tests/main.cpp tests/test_nand.cpp tests/test_ftl.cpp
               tests/test_policies.cpp)
target_link_libraries(ftl-tests PRIVATE ftl)
ftl_target(ftl-tests)

add_executable(ftl-sim src/main.cpp)
target_link_libraries(ftl-sim PRIVATE ftl)
ftl_target(ftl-sim)

enable_testing()
add_test(NAME ftl COMMAND ftl-tests)

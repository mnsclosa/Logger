cmake_minimum_required(VERSION 3.20)

project(Logger LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(LoggerCore
    Logger.cpp
    LoggerFileControl.cpp
)

target_include_directories(LoggerCore
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

if(MSVC)
    target_compile_options(LoggerCore PRIVATE /W4 /permissive-)
else()
    target_compile_options(LoggerCore PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(LoggerDemo
    main.cpp
)

target_link_libraries(LoggerDemo PRIVATE LoggerCore)

include(CTest)

if(BUILD_TESTING)
    add_executable(LoggerTests
        tests/logger_tests.cpp
    )

    target_link_libraries(LoggerTests PRIVATE LoggerCore)

    if(MSVC)
        target_compile_options(LoggerTests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(LoggerTests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME LoggerTests COMMAND LoggerTests)
endif()

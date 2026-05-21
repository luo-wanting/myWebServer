cmake_minimum_required(VERSION 3.10)

project(myWebServer
    VERSION 1.0.0
    DESCRIPTION "A lightweight C++ HTTP server based on epoll and thread pool"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Generate compile_commands.json for IDEs and clangd.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_executable(myWebServer
    main.cpp
    http/http_conn.cpp
    log/log.cpp
)

add_custom_command(TARGET myWebServer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/root
            $<TARGET_FILE_DIR:myWebServer>/root
    COMMENT "Copy static resources to build output directory"
)

target_include_directories(myWebServer
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/http
        ${CMAKE_CURRENT_SOURCE_DIR}/log
        ${CMAKE_CURRENT_SOURCE_DIR}/thread
        ${CMAKE_CURRENT_SOURCE_DIR}/timer
)

find_package(Threads REQUIRED)
target_link_libraries(myWebServer PRIVATE Threads::Threads)

target_compile_options(myWebServer
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

option(ENABLE_ACCESS_LOG "Enable high-frequency per-request access logs" OFF)
if(ENABLE_ACCESS_LOG)
    target_compile_definitions(myWebServer PRIVATE ENABLE_ACCESS_LOG)
endif()

# The project uses Linux-specific APIs such as epoll, mmap, writev and socket APIs.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(WARNING "myWebServer is designed for Linux. Building on ${CMAKE_SYSTEM_NAME} may fail.")
endif()

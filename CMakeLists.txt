cmake_minimum_required(VERSION 3.10)
project(markdown_server LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add local cmark
add_subdirectory(3rdparty/cmark)

add_executable(markdown_server main.cpp)

# Link cmark and add its include directories
target_link_libraries(markdown_server PRIVATE cmark)
target_include_directories(markdown_server PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/cmark/src
    ${CMAKE_CURRENT_BINARY_DIR}/3rdparty/cmark/src
)

if (WIN32)
    target_link_libraries(markdown_server PRIVATE ws2_32)
endif()
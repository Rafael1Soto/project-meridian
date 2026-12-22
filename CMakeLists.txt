cmake_minimum_required(VERSION 3.20)
project(ProjectMeridian LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)
find_package(PNG REQUIRED)
find_package(Threads REQUIRED)

add_executable(meridian
    src/main.cpp
)

target_include_directories(meridian PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${SDL2_INCLUDE_DIRS}
    ${PNG_INCLUDE_DIRS}
)

target_link_libraries(meridian PRIVATE
    ${SDL2_LIBRARIES}
    OpenGL::GL
    ${PNG_LIBRARIES}
    Threads::Threads
    dl
)

target_compile_options(meridian PRIVATE
    -O3
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-missing-field-initializers
)

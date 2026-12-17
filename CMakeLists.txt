cmake_minimum_required(VERSION 3.25)

project(QuasiLab
    VERSION 0.1.0
    DESCRIPTION "Graph Isomorphism and Algebra Laboratory"
    LANGUAGES CXX
)

# Default to Release build type
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the build type (Release, Debug, RelWithDebInfo)" FORCE)
endif()

# C++20 configuration
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Generate compile_commands.json automatically for VS Code / clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Qt automated moc/uic/rcc
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Widgets
)

# -----------------------------------------------------------------------------
# Automatic Source Discovery
# CONFIGURE_DEPENDS ensures Ninja reconfigures automatically whenever files
# are added, removed, or renamed inside src/ or include/.
# -----------------------------------------------------------------------------
file(GLOB_RECURSE QUASILAB_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
)

# Main executable
add_executable(quasilab
    main.cpp
    ${QUASILAB_SOURCES}
)

# Include paths
target_include_directories(quasilab PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Compiler flags for GCC on Fedora
target_compile_options(quasilab PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wnon-virtual-dtor
    -Wconversion
)

target_link_libraries(quasilab PRIVATE
    Qt6::Widgets
)
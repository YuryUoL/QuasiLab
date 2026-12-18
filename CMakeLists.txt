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

# Permutalib source directory
set(PERMUTALIB_SRC_DIR "/home/yury/Projects/CPPProj/PermutalibTest/permutalib/src"
    CACHE PATH "Path to Permutalib source/header directory")

if(NOT EXISTS "${PERMUTALIB_SRC_DIR}")
    message(FATAL_ERROR "PERMUTALIB_SRC_DIR does not exist: ${PERMUTALIB_SRC_DIR}")
endif()

get_filename_component(PERMUTALIB_ROOT_DIR "${PERMUTALIB_SRC_DIR}" DIRECTORY)

# Optional compiled Permutalib library if built in-tree
find_library(PERMUTALIB_LIBRARY
    NAMES permutalib libpermutalib
    PATHS
        "${PERMUTALIB_ROOT_DIR}/build"
        "${PERMUTALIB_ROOT_DIR}/lib"
        "${PERMUTALIB_SRC_DIR}"
)

find_package(Qt6 REQUIRED COMPONENTS
    Widgets
)

find_package(Boost REQUIRED COMPONENTS
    serialization
)

find_library(GMP_LIBRARY NAMES gmp)
find_library(GMPXX_LIBRARY NAMES gmpxx)

if(NOT GMP_LIBRARY OR NOT GMPXX_LIBRARY)
    message(FATAL_ERROR "Could not find both libgmp and libgmpxx. Ensure gmp-devel is installed.")
endif()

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
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_include_directories(quasilab SYSTEM PRIVATE
    "${PERMUTALIB_SRC_DIR}"
)

# Compiler flags for GCC on Fedora
target_compile_options(quasilab PRIVATE
    "$<$<COMPILE_LANGUAGE:CXX>:-Wall>"
    "$<$<COMPILE_LANGUAGE:CXX>:-Wextra>"
    "$<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>"
    "$<$<COMPILE_LANGUAGE:CXX>:-Wshadow>"
    "$<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>"
    "$<$<COMPILE_LANGUAGE:CXX>:-Wconversion>"
)

target_link_libraries(quasilab PRIVATE
    Qt6::Widgets
    Boost::serialization
    ${GMPXX_LIBRARY}
    ${GMP_LIBRARY}
)

if(PERMUTALIB_LIBRARY)
    target_link_libraries(quasilab PRIVATE "${PERMUTALIB_LIBRARY}")
endif()

# -----------------------------------------------------------------------------
# Automated mathematical / domain tests (no Qt widgets needed)
# -----------------------------------------------------------------------------
option(QUASILAB_BUILD_TESTS "Build automated QuasiLab tests" ON)

if(QUASILAB_BUILD_TESTS)
    enable_testing()

    add_executable(quasilab_tests
        tests/test_groups.cpp
        src/graph/Graph.cpp
        src/graph/Generators.cpp
        src/groups/GraphAutomorphism.cpp
        src/groups/GroupSession.cpp
        src/groups/Permutation.cpp
        src/groups/PermutationGroup.cpp
    )

    target_include_directories(quasilab_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
    )

    target_include_directories(quasilab_tests SYSTEM PRIVATE
        "${PERMUTALIB_SRC_DIR}"
    )

    target_compile_options(quasilab_tests PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:-Wall>"
        "$<$<COMPILE_LANGUAGE:CXX>:-Wextra>"
        "$<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>"
        "$<$<COMPILE_LANGUAGE:CXX>:-Wshadow>"
        "$<$<COMPILE_LANGUAGE:CXX>:-Wnon-virtual-dtor>"
        "$<$<COMPILE_LANGUAGE:CXX>:-Wconversion>"
    )

    target_link_libraries(quasilab_tests PRIVATE
        ${GMPXX_LIBRARY}
        ${GMP_LIBRARY}
    )

    if(PERMUTALIB_LIBRARY)
        target_link_libraries(quasilab_tests PRIVATE "${PERMUTALIB_LIBRARY}")
    endif()

    add_test(NAME quasilab_mathematical_tests COMMAND quasilab_tests)
endif()
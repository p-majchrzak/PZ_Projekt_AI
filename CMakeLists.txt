
cmake_minimum_required(VERSION 3.16)

project(PZ_Projekt_AI
    VERSION 1.0.0
    LANGUAGES CXX
)

# Configure the C++ standard.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Set Release as the default build type.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Find the standard threading library.
set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

# Create the executable target.
add_executable(PiCalculator
    src/main.cpp
)

# Link the threading library.
target_link_libraries(PiCalculator PRIVATE Threads::Threads)

# Configure compiler optimization and warnings.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(PiCalculator PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        $<$<CONFIG:Release>:-O3>
        -fno-fast-math
    )
endif()

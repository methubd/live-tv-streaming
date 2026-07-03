cmake_minimum_required(VERSION 3.10)
project(LiveStreamServer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set Windows-specific flags
if(WIN32)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -DWIN32_LEAN_AND_MEAN")
endif()

# Find required packages
find_package(nlohmann_json CONFIG REQUIRED)

# Set source files
set(SOURCES
    src/main_windows.cpp
)

# Create executable
add_executable(live-stream-server ${SOURCES})

# Link libraries
target_link_libraries(live-stream-server
    nlohmann_json::nlohmann_json
    ws2_32
)

# Include directories
target_include_directories(live-stream-server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Set C++ flags
target_compile_options(live-stream-server PRIVATE /W4 /O2)
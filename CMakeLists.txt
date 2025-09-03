# web_video_streamer CMake Module
# This creates a reusable video streaming module for OpenCV projects

cmake_minimum_required(VERSION 3.10)
project(web_video_streamer)

# Create an interface library (header-only module)
add_library(web_video_streamer INTERFACE)

# Specify include directories
# BUILD_INTERFACE: Path used when building from source
# INSTALL_INTERFACE: Path used when installed as a package
target_include_directories(web_video_streamer INTERFACE 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# Required C++ standard
target_compile_features(web_video_streamer INTERFACE cxx_std_17)

# Find required packages
find_package(OpenCV REQUIRED)
find_package(Threads REQUIRED)

# Link required libraries
target_link_libraries(web_video_streamer INTERFACE
    ${OpenCV_LIBS}
    Threads::Threads
    stdc++fs  # For filesystem support
)

# Export the assets directory path as a compile definition
# This allows VideoStreamer to find web assets at runtime
target_compile_definitions(web_video_streamer INTERFACE
    WEB_VIDEO_STREAMER_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)

# Optional: Create an alias for the target
add_library(WebVideoStreamer::WebVideoStreamer ALIAS web_video_streamer)

# Print configuration info
message(STATUS "web_video_streamer module configured")
message(STATUS "  Include directory: ${CMAKE_CURRENT_SOURCE_DIR}/include")
message(STATUS "  Assets directory: ${CMAKE_CURRENT_SOURCE_DIR}")
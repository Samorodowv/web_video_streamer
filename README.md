# web_video_streamer

Real-time OpenCV video streaming to web browsers using Server-Sent Events.

## Features
- Stream OpenCV Mat frames to web browsers
- Auto-detects frame dimensions
- Real-time FPS and latency statistics
- Zero-configuration setup

## Requirements
- OpenCV 4.x
- C++17
- CMake 3.10+

## Installation
```git
  git clone git@github.com:Samorodowv/web_video_streamer.git
  # or add as git submodule
  git submodule add git@github.com:Samorodowv/web_video_streamer.git
```

Add to your CMakeLists.txt:
```cmake
add_subdirectory(web_video_streamer)
target_link_libraries(your_app web_video_streamer)
```

## Usage

```cpp
#include "VideoStreamer.h"

// Create streamer (auto-detects frame size)
VideoStreamer streamer(5000);  // port
streamer.start();

// Send frames
cv::Mat frame;
streamer.updateFrame(frame);

// Access at http://localhost:5000
```

## API

```cpp
// Constructors
VideoStreamer(int port);                        // Auto-detect size
VideoStreamer(int width, int height, int port); // Explicit size

// Methods
void start();                    // Start server
void stop();                     // Stop server
void updateFrame(cv::Mat frame); // Send frame
bool isRunning();               // Check status
```

## Structure
```
web_video_streamer/
├── include/          # Headers
├── css/             # Styles
├── js/              # Client code
├── index.html       # Web interface
└── CMakeLists.txt   # CMake config
```

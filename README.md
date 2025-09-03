# 🎥 web_video_streamer

Stream OpenCV video to browsers in real-time. Zero configuration. Just works.

![Status](https://img.shields.io/badge/status-active-success.svg)
![License](https://img.shields.io/badge/license-MIT-blue.svg)

## ✨ Features
- 📹 **Real-time streaming** - OpenCV Mat → Browser
- 🎯 **Auto frame detection** - No size configuration needed  
- 📊 **Live statistics** - FPS, latency, bandwidth
- 🚀 **Zero setup** - Works out of the box

## 🚀 Quick Start

```bash
# Clone
git clone git@github.com:Samorodowv/web_video_streamer.git

# Add to CMakeLists.txt
add_subdirectory(web_video_streamer)
target_link_libraries(your_app web_video_streamer)
```

```cpp
#include "VideoStreamer.h"

VideoStreamer streamer(5000);  // Just port number!
streamer.start();
streamer.updateFrame(frame);    // Send any cv::Mat

// View at http://localhost:5000 ✨
```

## 📦 Requirements
`OpenCV 4.x` • `C++17` • `CMake 3.10+`

## 📖 API

| Method | Description |
|--------|------------|
| `VideoStreamer(port)` | Auto-detect frame size |
| `start()` | Start streaming server |
| `updateFrame(frame)` | Send frame to browser |
| `stop()` | Stop server |

## 🏗️ Structure
```
web_video_streamer/
├── include/       # C++ headers
├── css/js/        # Web interface  
└── CMakeLists.txt # Easy integration
```

---
⭐ Star this repo if it helps your project!
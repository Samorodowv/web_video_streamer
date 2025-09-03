#ifndef VIDEO_STREAMER_H
#define VIDEO_STREAMER_H

#include <opencv2/opencv.hpp>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <sstream>
#include <vector>
#include <string>
#include <fstream>
#include <iostream>
#include <filesystem>
#include "httplib.h"

// Simple base64 encoding function
inline std::string base64_encode(const std::vector<uchar>& data) {
    static const std::string chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string result;
    size_t i = 0;
    unsigned char char_array_3[3];
    unsigned char char_array_4[4];
    
    for (size_t idx = 0; idx < data.size(); idx++) {
        char_array_3[i++] = data[idx];
        if (i == 3) {
            char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
            char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
            char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
            char_array_4[3] = char_array_3[2] & 0x3f;
            
            for (i = 0; i < 4; i++) {
                result += chars[char_array_4[i]];
            }
            i = 0;
        }
    }
    
    if (i) {
        for (size_t j = i; j < 3; j++) {
            char_array_3[j] = '\0';
        }
        
        char_array_4[0] = (char_array_3[0] & 0xfc) >> 2;
        char_array_4[1] = ((char_array_3[0] & 0x03) << 4) + ((char_array_3[1] & 0xf0) >> 4);
        char_array_4[2] = ((char_array_3[1] & 0x0f) << 2) + ((char_array_3[2] & 0xc0) >> 6);
        char_array_4[3] = char_array_3[2] & 0x3f;
        
        for (size_t j = 0; j < i + 1; j++) {
            result += chars[char_array_4[j]];
        }
        
        while (i++ < 3) {
            result += '=';
        }
    }
    
    return result;
}

// Reusable VideoStreamer class - accepts frames from external sources
class VideoStreamer {
private:
    std::atomic<int> width{0};
    std::atomic<int> height{0};
    int port;
    std::string webRoot;
    
    cv::Mat currentFrame;
    std::mutex frameMutex;
    std::atomic<bool> running{false};
    std::atomic<int> frameCount{0};
    std::atomic<bool> dimensionsSet{false};
    std::thread serverThread;
    
    // Helper function to find web directory
    std::string findWebRoot(const std::string& providedPath) {
        // If a path was provided and it exists, use it
        if (!providedPath.empty()) {
            if (std::filesystem::exists(providedPath)) {
                return providedPath;
            }
            std::cerr << "Warning: Provided web path '" << providedPath << "' does not exist." << std::endl;
        }
        
        // Search for web folder in common locations
        std::vector<std::string> searchPaths = {
#ifdef WEB_VIDEO_STREAMER_ASSETS_DIR
            // CMake-provided path (compile-time asset directory)
            WEB_VIDEO_STREAMER_ASSETS_DIR,
#endif
            "./web_video_streamer",     // Current directory
            "../web_video_streamer",    // Parent directory
            "../../web_video_streamer",  // Two levels up
            "./build/../web_video_streamer",  // If running from build directory
            // Legacy paths for backward compatibility
            "./web",
            "../web",
            "../../web"
        };
        
        for (const auto& path : searchPaths) {
            if (std::filesystem::exists(path) && std::filesystem::is_directory(path)) {
                // Verify it contains index.html
                if (std::filesystem::exists(path + "/index.html")) {
                    std::cout << "Found web assets directory at: " << std::filesystem::canonical(path).string() << std::endl;
                    return path;
                }
            }
        }
        
        // If not found, return default and warn
        std::cerr << "Warning: Could not find web assets directory. Searched in:" << std::endl;
        for (const auto& path : searchPaths) {
            std::cerr << "  - " << std::filesystem::absolute(path).string() << std::endl;
        }
        std::cerr << "Please ensure the 'web_video_streamer' directory exists with index.html inside." << std::endl;
        
        return "web_video_streamer"; // Return default, will show 404 errors
    }
    
    // Helper function to read file contents
    std::string readFile(const std::string& path) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            std::cerr << "Failed to open file: " << path << std::endl;
            return "";
        }
        
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);
        
        std::string buffer(size, '\0');
        if (!file.read(&buffer[0], size)) {
            std::cerr << "Failed to read file: " << path << std::endl;
            return "";
        }
        
        return buffer;
    }
    
    // Helper function to check if string ends with suffix
    bool endsWith(const std::string& str, const std::string& suffix) {
        if (suffix.size() > str.size()) return false;
        return str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
    }
    
    // Helper function to get MIME type
    std::string getMimeType(const std::string& path) {
        if (endsWith(path, ".html")) return "text/html";
        if (endsWith(path, ".css")) return "text/css";
        if (endsWith(path, ".js")) return "application/javascript";
        if (endsWith(path, ".json")) return "application/json";
        if (endsWith(path, ".png")) return "image/png";
        if (endsWith(path, ".jpg") || endsWith(path, ".jpeg")) return "image/jpeg";
        if (endsWith(path, ".gif")) return "image/gif";
        if (endsWith(path, ".svg")) return "image/svg+xml";
        if (endsWith(path, ".ico")) return "image/x-icon";
        return "application/octet-stream";
    }
    
    void startHttpServer() {
        httplib::Server svr;
        
        // Serve main HTML page
        svr.Get("/", [this](const httplib::Request& req, httplib::Response& res) {
            std::string content = readFile(webRoot + "/index.html");
            if (content.empty()) {
                res.status = 404;
                res.set_content("404 - index.html not found", "text/plain");
            } else {
                // No longer inject dimensions - let JavaScript handle it dynamically
                res.set_content(content, "text/html");
            }
        });
        
        // Serve CSS files
        svr.Get("/css/(.*)", [this](const httplib::Request& req, httplib::Response& res) {
            std::string filename = req.matches[1];
            std::string filepath = webRoot + "/css/" + filename;
            std::string content = readFile(filepath);
            
            if (content.empty()) {
                res.status = 404;
                res.set_content("404 - File not found", "text/plain");
            } else {
                res.set_content(content, getMimeType(filepath));
            }
        });
        
        // Serve JavaScript files
        svr.Get("/js/(.*)", [this](const httplib::Request& req, httplib::Response& res) {
            std::string filename = req.matches[1];
            std::string filepath = webRoot + "/js/" + filename;
            std::string content = readFile(filepath);
            
            if (content.empty()) {
                res.status = 404;
                res.set_content("404 - File not found", "text/plain");
            } else {
                // No longer inject static configuration - JavaScript will handle dynamic sizing
                res.set_content(content, getMimeType(filepath));
            }
        });
        
        // Serve Server-Sent Events video stream
        svr.Get("/stream", [this](const httplib::Request& req, httplib::Response& res) {
            res.set_header("Content-Type", "text/event-stream");
            res.set_header("Cache-Control", "no-cache");
            res.set_header("Connection", "keep-alive");
            res.set_header("Access-Control-Allow-Origin", "*");
            
            res.set_content_provider(
                "text/event-stream",
                [this](size_t offset, httplib::DataSink &sink) {
                    // Send initial connection message
                    std::string init = "event: connected\ndata: {\"message\":\"Stream started\"}\n\n";
                    if (!sink.write(init.c_str(), init.length())) return false;
                    
                    int frameSequence = 0;
                    
                    while (running) {
                        cv::Mat frame;
                        {
                            std::lock_guard<std::mutex> lock(frameMutex);
                            if (currentFrame.empty()) {
                                std::this_thread::sleep_for(std::chrono::milliseconds(33));
                                continue;
                            }
                            frame = currentFrame.clone();
                        }
                        
                        // Encode frame as JPEG
                        std::vector<uchar> buffer;
                        std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, 90};
                        cv::imencode(".jpg", frame, buffer, params);
                        
                        // Encode as base64
                        std::string base64Data = base64_encode(buffer);
                        
                        // Get current timestamp
                        auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch()
                        ).count();
                        
                        // Send frame data as SSE
                        std::ostringstream sse;
                        sse << "event: frame\n";
                        sse << "data: {";
                        sse << "\"sequence\":" << frameSequence++ << ",";
                        sse << "\"timestamp\":" << now << ",";
                        sse << "\"size\":" << buffer.size() << ",";
                        sse << "\"width\":" << width << ",";
                        sse << "\"height\":" << height << ",";
                        sse << "\"data\":\"" << base64Data << "\"";
                        sse << "}\n\n";
                        
                        std::string frameMsg = sse.str();
                        if (!sink.write(frameMsg.c_str(), frameMsg.length())) return false;
                        
                        std::this_thread::sleep_for(std::chrono::milliseconds(33)); // ~30 FPS
                    }
                    
                    // Send stream end message
                    std::string end = "event: ended\ndata: {\"message\":\"Stream ended\"}\n\n";
                    sink.write(end.c_str(), end.length());
                    return true;
                }
            );
        });
        
        // Status endpoint
        svr.Get("/status", [this](const httplib::Request& req, httplib::Response& res) {
            std::string status = "{\n";
            status += "  \"frames\": " + std::to_string(frameCount.load()) + ",\n";
            status += "  \"resolution\": \"" + std::to_string(width) + "x" + std::to_string(height) + "\",\n";
            status += "  \"running\": " + std::string(running ? "true" : "false") + "\n";
            status += "}";
            res.set_content(status, "application/json");
        });
        
        std::cout << "HTTP Server starting on http://localhost:" << port << std::endl;
        std::cout << "Serving web files from: " << webRoot << std::endl;
        svr.listen("0.0.0.0", port);
    }

public:
    // Constructor for auto-detection of frame size
    VideoStreamer(int p = 5000, const std::string& webPath = "") 
        : port(p) {
        // Auto-detect web root directory
        webRoot = findWebRoot(webPath);
        width = 0;
        height = 0;
        dimensionsSet = false;
    }
    
    // Constructor with explicit dimensions (backward compatibility)
    VideoStreamer(int w, int h, int p = 5000, const std::string& webPath = "") 
        : port(p) {
        // Auto-detect web root directory
        webRoot = findWebRoot(webPath);
        width = w;
        height = h;
        dimensionsSet = (w > 0 && h > 0);
    }
    
    // Destructor
    ~VideoStreamer() {
        stop();
    }
    
    // Start the streaming server
    void start() {
        if (running) return;
        
        running = true;
        serverThread = std::thread(&VideoStreamer::startHttpServer, this);
        std::cout << "Video Streamer started on port " << port << std::endl;
    }
    
    // Stop the streaming server
    void stop() {
        if (!running) return;
        
        running = false;
        if (serverThread.joinable()) {
            // Note: HTTP server thread will terminate when the program exits
            // In production, you might want to implement a proper shutdown mechanism
        }
        std::cout << "Video Streamer stopped" << std::endl;
    }
    
    // Update the current frame - thread safe
    void updateFrame(const cv::Mat& frame) {
        if (frame.empty()) return;
        
        // Auto-detect dimensions from first frame
        if (!dimensionsSet.load()) {
            width = frame.cols;
            height = frame.rows;
            dimensionsSet = true;
            std::cout << "Auto-detected frame size: " 
                     << width.load() << "x" << height.load() << std::endl;
        }
        
        std::lock_guard<std::mutex> lock(frameMutex);
        currentFrame = frame.clone();
        frameCount++;
    }
    
    // Get current frame count
    int getFrameCount() const {
        return frameCount.load();
    }
    
    // Check if server is running
    bool isRunning() const {
        return running.load();
    }
    
    // Check if dimensions have been set
    bool hasDimensions() const {
        return dimensionsSet.load();
    }
    
    // Get current dimensions
    std::pair<int, int> getDimensions() const {
        return {width.load(), height.load()};
    }
};

#endif // VIDEO_STREAMER_H
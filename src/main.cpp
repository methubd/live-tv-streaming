// src/main_windows.cpp
#define _WIN32_WINNT 0x0600
#include <iostream>
#include <string>
#include <vector>
#include <chrono>
#include <thread>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <random>
#include <nlohmann/json.hpp>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <process.h>
#include <signal.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "user32.lib")

using namespace std;
using namespace std::chrono;
using json = nlohmann::json;

namespace fs = std::filesystem;

// ==================== Configuration ====================
struct Config {
    int port = 3008;
    string public_ip = "localhost";
    vector<string> device_options = {
        "USB3.0 capture",
        "USB3. 0 capture"
    };
    string audio_device = "Digital Audio Interface (2- USB3. 0 capture)";
    string live_dir = "live";
    
    string get_public_url() const {
        return "http://" + public_ip + ":" + to_string(port);
    }
};

// ==================== Windows Process Manager ====================
class WindowsProcessManager {
private:
    HANDLE process_handle = NULL;
    DWORD process_id = 0;
    string stream_key;
    string hls_url;
    string active_device;
    time_t start_time = 0;
    bool is_streaming = false;
    string live_dir;
    
public:
    WindowsProcessManager(const string& dir) : live_dir(dir) {
        // Create live directory
        if (!fs::exists(live_dir)) {
            fs::create_directories(live_dir);
        }
        
        // Initialize Winsock
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
    }
    
    ~WindowsProcessManager() {
        stop_stream();
        WSACleanup();
    }
    
    // Generate random stream key
    string generate_stream_key() {
        const string chars = "0123456789abcdef";
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> dis(0, chars.size() - 1);
        
        string key;
        for (int i = 0; i < 16; i++) {
            key += chars[dis(gen)];
        }
        return key;
    }
    
    // Cleanup old segments
    void cleanup_segments(const string& key) {
        try {
            for (const auto& entry : fs::directory_iterator(live_dir)) {
                string filename = entry.path().filename().string();
                if (filename.find(key) != string::npos) {
                    fs::remove(entry.path());
                }
            }
        } catch (const exception& e) {
            cerr << "Cleanup error: " << e.what() << endl;
        }
    }
    
    // Start FFmpeg process on Windows
    bool start_ffmpeg(const string& device, const string& key) {
        string hls_path = live_dir + "\\" + key + ".m3u8";
        string segment_path = live_dir + "\\" + key + "_%03d.ts";
        
        cleanup_segments(key);
        
        // Build FFmpeg command for Windows
        string ffmpeg_path = "ffmpeg.exe"; // Or full path: C:\\ffmpeg\\bin\\ffmpeg.exe
        
        // For Windows, we use dshow for capture
        stringstream cmd;
        cmd << "\"" << ffmpeg_path << "\""
            << " -y"
            << " -rtbufsize 128M"
            << " -f dshow"
            << " -vcodec mjpeg"
            << " -framerate 30"
            << " -video_size 1920x1080"
            << " -i \"video=" << device << ":audio=" << Config().audio_device << "\""
            << " -c:v libx264"
            << " -preset veryfast"
            << " -tune zerolatency"
            << " -pix_fmt yuv420p"
            << " -g 60"
            << " -keyint_min 60"
            << " -sc_threshold 0"
            << " -b:v 3500k"
            << " -maxrate 3500k"
            << " -bufsize 3500k"
            << " -threads 8"
            << " -c:a aac"
            << " -b:a 128k"
            << " -ac 2"
            << " -f hls"
            << " -hls_time 2"
            << " -hls_list_size 5"
            << " -hls_flags delete_segments+independent_segments+program_date_time+omit_endlist"
            << " -hls_delete_threshold 2"
            << " -hls_segment_filename \"" << segment_path << "\""
            << " \"" << hls_path << "\"";
        
        cout << "📹 FFmpeg command: " << cmd.str() << endl;
        
        // Create process
        STARTUPINFO si;
        PROCESS_INFORMATION pi;
        
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        ZeroMemory(&pi, sizeof(pi));
        
        // Create process with CREATE_NO_WINDOW to hide console
        if (!CreateProcess(
            NULL,                           // No application name
            (LPSTR)cmd.str().c_str(),       // Command line
            NULL,                           // Process handle not inheritable
            NULL,                           // Thread handle not inheritable
            FALSE,                          // Set handle inheritance to FALSE
            CREATE_NO_WINDOW,               // No console window
            NULL,                           // Use parent's environment block
            NULL,                           // Use parent's starting directory
            &si,                            // Pointer to STARTUPINFO structure
            &pi)                            // Pointer to PROCESS_INFORMATION structure
        ) {
            DWORD error = GetLastError();
            cerr << "❌ CreateProcess failed with error: " << error << endl;
            
            // Try alternative FFmpeg path
            string alt_ffmpeg = "C:\\ffmpeg\\bin\\ffmpeg.exe";
            string alt_cmd = cmd.str();
            size_t pos = alt_cmd.find(ffmpeg_path);
            if (pos != string::npos) {
                alt_cmd.replace(pos, ffmpeg_path.length(), alt_ffmpeg);
                
                if (CreateProcess(
                    NULL,
                    (LPSTR)alt_cmd.c_str(),
                    NULL, NULL, FALSE,
                    CREATE_NO_WINDOW,
                    NULL, NULL,
                    &si, &pi
                )) {
                    process_handle = pi.hProcess;
                    process_id = pi.dwProcessId;
                    stream_key = key;
                    hls_url = "/live/" + key + ".m3u8";
                    active_device = device;
                    start_time = time(nullptr);
                    is_streaming = true;
                    
                    cout << "✅ FFmpeg started with PID: " << process_id << endl;
                    cout << "🔑 Stream Key: " << key << endl;
                    cout << "📹 Device: " << device << endl;
                    
                    CloseHandle(pi.hThread);
                    return true;
                }
            }
            
            return false;
        }
        
        // Success
        process_handle = pi.hProcess;
        process_id = pi.dwProcessId;
        stream_key = key;
        hls_url = "/live/" + key + ".m3u8";
        active_device = device;
        start_time = time(nullptr);
        is_streaming = true;
        
        cout << "✅ FFmpeg started with PID: " << process_id << endl;
        cout << "🔑 Stream Key: " << key << endl;
        cout << "📹 Device: " << device << endl;
        
        CloseHandle(pi.hThread);
        return true;
    }
    
    // Stop stream
    void stop_stream() {
        if (process_handle != NULL) {
            cout << "⏹ Stopping stream (PID: " << process_id << ")" << endl;
            
            // Terminate process
            TerminateProcess(process_handle, 0);
            WaitForSingleObject(process_handle, 5000);
            
            CloseHandle(process_handle);
            process_handle = NULL;
            process_id = 0;
            is_streaming = false;
            stream_key = "";
            hls_url = "";
            start_time = 0;
        }
    }
    
    // Check if streaming
    bool is_active() const {
        if (!is_streaming || process_handle == NULL) return false;
        
        DWORD exitCode;
        if (GetExitCodeProcess(process_handle, &exitCode)) {
            if (exitCode != STILL_ACTIVE) {
                const_cast<WindowsProcessManager*>(this)->is_streaming = false;
                return false;
            }
        }
        return true;
    }
    
    // Get stream info
    json get_stream_info() const {
        json info;
        info["active"] = is_active();
        if (is_active()) {
            info["streamKey"] = stream_key;
            info["hlsUrl"] = hls_url;
            info["device"] = active_device;
            info["uptime"] = static_cast<int>(time(nullptr) - start_time);
        }
        return info;
    }
    
    // Try to start stream
    bool start_stream_with_devices(const vector<string>& devices) {
        if (is_active()) {
            return true;
        }
        
        stop_stream();
        string key = generate_stream_key();
        
        for (const auto& device : devices) {
            cout << "🔍 Trying device: " << device << endl;
            if (start_ffmpeg(device, key)) {
                this_thread::sleep_for(seconds(2));
                return true;
            }
        }
        
        return false;
    }
    
    string get_hls_url() const { return hls_url; }
    string get_stream_key() const { return stream_key; }
    time_t get_start_time() const { return start_time; }
};

// ==================== Windows HTTP Server ====================
class WindowsHttpServer {
private:
    SOCKET server_socket;
    int port;
    WindowsProcessManager* stream_manager;
    Config config;
    
    // Parse HTTP request
    struct HttpRequest {
        string method;
        string path;
        string body;
        map<string, string> headers;
    };
    
    HttpRequest parse_request(const string& request) {
        HttpRequest req;
        istringstream stream(request);
        string line;
        
        getline(stream, line);
        if (!line.empty()) {
            istringstream line_stream(line);
            line_stream >> req.method >> req.path;
        }
        
        while (getline(stream, line) && !line.empty() && line != "\r") {
            size_t pos = line.find(':');
            if (pos != string::npos) {
                string key = line.substr(0, pos);
                string value = line.substr(pos + 2);
                if (!value.empty() && value.back() == '\r') {
                    value.pop_back();
                }
                req.headers[key] = value;
            }
        }
        
        size_t pos = request.find("\r\n\r\n");
        if (pos != string::npos) {
            req.body = request.substr(pos + 4);
        }
        
        return req;
    }
    
    // Create HTTP response
    string create_response(int status, const string& content_type, const string& body) {
        string response;
        response += "HTTP/1.1 " + to_string(status) + " OK\r\n";
        response += "Content-Type: " + content_type + "\r\n";
        response += "Content-Length: " + to_string(body.length()) + "\r\n";
        response += "Access-Control-Allow-Origin: *\r\n";
        response += "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n";
        response += "Access-Control-Allow-Headers: Content-Type\r\n";
        response += "Connection: close\r\n";
        response += "\r\n";
        response += body;
        return response;
    }
    
    // Serve static files
    string serve_static(const string& path) {
        string file_path = "." + path;
        
        // Security: prevent directory traversal
        if (file_path.find("..") != string::npos) {
            return create_response(403, "text/plain", "Forbidden");
        }
        
        // Replace forward slashes with backslashes for Windows
        for (char& c : file_path) {
            if (c == '/') c = '\\';
        }
        
        if (!fs::exists(file_path)) {
            return create_response(404, "text/plain", "Not Found");
        }
        
        string content_type = "application/octet-stream";
        if (file_path.ends_with(".m3u8")) {
            content_type = "application/vnd.apple.mpegurl";
        } else if (file_path.ends_with(".ts")) {
            content_type = "video/MP2T";
        }
        
        ifstream file(file_path, ios::binary);
        if (!file.is_open()) {
            return create_response(500, "text/plain", "Server Error");
        }
        
        string content((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());
        return create_response(200, content_type, content);
    }
    
public:
    WindowsHttpServer(int port, WindowsProcessManager* sm, const Config& cfg) 
        : port(port), stream_manager(sm), config(cfg) {
        
        server_socket = socket(AF_INET, SOCK_STREAM, 0);
        if (server_socket == INVALID_SOCKET) {
            throw runtime_error("Failed to create socket");
        }
        
        // Allow reuse of address
        int opt = 1;
        setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));
        
        sockaddr_in address;
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(port);
        
        if (bind(server_socket, (sockaddr*)&address, sizeof(address)) == SOCKET_ERROR) {
            closesocket(server_socket);
            throw runtime_error("Failed to bind socket");
        }
        
        if (listen(server_socket, 10) == SOCKET_ERROR) {
            closesocket(server_socket);
            throw runtime_error("Failed to listen");
        }
    }
    
    void start() {
        cout << "🚀 Server listening on port " << port << endl;
        cout << "🌐 Public URL: " << config.get_public_url() << endl;
        cout << "=========================================" << endl;
        
        while (true) {
            sockaddr_in address;
            int addrlen = sizeof(address);
            SOCKET client_socket = accept(server_socket, (sockaddr*)&address, &addrlen);
            
            if (client_socket == INVALID_SOCKET) {
                cerr << "Accept failed" << endl;
                continue;
            }
            
            // Handle client in a separate thread
            thread([this, client_socket]() {
                handle_client(client_socket);
            }).detach();
        }
    }
    
    void handle_client(SOCKET client_socket) {
        char buffer[4096] = {0};
        recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        
        string request_str(buffer);
        HttpRequest req = parse_request(request_str);
        
        string response;
        
        if (req.method == "OPTIONS") {
            response = create_response(200, "text/plain", "");
        }
        else if (req.path == "/api/v1/streaming-t-sports" && req.method == "GET") {
            response = handle_stream_api();
        }
        else if (req.path.find("/live/") == 0) {
            response = serve_static(req.path);
        }
        else if (req.path == "/health" && req.method == "GET") {
            json health;
            health["status"] = "ok";
            health["streaming"] = stream_manager->is_active();
            response = create_response(200, "application/json", health.dump());
        }
        else if (req.path == "/" && req.method == "GET") {
            json root;
            root["name"] = "Live Streaming Server (Windows)";
            root["version"] = "1.0.0";
            root["publicUrl"] = config.get_public_url();
            root["endpoints"]["stream"] = config.get_public_url() + "/api/v1/streaming-t-sports";
            response = create_response(200, "application/json", root.dump());
        }
        else {
            response = create_response(404, "text/plain", "Not Found");
        }
        
        send(client_socket, response.c_str(), response.length(), 0);
        closesocket(client_socket);
    }
    
    string handle_stream_api() {
        json response;
        
        if (stream_manager->is_active()) {
            response["success"] = true;
            response["streamKey"] = stream_manager->get_stream_key();
            response["hlsUrl"] = stream_manager->get_hls_url();
            response["publicUrl"] = config.get_public_url() + stream_manager->get_hls_url();
            response["uptime"] = static_cast<int>(time(nullptr) - stream_manager->get_start_time());
        } else {
            bool started = stream_manager->start_stream_with_devices(config.device_options);
            
            if (started) {
                response["success"] = true;
                response["hlsUrl"] = stream_manager->get_hls_url();
                response["publicUrl"] = config.get_public_url() + stream_manager->get_hls_url();
                response["readyIn"] = 3;
            } else {
                response["success"] = false;
                response["error"] = "All devices failed. Make sure capture device is connected and not in use.";
            }
        }
        
        return create_response(200, "application/json", response.dump());
    }
    
    ~WindowsHttpServer() {
        closesocket(server_socket);
    }
};

// ==================== Main ====================
int main() {
    cout << "========================================" << endl;
    cout << "   C++ Live Streaming Server v1.0" << endl;
    cout << "   Windows Server Edition" << endl;
    cout << "========================================" << endl;
    
    // Check if running as administrator
    bool isAdmin = IsUserAnAdmin();
    if (!isAdmin) {
        cout << "⚠️  Warning: Not running as Administrator." << endl;
        cout << "   Some devices may not be accessible." << endl;
    }
    
    Config config;
    
    // Update device options for Windows
    config.device_options = {
        "USB3.0 capture",
        "USB3. 0 capture",
        "Integrated Webcam",
        "HD Pro Webcam C920"
    };
    
    // Create stream manager
    WindowsProcessManager stream_manager(config.live_dir);
    
    // Create and start HTTP server
    try {
        WindowsHttpServer server(config.port, &stream_manager, config);
        
        cout << endl;
        cout << "📋 Instructions:" << endl;
        cout << "1. Start stream: http://localhost:" << config.port << "/api/v1/streaming-t-sports" << endl;
        cout << "2. View stream: http://localhost:" << config.port << "/live/[stream-key].m3u8" << endl;
        cout << "3. Check status: http://localhost:" << config.port << "/health" << endl;
        cout << endl;
        cout << "Press Ctrl+C to stop the server" << endl;
        cout << "=========================================" << endl;
        
        server.start();
    } catch (const exception& e) {
        cerr << "❌ Server error: " << e.what() << endl;
        return 1;
    }
    
    return 0;
}
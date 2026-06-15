#include "SyncFileReader.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <string>

// std::filesystem is standard in C++17 across libstdc++, libc++ and MSVC.
// (The old code used the libc++-internal std::__fs::filesystem on Apple,
// which is non-portable and breaks under other standard libraries.)
namespace fs = std::filesystem;

std::vector<std::string> read_files(const std::string& directoryPath) {
    std::vector<std::string> filePaths;

    for (const auto& entry : fs::recursive_directory_iterator(directoryPath)) {
        if (entry.is_regular_file()) {
            filePaths.push_back(entry.path().string());
        }
    }

    return filePaths;
}

void create_directories_from_path(const std::string& filePath) {
    fs::path path(filePath);
    fs::path parent = path.parent_path();
    if (!parent.empty()) {
        fs::create_directories(parent);
    }
}

void write_file(const std::string& filePath, const std::string& content) {
    create_directories_from_path(filePath);

    std::ofstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open file for writing: " + filePath);
    }

    file.write(content.c_str(), content.size());
    file.close();
}

std::string to_portable_path(const std::string& path) {
    std::string result = path;
    for (char& c : result) {
        if (c == '\\') {
            c = '/';
        }
    }
    return result;
}

std::string from_portable_path(const std::string& path) {
    std::string result = path;
#if defined(_WIN32)
    for (char& c : result) {
        if (c == '/') {
            c = '\\';
        }
    }
#endif
    return result;
}

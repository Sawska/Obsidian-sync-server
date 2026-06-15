#ifndef SYNC_FILE_READER_H
#define SYNC_FILE_READER_H

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>

// Default vault location per platform. Override at runtime where possible
// rather than relying on these baked-in paths.
#if defined(__linux__)
#define OB_PATH "/home/alexander/Документи/Notes"
#elif defined(_WIN32)
#define OB_PATH "C:\\Users\\Splay\\Documents\\Obsidian vault"
#else
#define OB_PATH "/Users/alexanderkorzh/Documents/Obsidian Vault"
#endif

std::vector<std::string> read_files(const std::string& directoryPath);

void write_file(const std::string& filePath, const std::string& content);
void create_directories_from_path(const std::string& filePath);

// Convert a path to the portable wire form: always '/' separators. Used when
// sending so a Windows client's "folder\\note.md" arrives as "folder/note.md".
std::string to_portable_path(const std::string& path);

// Convert a portable ('/'-separated) wire path to the local OS form.
std::string from_portable_path(const std::string& path);

#endif // SYNC_FILE_READER_H

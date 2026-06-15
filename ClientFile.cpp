#include "ClientFile.h"
#include "Net.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <string>

namespace fs = std::filesystem;

Client::Client(const std::string &serverIP, int port) : clientSocket(NET_INVALID_SOCKET)
{
    net::initSocketLibrary();

    clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (clientSocket == NET_INVALID_SOCKET) {
        throw std::runtime_error("Failed to create socket: " + net::lastErrorString());
    }

    net::suppressSigPipe(clientSocket);

    serverAdrress.sin_family = AF_INET;
    serverAdrress.sin_port = htons(static_cast<uint16_t>(port));

    if (inet_pton(AF_INET, serverIP.c_str(), &serverAdrress.sin_addr) <= 0) {
        net::closeSocket(clientSocket);
        clientSocket = NET_INVALID_SOCKET;
        throw std::runtime_error("Invalid server IP address: " + serverIP);
    }

    if (connect(clientSocket, (struct sockaddr*)&serverAdrress, sizeof(serverAdrress)) != 0) {
        net::closeSocket(clientSocket);
        clientSocket = NET_INVALID_SOCKET;
        throw std::runtime_error("Failed to connect to server: " + net::lastErrorString());
    }
    std::cout << "Connected to server at " << serverIP << ":" << port << std::endl;
}

Client::~Client()
{
    net::closeSocket(clientSocket);
}

void Client::receiveAcknowledgment() {
    char buffer[1024] = {0};
#if defined(_WIN32)
    int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
#else
    ssize_t bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
#endif
    if (bytesReceived > 0) {
        buffer[bytesReceived] = '\0';
        std::cout << "Received acknowledgment: " << buffer << std::endl;
    } else if (bytesReceived == 0) {
        std::cerr << "Server closed the connection." << std::endl;
    } else {
        std::cerr << "Error receiving acknowledgment: " << net::lastErrorString() << std::endl;
    }
}

void Client::sendFile(const std::string &filePath) {
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open file: " + filePath);
    }

    char buffer[4096];
    while (file) {
        file.read(buffer, sizeof(buffer));
        std::streamsize bytesRead = file.gcount();
        if (bytesRead > 0) {
            if (!net::sendAll(clientSocket, buffer, static_cast<size_t>(bytesRead))) {
                throw std::runtime_error("Failed to send file data: " + net::lastErrorString());
            }
        }
    }
    std::cout << "File sent successfully: " << filePath << std::endl;
    receiveAcknowledgment();
}

void Client::sendFiles(const std::string& directoryPath) {
    std::vector<std::string> files = read_files(directoryPath);

    for (const auto& filePath : files) {
        std::ifstream file(filePath, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Failed to open file: " << filePath << std::endl;
            continue;
        }

        std::string fileContent((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        uint64_t fileSize = fileContent.size();

        fs::path fullPath(filePath);
        fs::path basePath(directoryPath);
        // Use generic_string() + normalization so separators are always '/'
        // on the wire, regardless of the sending OS.
        std::string relativePath =
            to_portable_path(fs::relative(fullPath, basePath).generic_string());
        uint64_t relativePathSize = relativePath.size();

        if (!net::sendUint64(clientSocket, relativePathSize)) {
            std::cerr << "Failed to send relative path size for: " << relativePath << std::endl;
            break;
        }
        if (!net::sendAll(clientSocket, relativePath.data(), relativePath.size())) {
            std::cerr << "Failed to send relative path: " << relativePath << std::endl;
            break;
        }
        if (!net::sendUint64(clientSocket, fileSize)) {
            std::cerr << "Failed to send file size for: " << relativePath << std::endl;
            break;
        }
        if (!net::sendAll(clientSocket, fileContent.data(), fileContent.size())) {
            std::cerr << "Failed to send file content: " << relativePath << std::endl;
            break;
        }

        std::cout << "File sent successfully: " << filePath << " as " << relativePath << std::endl;

        receiveAcknowledgment();
    }

    // Zero-length relative path signals end of transmission.
    uint64_t terminationSignal = 0;
    if (!net::sendUint64(clientSocket, terminationSignal)) {
        std::cerr << "Failed to send end-of-transmission signal" << std::endl;
    } else {
        std::cout << "End-of-transmission signal sent" << std::endl;
    }
    shutdownConnection();
}

void Client::shutdownConnection() {
    if (clientSocket == NET_INVALID_SOCKET) return;
#if defined(_WIN32)
    shutdown(clientSocket, SD_BOTH);
#else
    shutdown(clientSocket, SHUT_RDWR);
#endif
    net::closeSocket(clientSocket);
    clientSocket = NET_INVALID_SOCKET;
    std::cout << "Connection shut down gracefully" << std::endl;
}

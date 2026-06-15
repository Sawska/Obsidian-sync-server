#include "ServerFile.h"
#include "Net.h"
#include <filesystem>
#include <vector>
#include <algorithm>

namespace fs = std::filesystem;

namespace {
// Guard against path traversal: a relative path arriving over the wire must
// stay inside the output directory. Reject absolute paths and any ".."
// component so a buggy or malicious client cannot write outside the vault.
bool isSafeRelativePath(const std::string& relativePath) {
    if (relativePath.empty()) return false;
    fs::path p = fs::path(relativePath).lexically_normal();
    if (p.is_absolute()) return false;
    for (const auto& part : p) {
        if (part == "..") return false;
    }
    // Reject Windows drive-letter style "C:..." as well.
    if (relativePath.size() >= 2 && relativePath[1] == ':') return false;
    return true;
}
} // namespace

ServerFile::ServerFile(int port) : serverSocket(NET_INVALID_SOCKET), clientSocket(NET_INVALID_SOCKET)
{
    net::initSocketLibrary();

    serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket == NET_INVALID_SOCKET) {
        throw std::runtime_error("Socket creation failed: " + net::lastErrorString());
    }

    // Allow quick restart without "address already in use".
    int reuse = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(static_cast<uint16_t>(port));
    // Bind to all interfaces (0.0.0.0) so the server works regardless of the
    // machine's current LAN IP, instead of a hardcoded per-OS address.
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (struct sockaddr*)&serverAddress, sizeof(serverAddress)) != 0) {
        net::closeSocket(serverSocket);
        serverSocket = NET_INVALID_SOCKET;
        throw std::runtime_error("Binding failed: " + net::lastErrorString());
    }
    if (listen(serverSocket, 5) != 0) {
        net::closeSocket(serverSocket);
        serverSocket = NET_INVALID_SOCKET;
        throw std::runtime_error("Listen failed: " + net::lastErrorString());
    }

    std::cout << "Server is listening on 0.0.0.0 and port " << port << std::endl;
}

ServerFile::~ServerFile()
{
    net::closeSocket(clientSocket);
    net::closeSocket(serverSocket);
}

void ServerFile::acceptConnection()
{
    clientSocket = accept(serverSocket, nullptr, nullptr);
    if (clientSocket == NET_INVALID_SOCKET) {
        throw std::runtime_error("Failed to accept connection: " + net::lastErrorString());
    }
    net::suppressSigPipe(clientSocket);
    std::cout << "Client connected" << std::endl;
}

std::string ServerFile::receiveData()
{
    char buffer[1024] = {0};
#if defined(_WIN32)
    int bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
#else
    ssize_t bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
#endif
    if (bytesReceived < 0) {
        throw std::runtime_error("Failed to receive data: " + net::lastErrorString());
    }
    return std::string(buffer, static_cast<size_t>(bytesReceived));
}

void ServerFile::sendAcknowledgment(const std::string &message)
{
    if (!net::sendAll(clientSocket, message.data(), message.size())) {
        std::cerr << "Failed to send acknowledgment: " << net::lastErrorString() << std::endl;
    } else {
        std::cout << "Sent acknowledgment: " << message << std::endl;
    }
}

void ServerFile::closeConnection()
{
    net::closeSocket(clientSocket);
    clientSocket = NET_INVALID_SOCKET;
}

void ServerFile::receiveFile(const std::string &outputFilePath) {
    std::ofstream file(outputFilePath, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open output file: " + outputFilePath);
    }

    char buffer[4096];
    while (true) {
#if defined(_WIN32)
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
#else
        ssize_t bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
#endif
        if (bytesReceived == 0) {
            break;
        }
        if (bytesReceived < 0) {
            throw std::runtime_error("Failed to receive file data: " + net::lastErrorString());
        }
        file.write(buffer, bytesReceived);
    }
    std::cout << "File received and saved as: " << outputFilePath << std::endl;

    sendAcknowledgment("File received successfully: " + outputFilePath);
}

void ServerFile::receiveFiles(const std::string& outputDirectory) {
    while (true) {
        uint64_t relativePathSize = 0;
        if (!net::recvUint64(clientSocket, relativePathSize)) {
            std::cerr << "Error or connection closed while receiving relative path size" << std::endl;
            break;
        }
        if (relativePathSize == 0) {
            std::cout << "End-of-transmission signal received. Closing connection." << std::endl;
            break;
        }

        std::vector<char> relativePathBuffer(relativePathSize);
        if (!net::recvAll(clientSocket, relativePathBuffer.data(), relativePathSize)) {
            std::cerr << "Error or connection closed while receiving relative path" << std::endl;
            break;
        }
        std::string wirePath(relativePathBuffer.data(), relativePathSize);
        std::cout << "Receiving file: " << wirePath << std::endl;

        uint64_t fileSize = 0;
        if (!net::recvUint64(clientSocket, fileSize)) {
            std::cerr << "Failed to receive file size" << std::endl;
            break;
        }

        // Validate the path before touching the filesystem. Even on a reject we
        // must still drain fileSize bytes so the stream stays aligned.
        bool safe = isSafeRelativePath(wirePath);
        if (!safe) {
            std::cerr << "Rejected unsafe path: " << wirePath << std::endl;
        }

        std::string localPath = from_portable_path(wirePath);
        std::string fullFilePath = (fs::path(outputDirectory) / localPath).string();

        std::ofstream outFile;
        if (safe) {
            create_directories_from_path(fullFilePath);
            outFile.open(fullFilePath, std::ios::binary);
            if (!outFile.is_open()) {
                std::cerr << "Failed to open file for writing: " << wirePath << std::endl;
                safe = false; // fall through to draining the bytes
            }
        }

        // Read exactly fileSize bytes, clamping each recv to the bytes still
        // expected. The previous code read up to a full buffer regardless of
        // remaining size, so the tail of one file swallowed the next file's
        // header and corrupted multi-file transfers.
        uint64_t totalBytesReceived = 0;
        char fileBuffer[4096];
        bool streamOk = true;
        while (totalBytesReceived < fileSize) {
            uint64_t remaining = fileSize - totalBytesReceived;
            size_t toRead = static_cast<size_t>(
                std::min<uint64_t>(remaining, sizeof(fileBuffer)));
#if defined(_WIN32)
            int bytesReceived = recv(clientSocket, fileBuffer, static_cast<int>(toRead), 0);
#else
            ssize_t bytesReceived = recv(clientSocket, fileBuffer, toRead, 0);
#endif
            if (bytesReceived <= 0) {
                std::cerr << "Error receiving file data or connection closed" << std::endl;
                streamOk = false;
                break;
            }
            if (safe && outFile.is_open()) {
                outFile.write(fileBuffer, bytesReceived);
            }
            totalBytesReceived += static_cast<uint64_t>(bytesReceived);
        }

        if (outFile.is_open()) {
            outFile.close();
        }

        if (!streamOk) {
            // The stream is no longer aligned; abort to avoid corrupting the rest.
            break;
        }

        if (safe) {
            std::cout << "File received and saved as: " << fullFilePath << std::endl;
            sendAcknowledgment("File " + wirePath + " received successfully");
        } else {
            sendAcknowledgment("File " + wirePath + " rejected by server");
        }
    }
    shutdownConnection();
}

void ServerFile::shutdownConnection() {
    if (clientSocket == NET_INVALID_SOCKET) return;
#if defined(_WIN32)
    shutdown(clientSocket, SD_BOTH);
#else
    shutdown(clientSocket, SHUT_RDWR);
#endif
    net::closeSocket(clientSocket);
    clientSocket = NET_INVALID_SOCKET;
    std::cout << "Connection closed gracefully" << std::endl;
}

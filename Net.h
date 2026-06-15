#ifndef NET_H
#define NET_H

// Cross-platform socket compatibility layer (Windows / Linux / macOS).
//
// Windows uses Winsock2 (SOCKET handles, closesocket, WSAStartup) while
// Linux/macOS use POSIX sockets (int fds, close). This header papers over
// those differences and adds reliable, length-correct send/recv helpers plus
// endian-safe integer framing so the wire format is identical on every OS.

#include <cstdint>
#include <string>
#include <stdexcept>

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #pragma comment(lib, "Ws2_32.lib")

  using socket_t = SOCKET;
  #define NET_INVALID_SOCKET INVALID_SOCKET
#else
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <arpa/inet.h>
  #include <unistd.h>
  #include <cstring>
  #include <cerrno>

  using socket_t = int;
  #define NET_INVALID_SOCKET (-1)
#endif

namespace net {

// On Linux/macOS, writing to a socket whose peer has closed raises SIGPIPE,
// which terminates the process by default. We prefer MSG_NOSIGNAL on send;
// where it is unavailable (notably macOS) we fall back to SO_NOSIGPIPE in
// initSocketLibrary-adjacent setup. Define a portable send flag here.
#if defined(MSG_NOSIGNAL)
  static const int kSendFlags = MSG_NOSIGNAL;
#else
  static const int kSendFlags = 0;
#endif

// Initialize the socket library. No-op on POSIX; calls WSAStartup on Windows.
// Safe to call multiple times. Throws std::runtime_error on failure.
inline void initSocketLibrary() {
#if defined(_WIN32)
    static bool initialized = false;
    if (!initialized) {
        WSADATA wsaData;
        int rc = WSAStartup(MAKEWORD(2, 2), &wsaData);
        if (rc != 0) {
            throw std::runtime_error("WSAStartup failed with code " + std::to_string(rc));
        }
        initialized = true;
    }
#endif
}

// Close a socket handle in a platform-correct way.
inline void closeSocket(socket_t sock) {
    if (sock == NET_INVALID_SOCKET) return;
#if defined(_WIN32)
    closesocket(sock);
#else
    ::close(sock);
#endif
}

// Suppress SIGPIPE for a connected socket on platforms that use SO_NOSIGPIPE
// (macOS / BSD) instead of the per-call MSG_NOSIGNAL flag.
inline void suppressSigPipe(socket_t sock) {
#if defined(SO_NOSIGPIPE)
    int on = 1;
    setsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#else
    (void)sock;
#endif
}

// Human-readable string for the last socket error.
inline std::string lastErrorString() {
#if defined(_WIN32)
    return "socket error code " + std::to_string(WSAGetLastError());
#else
    return std::string(std::strerror(errno));
#endif
}

// Send the entire buffer, looping until all bytes are written or an error
// occurs. Plain send() may transmit fewer bytes than requested. Returns true
// on success.
inline bool sendAll(socket_t sock, const void* data, size_t length) {
    const char* ptr = static_cast<const char*>(data);
    size_t remaining = length;
    while (remaining > 0) {
#if defined(_WIN32)
        int chunk = ::send(sock, ptr, static_cast<int>(remaining), kSendFlags);
#else
        ssize_t chunk = ::send(sock, ptr, remaining, kSendFlags);
#endif
        if (chunk <= 0) {
            return false;
        }
        ptr += chunk;
        remaining -= static_cast<size_t>(chunk);
    }
    return true;
}

// Receive exactly `length` bytes, looping until the buffer is full. Returns
// true on success; false if the peer closed early or an error occurred.
inline bool recvAll(socket_t sock, void* data, size_t length) {
    char* ptr = static_cast<char*>(data);
    size_t remaining = length;
    while (remaining > 0) {
#if defined(_WIN32)
        int chunk = ::recv(sock, ptr, static_cast<int>(remaining), 0);
#else
        ssize_t chunk = ::recv(sock, ptr, remaining, 0);
#endif
        if (chunk <= 0) {
            return false;
        }
        ptr += chunk;
        remaining -= static_cast<size_t>(chunk);
    }
    return true;
}

// --- Endian-safe 64-bit framing -------------------------------------------
// Raw uint64_t bytes differ between big- and little-endian hosts. We always
// transmit little-endian on the wire and convert on each end.

inline void packUint64LE(uint64_t value, unsigned char out[8]) {
    for (int i = 0; i < 8; ++i) {
        out[i] = static_cast<unsigned char>((value >> (8 * i)) & 0xFF);
    }
}

inline uint64_t unpackUint64LE(const unsigned char in[8]) {
    uint64_t value = 0;
    for (int i = 0; i < 8; ++i) {
        value |= static_cast<uint64_t>(in[i]) << (8 * i);
    }
    return value;
}

// Send a uint64_t as 8 little-endian bytes.
inline bool sendUint64(socket_t sock, uint64_t value) {
    unsigned char buf[8];
    packUint64LE(value, buf);
    return sendAll(sock, buf, sizeof(buf));
}

// Receive a uint64_t from 8 little-endian bytes.
inline bool recvUint64(socket_t sock, uint64_t& value) {
    unsigned char buf[8];
    if (!recvAll(sock, buf, sizeof(buf))) {
        return false;
    }
    value = unpackUint64LE(buf);
    return true;
}

} // namespace net

#endif // NET_H

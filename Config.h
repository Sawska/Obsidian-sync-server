#ifndef CONFIG_H
#define CONFIG_H

// Runtime configuration via environment variables, with per-OS compile-time
// defaults as a fallback. Lets you point at a different vault / host / port
// without recompiling.
//
//   OBSIDIAN_VAULT   vault directory (default: OB_PATH for the platform)
//   SYNC_SERVER_IP   server IP the client connects to (default: 127.0.0.1)
//   SYNC_FILE_PORT   TCP port for file transfer       (default: 8080)
//   SYNC_HTTP_PORT   port for the Crow HTTP server    (default: 8081)

#include <cstdlib>
#include <string>
#include "SyncFileReader.h"

namespace config {

inline std::string getenvOr(const char* name, const std::string& fallback) {
    const char* v = std::getenv(name);
    return (v && *v) ? std::string(v) : fallback;
}

inline int getenvIntOr(const char* name, int fallback) {
    const char* v = std::getenv(name);
    if (v && *v) {
        int parsed = std::atoi(v);
        if (parsed > 0 && parsed <= 65535) {
            return parsed;
        }
    }
    return fallback;
}

inline std::string vaultPath() {
    return getenvOr("OBSIDIAN_VAULT", OB_PATH);
}

inline std::string serverIP() {
    return getenvOr("SYNC_SERVER_IP", "127.0.0.1");
}

inline int filePort() {
    return getenvIntOr("SYNC_FILE_PORT", 8080);
}

} // namespace config

#endif // CONFIG_H

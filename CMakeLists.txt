cmake_minimum_required(VERSION 3.10)
project(Obsidian_sync)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Crow is a header-only library. Point CROW_INCLUDE_DIR at its include dir if
# it lives somewhere non-standard; otherwise the common install locations and
# a vendored ./Crow/include are searched.
find_path(CROW_INCLUDE_DIR crow.h
    HINTS
        ${CROW_INCLUDE_DIR}
        ${CMAKE_SOURCE_DIR}/Crow/include
    PATHS
        /usr/local/include
        /usr/include
        /opt/homebrew/include
)

if(CROW_INCLUDE_DIR)
    include_directories(${CROW_INCLUDE_DIR})
else()
    message(WARNING "crow.h not found; set -DCROW_INCLUDE_DIR=/path/to/crow/include")
endif()

# Asio (Crow dependency) and other headers.
if(APPLE)
    include_directories("/opt/homebrew/include" "/usr/local/include")
elseif(UNIX)
    include_directories("/usr/local/include" "/usr/include")
endif()

add_executable(Obsidian_sync
    Server.cpp Server.h
    ServerFile.cpp ServerFile.h
    ClientFile.cpp ClientFile.h
    SyncFileReader.h SyncFileReader.cpp
    Net.h
    main.cpp
)

# Threads (Crow + std::thread).
find_package(Threads REQUIRED)
target_link_libraries(Obsidian_sync PRIVATE Threads::Threads)

# Winsock on Windows.
if(WIN32)
    target_link_libraries(Obsidian_sync PRIVATE ws2_32)
endif()

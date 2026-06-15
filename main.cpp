#include "Server.h"
#include "ClientFile.h"
#include "ServerFile.h"
#include "Config.h"
#include "Net.h"
#include <iostream>
#include <thread>
#include <string>

void runSyncServer() {
    try {
        Server server;
        std::cout << "Starting the sync server..." << std::endl;
        server.start_server();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void runFileServer(int port, const std::string& vault) {
    try {
        ServerFile serverFile(port);
        std::cout << "Receiving files on port " << port << " into: " << vault << std::endl;
        serverFile.acceptConnection();
        serverFile.receiveFiles(vault);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void runClient(const std::string& ip, int port, const std::string& dir) {
    try {
        Client client(ip, port);
        std::cout << "Sending files from: " << dir << std::endl;
        client.sendFiles(dir);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void printUsage(const char* prog) {
    std::cout <<
        "Usage:\n"
        "  " << prog << " serve [port]            Receive files into the vault\n"
        "  " << prog << " send [ip] [port] [dir]  Send a directory's files\n"
        "  " << prog << " http                    Run the Crow HTTP sync server\n"
        "  " << prog << "                         Interactive menu (no args)\n\n"
        "Config via environment variables (override compile-time defaults):\n"
        "  OBSIDIAN_VAULT  vault dir   (current: " << config::vaultPath() << ")\n"
        "  SYNC_SERVER_IP  server IP   (current: " << config::serverIP() << ")\n"
        "  SYNC_FILE_PORT  file port   (current: " << config::filePort() << ")\n"
        "  SYNC_HTTP_PORT  http port\n";
}

int runCli(int argc, char** argv) {
    std::string cmd = argv[1];

    if (cmd == "serve") {
        int port = (argc >= 3) ? std::atoi(argv[2]) : config::filePort();
        runFileServer(port, config::vaultPath());
        return 0;
    }
    if (cmd == "send") {
        std::string ip  = (argc >= 3) ? argv[2] : config::serverIP();
        int port        = (argc >= 4) ? std::atoi(argv[3]) : config::filePort();
        std::string dir = (argc >= 5) ? argv[4] : config::vaultPath();
        runClient(ip, port, dir);
        return 0;
    }
    if (cmd == "http") {
        runSyncServer();
        return 0;
    }

    printUsage(argv[0]);
    return (cmd == "-h" || cmd == "--help" || cmd == "help") ? 0 : 1;
}

int runInteractive() {
    int choice = 0;
    while (true) {
        std::cout << "\nPlease choose an option:" << std::endl;
        std::cout << "1) Run the sync server" << std::endl;
        std::cout << "2) Run the server to receive files" << std::endl;
        std::cout << "3) Run the client to send files" << std::endl;
        std::cout << "4) Exit" << std::endl;

        std::cin >> choice;

        if (std::cin.fail()) {
            std::cin.clear();
            std::cin.ignore(1000, '\n');
            std::cerr << "Invalid input. Please enter a number between 1 and 4." << std::endl;
            continue;
        }

        switch (choice) {
            case 1: {
                std::thread syncServerThread(runSyncServer);
                syncServerThread.detach();
                break;
            }
            case 2: {
                int port = config::filePort();
                std::cout << "Enter the port number to start the server [" << port << "]: ";
                std::cin >> port;
                runFileServer(port, config::vaultPath());
                break;
            }
            case 3: {
                std::string serverIP = config::serverIP();
                int port = config::filePort();
                std::string directoryPath;

                std::cout << "Enter the server IP address [" << serverIP << "]: ";
                std::cin >> serverIP;

                std::cout << "Enter the port number [" << port << "]: ";
                std::cin >> port;

                std::cin.ignore();

                std::cout << "Enter the directory path to send files [" << config::vaultPath() << "]: ";
                std::getline(std::cin, directoryPath);
                if (directoryPath.empty()) {
                    directoryPath = config::vaultPath();
                }

                runClient(serverIP, port, directoryPath);
                break;
            }
            case 4:
                std::cout << "Exiting the program. Goodbye!" << std::endl;
                return 0;
            default:
                std::cerr << "Invalid option. Please enter a number between 1 and 4." << std::endl;
        }
    }
}

int main(int argc, char** argv) {
    // Ensure the socket library is ready (WSAStartup on Windows) even before
    // any Client/ServerFile is constructed.
    net::initSocketLibrary();

    std::cout << "Welcome to the Obsidian Sync program" << std::endl;

    if (argc >= 2) {
        return runCli(argc, argv);
    }
    return runInteractive();
}

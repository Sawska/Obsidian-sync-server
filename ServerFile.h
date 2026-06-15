#ifndef SERVERFILE_H
#define SERVERFILE_H

#include <iostream>
#include <stdexcept>
#include <string>
#include <fstream>
#include "Net.h"
#include "SyncFileReader.h"

class ServerFile {
private:
    socket_t serverSocket;
    socket_t clientSocket;
    sockaddr_in serverAddress;

public:
    ServerFile(int port = 8080);
    ~ServerFile();
    void acceptConnection();
    std::string receiveData();
    void closeConnection();
    void receiveFile(const std::string &outputFilePath);
    void receiveFiles(const std::string& outputDirectory);
    void shutdownConnection();
    void sendAcknowledgment(const std::string &message);
};

#endif //SERVERFILE_H

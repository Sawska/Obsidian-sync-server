#ifndef CLIENTFILE_H
#define CLIENTFILE_H

#include <iostream>
#include <stdexcept>
#include <string>
#include <fstream>
#include "Net.h"
#include "SyncFileReader.h"
#include <filesystem>

class Client {
private:
    socket_t clientSocket;
    sockaddr_in serverAdrress;
public:
    Client(const std::string& serverIP, int port);
    ~Client();
    void sendMessage(const std::string& message);
    void sendFile(const std::string &filePath);
    void sendFiles(const std::string& directoryPath);
    void shutdownConnection();
    void receiveAcknowledgment();
};

#endif //CLIENTFILE_H

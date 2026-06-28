#ifndef TR69D_CONNECTION_REQUEST_SERVER_H
#define TR69D_CONNECTION_REQUEST_SERVER_H

#include "Config.h"

#include <atomic>
#include <thread>

class ConnectionRequestServer {
public:
    explicit ConnectionRequestServer(const Config &cfg);
    ~ConnectionRequestServer();

    bool start();
    void stop();

    ConnectionRequestServer(const ConnectionRequestServer &) = delete;
    ConnectionRequestServer &operator=(const ConnectionRequestServer &) = delete;

private:
    Config config;
    int listenFd = -1;
    std::atomic<bool> running{false};
    std::atomic<bool> sessionRunning{false};
    std::thread worker;

    void runLoop();
    void handleClient(int clientFd);
    void triggerConnectionRequestSession();
};

#endif

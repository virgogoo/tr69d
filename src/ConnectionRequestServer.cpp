#include "ConnectionRequestServer.h"
#include "Cwmp.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <syslog.h>
#include <string>
#include <unistd.h>

ConnectionRequestServer::ConnectionRequestServer(const Config &cfg)
    : config(cfg)
{
}

ConnectionRequestServer::~ConnectionRequestServer()
{
    stop();
}

// open server socket and listen for incoming connection request from ACS, bind and listen on all interfaces 0.0.0.0
bool ConnectionRequestServer::start()
{
    if (running.load()) {
        return true;
    }

    listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd < 0) {
        syslog(LOG_ERR, "ConnectionRequest socket failed: %s", strerror(errno));
        return false;
    }

    int yes = 1;
    setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(config.connectionRequestPort));

    if (bind(listenFd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) < 0) {
        syslog(LOG_ERR,
               "ConnectionRequest bind 0.0.0.0:%d failed: %s",
               config.connectionRequestPort,
               strerror(errno));
        close(listenFd);
        listenFd = -1;
        return false;
    }

    if (listen(listenFd, 8) < 0) {
        syslog(LOG_ERR, "ConnectionRequest listen failed: %s", strerror(errno));
        close(listenFd);
        listenFd = -1;
        return false;
    }

    running.store(true);
    worker = std::thread(&ConnectionRequestServer::runLoop, this);

    syslog(LOG_INFO,
           "ConnectionRequest server listening on 0.0.0.0:%d",
           config.connectionRequestPort);

    return true;
}

void ConnectionRequestServer::stop()
{
    if (!running.exchange(false)) {
        return;
    }

    if (listenFd >= 0) {
        shutdown(listenFd, SHUT_RDWR);
        close(listenFd);
        listenFd = -1;
    }

    if (worker.joinable()) {
        worker.join();
    }
}

void ConnectionRequestServer::runLoop()
{
    while (running.load()) {
        struct sockaddr_in peer;
        socklen_t peerLen = sizeof(peer);

        int clientFd = accept(listenFd,
                              reinterpret_cast<struct sockaddr *>(&peer),
                              &peerLen);
        if (clientFd < 0) {
            if (running.load()) {
                syslog(LOG_WARNING,
                       "ConnectionRequest accept failed: %s",
                       strerror(errno));
            }
            continue;
        }

        handleClient(clientFd);
        close(clientFd);
    }
}

void ConnectionRequestServer::handleClient(int clientFd)
{
    char buffer[2048];
    ssize_t n = recv(clientFd, buffer, sizeof(buffer) - 1, 0);
    if (n <= 0) {
        return;
    }

    buffer[n] = '\0';

    std::string request(buffer);
    size_t lineEnd = request.find("\r\n");
    if (lineEnd == std::string::npos) {
        lineEnd = request.find('\n');
    }
    std::string requestLine = request.substr(0, lineEnd);
    syslog(LOG_INFO, "ConnectionRequest received: %s", requestLine.c_str());

    const char *body = "Connection Request accepted\n";
    char response[512];
    int len = std::snprintf(response,
                            sizeof(response),
                            "HTTP/1.1 200 OK\r\n"
                            "Content-Type: text/plain\r\n"
                            "Content-Length: %zu\r\n"
                            "Connection: close\r\n"
                            "\r\n"
                            "%s",
                            std::strlen(body),
                            body);

    send(clientFd, response, static_cast<size_t>(len), MSG_NOSIGNAL);

    triggerConnectionRequestSession();
}

void ConnectionRequestServer::triggerConnectionRequestSession()
{
    bool expected = false;
    if (!sessionRunning.compare_exchange_strong(expected, true)) {
        syslog(LOG_INFO,
               "ConnectionRequest ignored because a CWMP session is already running");
        return;
    }

    std::thread([this]() {
        syslog(LOG_INFO, "Start CWMP session by 6 CONNECTION REQUEST");

        Config latestConfig;
        if (!latestConfig.load()) {
            syslog(LOG_ERR,
                   "Failed to reload config for ConnectionRequest session, reuse startup config");
            latestConfig = config;
        }

        CwmpSession session(latestConfig);
        session.run("6 CONNECTION REQUEST");

        sessionRunning.store(false);
    }).detach();
}

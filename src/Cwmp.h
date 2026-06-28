#ifndef TR69D_CWMP_SESSION_H
#define TR69D_CWMP_SESSION_H

#include "Config.h"

#include <string>
#include <vector>

class CwmpSession {
public:
    explicit CwmpSession(Config &cfg);

    bool run(const std::string &eventCode);
    bool run(const std::vector<std::string> &eventCodes);

private:
    Config &config;

    bool sendRpcResponse(const std::string &responseXml,
                         const char *logName,
                         class HttpClient &http,
                         struct HttpResponse &response);
};

#endif

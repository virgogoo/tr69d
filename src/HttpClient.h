#ifndef TR69D_HTTP_CLIENT_H
#define TR69D_HTTP_CLIENT_H

#include <curl/curl.h>
#include <string>

struct HttpResponse {
    long statusCode = 0;
    std::string body;
};

class HttpClient {
public:
    HttpClient();
    ~HttpClient();

    bool post(const std::string &url,
              const std::string &username,
              const std::string &password,
              const std::string &body,
              HttpResponse &response);

    HttpClient(const HttpClient &) = delete;
    HttpClient &operator=(const HttpClient &) = delete;

private:
    CURL *curl = nullptr;
    struct curl_slist *headers = nullptr;
};

#endif
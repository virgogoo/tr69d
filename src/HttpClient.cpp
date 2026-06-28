#include "HttpClient.h"

#include <syslog.h>
#include <cstring>

static size_t writeCallback(char *ptr, size_t size, size_t nmemb, void *userdata)
{
    size_t realSize = size * nmemb;

    if (!userdata || !ptr) {
        return 0;
    }

    std::string *buffer = static_cast<std::string *>(userdata);

    try {
        buffer->append(ptr, realSize);
    } catch (...) {
        return 0;
    }

    return realSize;
}

HttpClient::HttpClient()
{
    curl = curl_easy_init();
    if (!curl) {
        syslog(LOG_ERR, "curl_easy_init failed");
        return;
    }

    headers = curl_slist_append(headers, "Content-Type: text/xml; charset=\"utf-8\"");
    headers = curl_slist_append(headers, "SOAPAction: \"\"");

    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);

    curl_easy_setopt(curl, CURLOPT_COOKIEFILE, "");

    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);

    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
}

HttpClient::~HttpClient()
{
    if (headers) {
        curl_slist_free_all(headers);
        headers = nullptr;
    }

    if (curl) {
        curl_easy_cleanup(curl);
        curl = nullptr;
    }
}

bool HttpClient::post(const std::string &url,
                      const std::string &username,
                      const std::string &password,
                      const std::string &body,
                      HttpResponse &response)
{
    if (!curl) {
        syslog(LOG_ERR, "HTTP client not initialized");
        return false;
    }

    response.statusCode = 0;
    response.body.clear();

    char errorBuffer[CURL_ERROR_SIZE] = {0};

    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);

    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response.body);
    curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);
    curl_easy_setopt(curl, CURLOPT_FRESH_CONNECT, 0L);
    curl_easy_setopt(curl, CURLOPT_FORBID_REUSE, 0L);

    // Set HTTP authentication if username is provided, otherwise disable authentication
    if (!username.empty()) {
        std::string userpwd = username + ":" + password;
        curl_easy_setopt(curl, CURLOPT_HTTPAUTH, CURLAUTH_ANY);
        curl_easy_setopt(curl, CURLOPT_USERPWD, userpwd.c_str());
    } else {
        curl_easy_setopt(curl, CURLOPT_HTTPAUTH, 0L);
        curl_easy_setopt(curl, CURLOPT_USERPWD, nullptr);
    }

    syslog(LOG_INFO, "HTTP POST to ACS: %s, body_len=%lu",
           url.c_str(),
           static_cast<unsigned long>(body.size()));

    CURLcode res = curl_easy_perform(curl);
    if (res != CURLE_OK) {
        syslog(LOG_ERR,
               "curl_easy_perform failed: code=%d, msg=%s, detail=%s",
               static_cast<int>(res),
               curl_easy_strerror(res),
               errorBuffer[0] ? errorBuffer : "no detail");

        return false;
    }

    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response.statusCode);

    syslog(LOG_INFO, "HTTP response status=%ld, body_len=%lu",
           response.statusCode,
           static_cast<unsigned long>(response.body.size()));

    return true;
}
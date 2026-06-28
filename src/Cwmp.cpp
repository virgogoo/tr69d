#include "Cwmp.h"
#include "HttpClient.h"
#include "Soap.h"
#include "Datamodel.h"

#include <algorithm>
#include <cctype>
#include <syslog.h>

CwmpSession::CwmpSession(Config &cfg)
    : config(cfg)
{
}

static std::string toLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static bool isSensitiveParameter(const std::string &name)
{
    std::string lower = toLower(name);
    return lower.find("password") != std::string::npos ||
           lower.find("secret") != std::string::npos ||
           lower.find("key") != std::string::npos;
}

static const char *safeValue(const std::string &name, const std::string &value)
{
    (void)value;
    if (isSensitiveParameter(name)) {
        return "****";
    }
    return nullptr;
}

static std::string formatValueForLog(const std::string &name, const std::string &value)
{
    const char *masked = safeValue(name, value);
    if (masked) {
        return masked;
    }
    return value;
}

static void logBodyChunks(const std::string &label, const std::string &body)
{
    syslog(LOG_INFO, "%s len=%lu",
           label.c_str(),
           static_cast<unsigned long>(body.size()));

    for (size_t i = 0; i < body.size(); i += 300) {
        syslog(LOG_INFO,
               "%s chunk[%lu]: %.300s",
               label.c_str(),
               static_cast<unsigned long>(i),
               body.c_str() + i);
    }
}

static void logBodySummary(const std::string &label, const std::string &body)
{
    syslog(LOG_INFO, "%s len=%lu",
           label.c_str(),
           static_cast<unsigned long>(body.size()));
}

static void logBodyDebug(const Config &config,
                         const std::string &label,
                         const std::string &body)
{
    if (config.debugSoap) {
        logBodyChunks(label, body);
    } else {
        logBodySummary(label, body);
    }
}

static bool isSessionFinished(const HttpResponse &resp)
{
    return resp.statusCode == 204 || resp.body.empty();
}

static bool isHttpOkOrNoContent(const HttpResponse &resp)
{
    return resp.statusCode == 200 || resp.statusCode == 204;
}

bool CwmpSession::sendRpcResponse(const std::string &responseXml,
                                  const char *logName,
                                  HttpClient &http,
                                  HttpResponse &response)
{
    syslog(LOG_INFO, "Send %s, len=%lu",
           logName,
           static_cast<unsigned long>(responseXml.size()));

    if (config.debugSoap) {
        logBodyChunks(logName, responseXml);
    }

    if (!http.post(config.acsUrl,
                   config.username,
                   config.password,
                   responseXml,
                   response)) {
        syslog(LOG_ERR, "%s POST failed", logName);
        return false;
    }

    syslog(LOG_INFO, "%s HTTP status=%ld, body_len=%lu",
           logName,
           response.statusCode,
           static_cast<unsigned long>(response.body.size()));

    return true;
}

bool CwmpSession::run(const std::string &eventCode)
{
    return run(std::vector<std::string>{eventCode});
}

bool CwmpSession::run(const std::vector<std::string> &eventCodes)
{
    HttpClient http;
    HttpResponse informResp;
    DataModel dataModel(config);

    std::string informXml = SoapBuilder::buildInform(config, eventCodes);

    for (const auto &eventCode : eventCodes) {
        syslog(LOG_INFO, "Send Inform event=%s", eventCode.c_str());
    }

    logBodyDebug(config, "Inform XML", informXml);

    if (!http.post(config.acsUrl,
                   config.username,
                   config.password,
                   informXml,
                   informResp)) {
        syslog(LOG_ERR, "Inform POST failed");
        return false;
    }

    syslog(LOG_INFO, "Inform response status=%ld, body_len=%lu",
           informResp.statusCode,
           static_cast<unsigned long>(informResp.body.size()));

    if (config.debugSoap && !informResp.body.empty()) {
        logBodyChunks("Inform response body", informResp.body);
    }

    if (informResp.statusCode != 200) {
        return false;
    }

    /*
    CWMP session loop.
     After the CPE sends an RPC response, ACS may immediately return:
     - HTTP 204 / empty body: the CWMP session is finished.
     - HTTP 200 with SOAP body: another ACS RPC is already available.
     */
    HttpResponse acsResp;
    bool havePendingAcsResp = false;

    while (true) {
        if (!havePendingAcsResp) {
            syslog(LOG_INFO, "Send empty POST to ACS");

            if (!http.post(config.acsUrl,
                           config.username,
                           config.password,
                           "",
                           acsResp)) {
                syslog(LOG_ERR, "Empty POST failed");
                return false;
            }

            syslog(LOG_INFO, "ACS response after empty POST status=%ld, body_len=%lu",
                   acsResp.statusCode,
                   static_cast<unsigned long>(acsResp.body.size()));
        } else {
            havePendingAcsResp = false;
            syslog(LOG_INFO, "Process ACS RPC returned directly after previous RPC response");
        }

        if (isSessionFinished(acsResp)) {
            syslog(LOG_INFO, "CWMP session finished: ACS returned empty response");
            return true;
        }

        if (acsResp.statusCode != 200) {
            if (config.debugSoap) {
                logBodyChunks("Unexpected ACS response body", acsResp.body);
            } else {
                syslog(LOG_ERR, "Unexpected ACS response body preview: %.200s",
                       acsResp.body.c_str());
            }
            syslog(LOG_ERR, "Unexpected ACS HTTP status=%ld", acsResp.statusCode);
            return false;
        }

        if (config.debugSoap) {
            logBodyChunks("ACS RPC body", acsResp.body);
        } else {
            logBodySummary("ACS RPC body", acsResp.body);
        }

        std::string method = SoapBuilder::detectRpcMethod(acsResp.body);
        syslog(LOG_INFO, "ACS RPC detected: %s",
               method.empty() ? "UNKNOWN" : method.c_str());

        std::string responseXml;
        const char *responseLogName = nullptr;

        if (method == "GetRPCMethods") {
            std::string id = SoapBuilder::extractCwmpId(acsResp.body);
            responseXml = SoapBuilder::buildGetRPCMethodsResponse(id);
            responseLogName = "GetRPCMethodsResponse";
        } else if (method == "GetParameterNames") {
            std::string id = SoapBuilder::extractCwmpId(acsResp.body);
            std::vector<ParameterValue> allParams = dataModel.getAllParameters();
            syslog(LOG_INFO, "GetParameterNames response count=%lu",
                   static_cast<unsigned long>(allParams.size()));
            responseXml = SoapBuilder::buildGetParameterNamesResponse(id, allParams);
            responseLogName = "GetParameterNamesResponse";
        } else if (method == "GetParameterValues") {
            std::string id = SoapBuilder::extractCwmpId(acsResp.body);
            std::vector<std::string> requestedNames = SoapBuilder::extractParameterNames(acsResp.body);

            syslog(LOG_INFO, "GetParameterValues request count=%lu",
                   static_cast<unsigned long>(requestedNames.size()));

            std::vector<ParameterValue> values;

            for (const auto &name : requestedNames) {
                ParameterValue value;

                if (dataModel.getParameterValue(name, value)) {
                    syslog(LOG_INFO,
                           "GetParameterValues item: name=%s, type=%s, value=%s",
                           value.name.c_str(),
                           value.type.c_str(),
                           formatValueForLog(value.name, value.value).c_str());
                    values.push_back(value);
                } else {
                    syslog(LOG_WARNING,
                           "GetParameterValues unsupported item: name=%s",
                           name.c_str());
                    values.push_back({name, "xsd:string", "", false, ""});
                }
            }

            responseXml = SoapBuilder::buildGetParameterValuesResponse(id, values);
            responseLogName = "GetParameterValuesResponse";
        } else if (method == "SetParameterValues") {
            std::string id = SoapBuilder::extractCwmpId(acsResp.body);
            std::vector<SetParameterValueStruct> requestedValues =
                SoapBuilder::extractSetParameterValues(acsResp.body);

            syslog(LOG_INFO, "SetParameterValues request count=%lu",
                   static_cast<unsigned long>(requestedValues.size()));

            bool allOk = true;
            int firstFaultCode = 9002;
            std::string firstFaultString = "Internal error";

            for (const auto &item : requestedValues) {
                syslog(LOG_INFO,
                       "SetParameterValues item: name=%s, value=%s",
                       item.name.c_str(),
                       formatValueForLog(item.name, item.value).c_str());

                SetParameterResult result = dataModel.setParameterValue(item.name, item.value);
                if (!result.success) {
                    allOk = false;
                    firstFaultCode = result.faultCode;
                    firstFaultString = result.faultString;

                    syslog(LOG_ERR,
                           "SetParameterValues failed: name=%s fault=%d msg=%s",
                           item.name.c_str(),
                           result.faultCode,
                           result.faultString.c_str());
                    break;
                }
            }

            if (allOk) {
                responseXml = SoapBuilder::buildSetParameterValuesResponse(id, 0);
            } else {
                responseXml = SoapBuilder::buildFaultResponse(id, firstFaultCode, firstFaultString);
            }
            responseLogName = "SetParameterValuesResponse";
        } else {
            syslog(LOG_ERR, "Unsupported ACS RPC received");
            return false;
        }

        HttpResponse rpcResp;
        if (!sendRpcResponse(responseXml, responseLogName, http, rpcResp)) {
            return false;
        }

        if (!isHttpOkOrNoContent(rpcResp)) {
            if (config.debugSoap) {
                logBodyChunks("Unexpected ACS response after RPC body", rpcResp.body);
            } else {
                syslog(LOG_ERR, "Unexpected ACS response after RPC preview: %.200s",
                       rpcResp.body.c_str());
            }
            syslog(LOG_ERR,
                   "Unexpected HTTP status after %s: %ld",
                   responseLogName,
                   rpcResp.statusCode);
            return false;
        }

        if (isSessionFinished(rpcResp)) {
            syslog(LOG_INFO,
                   "CWMP session finished after %s",
                   responseLogName);
            return true;
        }

        acsResp = rpcResp;
        havePendingAcsResp = true;
    }
}

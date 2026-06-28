#ifndef TR69D_SOAP_BUILDER_H
#define TR69D_SOAP_BUILDER_H

#include "Config.h"
#include "Datamodel.h"

#include <string>
#include <vector>

struct SetParameterValueStruct {
    std::string name;
    std::string value;
    std::string type;
};

class SoapBuilder {
public:
    static std::string buildInform(const Config &cfg,
                                   const std::vector<std::string> &eventCodes);
    static std::string buildInform(const Config &cfg,
                                   const std::string &eventCode);

    static std::string extractCwmpId(const std::string &xml);
    static std::string detectRpcMethod(const std::string &xml);

    static std::string buildGetRPCMethodsResponse(const std::string &id);

    static std::vector<std::string> extractParameterNames(const std::string &xml);
    static std::vector<SetParameterValueStruct> extractSetParameterValues(const std::string &xml);

    static std::string buildGetParameterNamesResponse(
        const std::string &id,
        const std::vector<ParameterValue> &params
    );

    static std::string buildGetParameterValuesResponse(
        const std::string &id,
        const std::vector<ParameterValue> &values
    );

    static std::string buildSetParameterValuesResponse(const std::string &id,
                                                       int status);

    static std::string buildFaultResponse(const std::string &id,
                                          int faultCode,
                                          const std::string &faultString);

private:
    static std::string currentTimeIso8601();
    static std::string xmlEscape(const std::string &input);
    static std::string xmlUnescape(const std::string &input);
    static std::string getTagText(const std::string &xml,
                                  const std::string &tagName,
                                  size_t from,
                                  size_t to);
};

#endif

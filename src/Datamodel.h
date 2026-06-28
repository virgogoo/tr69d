#ifndef TR69D_DATA_MODEL_H
#define TR69D_DATA_MODEL_H

#include "Config.h"

#include <string>
#include <vector>

struct ParameterValue {
    std::string name;
    std::string type;
    std::string value;
    bool writable;
    std::string uciOption;
};

struct SetParameterResult {
    std::string name;
    bool success = false;
    int faultCode = 0;
    std::string faultString;
};

class DataModel {
public:
    explicit DataModel(Config &cfg);

    bool getParameterValue(const std::string &name, ParameterValue &out) const;
    std::vector<ParameterValue> getAllParameters() const;

    SetParameterResult setParameterValue(const std::string &name,
                                         const std::string &value);

private:
    std::vector<ParameterValue> params;

    ParameterValue *findParameter(const std::string &name);
    const ParameterValue *findParameter(const std::string &name) const;

    bool validateValue(const ParameterValue &param,
                       const std::string &value,
                       std::string &normalized,
                       std::string &error) const;

    bool writeUciValue(const std::string &option,
                       const std::string &value) const;

    void updateRuntimeConfig(const std::string &option,
                             const std::string &value);

    Config &config;
};

#endif

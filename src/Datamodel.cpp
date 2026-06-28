#include "Datamodel.h"

#include <uci.h>
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <syslog.h>

static std::string maskIfSensitiveOption(const std::string &option,
                                         const std::string &value)
{
    std::string lower = option;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    if (lower.find("password") != std::string::npos ||
        lower.find("secret") != std::string::npos ||
        lower.find("key") != std::string::npos) {
        return "****";
    }

    return value;
}

DataModel::DataModel(Config &cfg)
    : config(cfg)
{
    std::string root = cfg.rootObject();

    params.push_back({root + "DeviceInfo.Manufacturer", "xsd:string", cfg.manufacturer, false, "manufacturer"});
    params.push_back({root + "DeviceInfo.ManufacturerOUI", "xsd:string", cfg.oui, false, "oui"});
    params.push_back({root + "DeviceInfo.ProductClass", "xsd:string", cfg.productClass, false, "product_class"});
    params.push_back({root + "DeviceInfo.SerialNumber", "xsd:string", cfg.serialNumber, false, "serial_number"});

    params.push_back({root + "ManagementServer.URL", "xsd:string", cfg.acsUrl, true, "acs_url"});
    params.push_back({root + "ManagementServer.Username", "xsd:string", cfg.username, true, "username"});
    params.push_back({root + "ManagementServer.Password", "xsd:string", "", true, "password"});

    params.push_back({root + "ManagementServer.PeriodicInformEnable", "xsd:boolean", cfg.periodicEnable ? "1" : "0", true, "periodic_enable"});
    params.push_back({root + "ManagementServer.PeriodicInformInterval", "xsd:unsignedInt", std::to_string(cfg.periodicInterval), true, "periodic_interval"});

    /* URL is read-only from ACS point of view. It must be valid/non-empty for GenieACS summon. */
    params.push_back({root + "ManagementServer.ConnectionRequestURL", "xsd:string", cfg.connectionRequestUrl, false, "connection_request_url"});
    params.push_back({root + "ManagementServer.ConnectionRequestUsername", "xsd:string", cfg.connectionRequestUsername, true, "connection_request_username"});
    params.push_back({root + "ManagementServer.ConnectionRequestPassword", "xsd:string", "", true, "connection_request_password"});
}

ParameterValue *DataModel::findParameter(const std::string &name)
{
    for (auto &param : params) {
        if (param.name == name) {
            return &param;
        }
    }
    return nullptr;
}

const ParameterValue *DataModel::findParameter(const std::string &name) const
{
    for (const auto &param : params) {
        if (param.name == name) {
            return &param;
        }
    }
    return nullptr;
}

bool DataModel::getParameterValue(const std::string &name, ParameterValue &out) const
{
    const ParameterValue *param = findParameter(name);
    if (!param) {
        return false;
    }

    out = *param;
    return true;
}

std::vector<ParameterValue> DataModel::getAllParameters() const
{
    return params;
}

bool DataModel::validateValue(const ParameterValue &param,
                              const std::string &value,
                              std::string &normalized,
                              std::string &error) const
{
    normalized = value;
    error.clear();

    if (param.type == "xsd:boolean") {
        if (value == "1" || value == "true" || value == "TRUE") {
            normalized = "1";
            return true;
        }
        if (value == "0" || value == "false" || value == "FALSE") {
            normalized = "0";
            return true;
        }
        error = "Invalid boolean value";
        return false;
    }

    if (param.type == "xsd:unsignedInt") {
        if (value.empty()) {
            error = "Empty unsigned integer value";
            return false;
        }

        char *end = nullptr;
        unsigned long n = std::strtoul(value.c_str(), &end, 10);
        if (!end || *end != '\0') {
            error = "Invalid unsigned integer value";
            return false;
        }

        normalized = std::to_string(n);
        return true;
    }

    return true;
}

bool DataModel::writeUciValue(const std::string &option,
                              const std::string &value) const
{
    if (option.empty()) {
        return true;
    }

    struct uci_context *ctx = uci_alloc_context();
    if (!ctx) {
        syslog(LOG_ERR, "Failed to allocate UCI context while setting %s", option.c_str());
        return false;
    }

    struct uci_ptr ptr;
    char path[512];

    /*
     * Use lookup path and ptr.value instead of "option=value" in the
     * lookup string. This is safer for values containing ':' '/' '@' etc.
     */
    std::snprintf(path, sizeof(path), "tr69d.main.%s", option.c_str());
    std::memset(&ptr, 0, sizeof(ptr));

    bool ok = false;

    if (uci_lookup_ptr(ctx, &ptr, path, true) == UCI_OK && ptr.s) {
        ptr.value = value.c_str();

        if (uci_set(ctx, &ptr) == UCI_OK &&
            ptr.p &&
            uci_commit(ctx, &ptr.p, false) == UCI_OK) {
            ok = true;
        }
    }

    if (ok) {
        syslog(LOG_INFO, "UCI write OK: tr69d.main.%s=%s",
               option.c_str(),
               maskIfSensitiveOption(option, value).c_str());
    } else {
        syslog(LOG_ERR, "UCI write FAILED: tr69d.main.%s=%s",
               option.c_str(),
               maskIfSensitiveOption(option, value).c_str());
    }

    uci_free_context(ctx);
    return ok;
}

void DataModel::updateRuntimeConfig(const std::string &option,
                                    const std::string &value)
{
    if (option == "acs_url") {
        config.acsUrl = value;
    } else if (option == "username") {
        config.username = value;
    } else if (option == "password") {
        config.password = value;
    } else if (option == "periodic_enable") {
        config.periodicEnable = (value == "1" || value == "true" || value == "TRUE");
    } else if (option == "periodic_interval") {
        config.periodicInterval = std::atoi(value.c_str());
    } else if (option == "connection_request_username") {
        config.connectionRequestUsername = value;
    } else if (option == "connection_request_password") {
        config.connectionRequestPassword = value;
    } else if (option == "connection_request_url") {
        config.connectionRequestUrl = value;
    }

    syslog(LOG_INFO, "Runtime config updated: %s=%s",
           option.c_str(),
           maskIfSensitiveOption(option, value).c_str());
}

SetParameterResult DataModel::setParameterValue(const std::string &name,
                                                const std::string &value)
{
    SetParameterResult result;
    result.name = name;

    ParameterValue *param = findParameter(name);
    if (!param) {
        result.faultCode = 9005;
        result.faultString = "Invalid parameter name";
        return result;
    }

    if (!param->writable) {
        result.faultCode = 9008;
        result.faultString = "Attempt to set a non-writable parameter";
        return result;
    }

    std::string normalized;
    std::string error;
    if (!validateValue(*param, value, normalized, error)) {
        result.faultCode = 9007;
        result.faultString = error;
        return result;
    }

    if (!writeUciValue(param->uciOption, normalized)) {
        result.faultCode = 9002;
        result.faultString = "Internal error while writing UCI";
        return result;
    }

    param->value = normalized;
    updateRuntimeConfig(param->uciOption, normalized);

    result.success = true;
    return result;
}

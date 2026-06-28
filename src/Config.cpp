#include "Config.h"

#include <uci.h>
#include <arpa/inet.h>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <ifaddrs.h>
#include <net/if.h>
#include <syslog.h>

static std::string getUciString(struct uci_context *ctx,
                                const char *option,
                                const std::string &defaultValue)
{
    struct uci_ptr ptr;
    char path[128];

    std::snprintf(path, sizeof(path), "tr69d.main.%s", option);
    std::memset(&ptr, 0, sizeof(ptr));

    if (uci_lookup_ptr(ctx, &ptr, path, true) == UCI_OK &&
        ptr.o &&
        ptr.o->v.string) {
        return ptr.o->v.string;
    }

    return defaultValue;
}

static int getUciInt(struct uci_context *ctx,
                     const char *option,
                     int defaultValue)
{
    std::string value = getUciString(ctx, option, "");
    if (value.empty()) {
        return defaultValue;
    }

    return std::atoi(value.c_str());
}

static bool setUciString(const char *option, const std::string &value)
{
    struct uci_context *ctx = uci_alloc_context();
    if (!ctx) {
        syslog(LOG_ERR, "Failed to allocate UCI context while setting %s", option);
        return false;
    }

    struct uci_ptr ptr;
    char path[512];
    std::snprintf(path, sizeof(path), "tr69d.main.%s=%s", option, value.c_str());
    std::memset(&ptr, 0, sizeof(ptr));

    bool ok = false;
    if (uci_lookup_ptr(ctx, &ptr, path, true) == UCI_OK &&
        uci_set(ctx, &ptr) == UCI_OK &&
        ptr.p &&
        uci_commit(ctx, &ptr.p, false) == UCI_OK) {
        ok = true;
    }

    if (!ok) {
        syslog(LOG_ERR, "Failed to write UCI tr69d.main.%s", option);
    }

    uci_free_context(ctx);
    return ok;
}

static bool getInterfaceIpv4(const std::string &ifname, std::string &ip)
{
    struct ifaddrs *ifaddr = nullptr;
    if (getifaddrs(&ifaddr) == -1) {
        return false;
    }

    bool found = false;

    for (struct ifaddrs *ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) {
            continue;
        }

        if (ifname != ifa->ifa_name) {
            continue;
        }

        char buf[INET_ADDRSTRLEN] = {0};
        struct sockaddr_in *sa = reinterpret_cast<struct sockaddr_in *>(ifa->ifa_addr);
        if (inet_ntop(AF_INET, &sa->sin_addr, buf, sizeof(buf))) {
            ip = buf;
            found = true;
            break;
        }
    }

    freeifaddrs(ifaddr);
    return found;
}

static bool getFirstNonLoopbackIpv4(std::string &ip)
{
    struct ifaddrs *ifaddr = nullptr;
    if (getifaddrs(&ifaddr) == -1) {
        return false;
    }

    bool found = false;

    for (struct ifaddrs *ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) {
            continue;
        }

        if (ifa->ifa_flags & IFF_LOOPBACK) {
            continue;
        }

        char buf[INET_ADDRSTRLEN] = {0};
        struct sockaddr_in *sa = reinterpret_cast<struct sockaddr_in *>(ifa->ifa_addr);
        if (inet_ntop(AF_INET, &sa->sin_addr, buf, sizeof(buf))) {
            ip = buf;
            found = true;
            break;
        }
    }

    freeifaddrs(ifaddr);
    return found;
}

std::string Config::buildDefaultConnectionRequestUrl() const
{
    std::string ip;

    if (!connectionRequestInterface.empty() &&
        getInterfaceIpv4(connectionRequestInterface, ip)) {
        return "http://" + ip + ":" + std::to_string(connectionRequestPort) + "/";
    }

    /* Common OpenWrt interface names. */
    const char *fallbackIfaces[] = {"br-lan", "eth0", "eth1", "wan", "lan"};
    for (const char *iface : fallbackIfaces) {
        if (getInterfaceIpv4(iface, ip)) {
            return "http://" + ip + ":" + std::to_string(connectionRequestPort) + "/";
        }
    }

    if (getFirstNonLoopbackIpv4(ip)) {
        return "http://" + ip + ":" + std::to_string(connectionRequestPort) + "/";
    }

    return "";
}

bool Config::load()
{
    struct uci_context *ctx = uci_alloc_context();
    if (!ctx) {
        syslog(LOG_ERR, "Failed to allocate UCI context");
        return false;
    }

    enabled = getUciInt(ctx, "enabled", enabled ? 1 : 0) != 0;
    acsUrl = getUciString(ctx, "acs_url", acsUrl);
    username = getUciString(ctx, "username", username);
    password = getUciString(ctx, "password", password);

    periodicEnable = getUciInt(ctx, "periodic_enable", periodicEnable ? 1 : 0) != 0;
    periodicInterval = getUciInt(ctx, "periodic_interval", periodicInterval);

    dataModel = getUciString(ctx, "data_model", dataModel);

    manufacturer = getUciString(ctx, "manufacturer", manufacturer);
    oui = getUciString(ctx, "oui", oui);
    productClass = getUciString(ctx, "product_class", productClass);
    serialNumber = getUciString(ctx, "serial_number", serialNumber);

    connectionRequestInterface = getUciString(ctx, "connection_request_interface", connectionRequestInterface);
    connectionRequestPort = getUciInt(ctx, "connection_request_port", connectionRequestPort);
    connectionRequestUrl = getUciString(ctx, "connection_request_url", connectionRequestUrl);
    connectionRequestUsername = getUciString(ctx, "connection_request_username", connectionRequestUsername);
    connectionRequestPassword = getUciString(ctx, "connection_request_password", connectionRequestPassword);

    bootstrapped = getUciInt(ctx, "bootstrapped", bootstrapped ? 1 : 0) != 0;
    debugSoap = getUciInt(ctx, "debug_soap", debugSoap ? 1 : 0) != 0;

    uci_free_context(ctx);

    if (connectionRequestUrl.empty()) {
        connectionRequestUrl = buildDefaultConnectionRequestUrl();
        if (connectionRequestUrl.empty()) {
            syslog(LOG_WARNING,
                   "ConnectionRequestURL is empty and cannot be auto-generated. "
                   "Set tr69d.main.connection_request_url manually.");
        } else {
            syslog(LOG_INFO,
                   "Auto-generated ConnectionRequestURL=%s",
                   connectionRequestUrl.c_str());
        }
    }

    return true;
}

void Config::print() const
{
    syslog(LOG_INFO, "Config enabled=%d", enabled ? 1 : 0);
    syslog(LOG_INFO, "Config acs_url=%s", acsUrl.c_str());
    syslog(LOG_INFO, "Config username=%s", username.c_str());
    syslog(LOG_INFO, "Config periodic_enable=%d", periodicEnable ? 1 : 0);
    syslog(LOG_INFO, "Config periodic_interval=%d", periodicInterval);
    syslog(LOG_INFO, "Config data_model=%s", dataModel.c_str());
    syslog(LOG_INFO, "Config manufacturer=%s", manufacturer.c_str());
    syslog(LOG_INFO, "Config oui=%s", oui.c_str());
    syslog(LOG_INFO, "Config product_class=%s", productClass.c_str());
    syslog(LOG_INFO, "Config serial_number=%s", serialNumber.c_str());
    syslog(LOG_INFO, "Config connection_request_url=%s", connectionRequestUrl.c_str());
    syslog(LOG_INFO, "Config connection_request_username=%s", connectionRequestUsername.c_str());
    syslog(LOG_INFO, "Config connection_request_interface=%s", connectionRequestInterface.c_str());
    syslog(LOG_INFO, "Config connection_request_port=%d", connectionRequestPort);
    syslog(LOG_INFO, "Config bootstrapped=%d", bootstrapped ? 1 : 0);
    syslog(LOG_INFO, "Config debug_soap=%d", debugSoap ? 1 : 0);
}

bool Config::markBootstrapped() const
{
    return setUciString("bootstrapped", "1");
}

std::string Config::rootObject() const
{
    return "Device.";
}

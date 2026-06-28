#ifndef TR69D_CONFIG_H
#define TR69D_CONFIG_H

#include <string>

class Config {
public:
    bool enabled = true;
    std::string acsUrl = "http://192.168.10.2:7547/";
    std::string username;
    std::string password;

    bool periodicEnable = true;
    int periodicInterval = 300;

    std::string dataModel = "tr181";

    std::string manufacturer = "NguyetOsu";
    std::string oui = "Mock_Project";
    std::string productClass = "OrangePiPCPlus";
    std::string serialNumber = "OPI001";

    /* ManagementServer / Connection Request parameters */
    std::string connectionRequestUrl;
    std::string connectionRequestUsername = "cpe";
    std::string connectionRequestPassword = "cpe";
    std::string connectionRequestInterface = "eth0";
    int connectionRequestPort = 7547;

    /* Local state: only send 0 BOOTSTRAP once unless user resets this flag */
    bool bootstrapped = false;

    /* Debug option: when enabled, log full SOAP XML chunks. Default is off. */
    bool debugSoap = false;

    bool load();
    void print() const;
    bool markBootstrapped() const;

    std::string rootObject() const;

private:
    std::string buildDefaultConnectionRequestUrl() const;
};

#endif

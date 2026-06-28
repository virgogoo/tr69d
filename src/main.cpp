#include "Config.h"
#include "Cwmp.h"
#include "ConnectionRequestServer.h"

#include <syslog.h>
#include <unistd.h>
#include <signal.h>
#include <vector>

int main()
{
    openlog("tr69d", LOG_PID | LOG_CONS, LOG_DAEMON);

    signal(SIGPIPE, SIG_IGN);

    syslog(LOG_INFO, "tr69d C++ started");

    Config cfg;

    if (!cfg.load()) {
        syslog(LOG_ERR, "Failed to load config");
        closelog();
        return 1;
    }

    cfg.print();

    if (!cfg.enabled) {
        syslog(LOG_INFO, "tr69d is disabled");
        closelog();
        return 0;
    }

    // start the connection request server before the frist session 
    ConnectionRequestServer crServer(cfg);
    if (!crServer.start()) {
        syslog(LOG_WARNING,
               "ConnectionRequest server did not start");
    }

    /*
     * First session after factory reset / migration / first ACS attach:
     * send both 0 BOOTSTRAP and 1 BOOT in the same Inform.
     * After one successful session, set tr69d.main.bootstrapped=1.
     */
    std::vector<std::string> firstEvents;
    if (!cfg.bootstrapped) {
        firstEvents.push_back("0 BOOTSTRAP");
        firstEvents.push_back("1 BOOT");
    } else {
        firstEvents.push_back("1 BOOT");
    }

    CwmpSession firstSession(cfg);
    bool firstOk = firstSession.run(firstEvents);

    if (firstOk && !cfg.bootstrapped) {
        if (cfg.markBootstrapped()) {
            syslog(LOG_INFO, "Marked device as bootstrapped");
        } else {
            syslog(LOG_WARNING, "Failed to mark device as bootstrapped");
        }
    }

    while (true) {
        Config loopCfg;
        if (!loopCfg.load()) {
            syslog(LOG_ERR, "Failed to reload config before periodic sleep, reuse startup config");
            loopCfg = cfg;
        }

        if (loopCfg.periodicEnable) {
            sleep(loopCfg.periodicInterval);
        } else {
            sleep(60);
        }

        if (!loopCfg.load()) {
            syslog(LOG_ERR, "Failed to reload config before periodic Inform, reuse previous config");
        }

        CwmpSession session(loopCfg);
        session.run("2 PERIODIC");
    }

    closelog();
    return 0;
}

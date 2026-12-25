// The frame of every ESCA service (SDD-01 §5.2).
//
//   esca::Service svc({"health", "vn.sparc.esca.Health1"}, argc, argv);
//   auto object = sdbus::createObject(svc.bus(), svc.objectPath());
//   ... add the vtable ...
//   svc.every(std::chrono::seconds(1), [&] { collect(); });
//   return svc.run();
//
// run() owns the bus name only after the objects exist, then sends READY=1.
// The systemd watchdog is pinged by a timer on the same event loop, so a
// blocked loop stops the pings. SIGTERM/SIGINT stop the loop; SIGHUP reloads
// the configuration. Everything (D-Bus handlers, timers) runs on one thread.
//
// Command line: --session (session bus, development), --config FILE,
// --log-level LEVEL. Unknown arguments are left in extraArgs().

#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <sdbus-c++/sdbus-c++.h>

#include "config.hpp"

namespace esca {

enum class ServiceState { Ok, Degraded, Failed };
const char *toString(ServiceState state);

class Service {
public:
    struct Identity {
        std::string name;    ///< short name: "health" → esca-healthd, /etc/esca/health.conf
        std::string busName; ///< "vn.sparc.esca.Health1"
    };

    Service(Identity identity, int argc, char **argv);
    ~Service();

    Service(const Service &) = delete;
    Service &operator=(const Service &) = delete;

    sdbus::IConnection &bus();
    const Config &config() const { return config_; }
    const Identity &identity() const { return identity_; }
    bool sessionBus() const { return session_; }
    const std::vector<std::string> &extraArgs() const { return extra_; }

    /// "/vn/sparc/esca/Health1" for "vn.sparc.esca.Health1".
    sdbus::ObjectPath objectPath() const;
    sdbus::InterfaceName interfaceName() const { return sdbus::InterfaceName { identity_.busName }; }

    /// Runs `fn` every `period` on the loop thread; the first run is after one period.
    void every(std::chrono::milliseconds period, std::function<void()> fn);

    /// Runs `fn` once after `delay` on the loop thread.
    void after(std::chrono::milliseconds delay, std::function<void()> fn);

    /// Calls `fn(revents)` on the loop thread when `fd` is ready for `events`
    /// (EPOLLIN, EPOLLOUT, ...). The fd stays owned by the caller.
    void watchFd(int fd, uint32_t events, std::function<void(uint32_t revents)> fn);

    /// Called with the new configuration on SIGHUP or reload(); returning
    /// false (with a message) keeps the old one.
    void onReload(std::function<bool(const Config &, std::string &error)> fn);

    /// Re-reads the configuration; false with `error` when it was rejected.
    bool reload(std::string &error);

    /// Reports this service's state to esca-healthd when it changes.
    void setState(ServiceState state, const std::string &reason = {});

    /// Enters the event loop; returns the exit code.
    int run();
    void stop(int exitCode = 0);

private:
    void reportState();
    struct Impl;
    Identity identity_;
    Config config_;
    bool session_ = false;
    std::string configFile_;
    std::vector<std::string> extra_;
    std::unique_ptr<Impl> impl_;
};

} // namespace esca

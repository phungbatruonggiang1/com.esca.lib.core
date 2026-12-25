#include "esca/core/service.hpp"

#include <csignal>
#include <cstring>
#include <list>
#include <stdexcept>

#include <systemd/sd-daemon.h>
#include <systemd/sd-event.h>

#include "esca/core/log.hpp"

namespace esca {

const char *toString(ServiceState state)
{
    switch (state) {
    case ServiceState::Ok: return "ok";
    case ServiceState::Degraded: return "degraded";
    case ServiceState::Failed: return "failed";
    }
    return "?";
}

namespace {

struct Timer {
    std::function<void()> fn;
    std::uint64_t periodUsec = 0; ///< 0 = one-shot
    sd_event_source *source = nullptr;
};

int onTimer(sd_event_source *source, uint64_t, void *userdata)
{
    auto *t = static_cast<Timer *>(userdata);
    try {
        t->fn();
    } catch (const std::exception &e) {
        ESCA_ERROR("timer: %s", e.what());
    }
    if (t->periodUsec) {
        sd_event_source_set_time_relative(source, t->periodUsec);
        sd_event_source_set_enabled(source, SD_EVENT_ONESHOT);
    }
    return 0;
}

struct FdWatch {
    std::function<void(uint32_t)> fn;
    sd_event_source *source = nullptr;
};

int onFd(sd_event_source *, int, uint32_t revents, void *userdata)
{
    auto *w = static_cast<FdWatch *>(userdata);
    try {
        w->fn(revents);
    } catch (const std::exception &e) {
        ESCA_ERROR("fd handler: %s", e.what());
    }
    return 0;
}

} // namespace

struct Service::Impl {
    std::unique_ptr<sdbus::IConnection> bus;
    sd_event *event = nullptr;
    std::list<Timer> timers;
    std::list<FdWatch> fds;
    std::function<bool(const Config &, std::string &)> reload;
    ServiceState state = ServiceState::Ok;
    std::string reason;
    bool stateKnown = false;
    int exitCode = 0;
    bool running = false;
    std::unique_ptr<sdbus::IProxy> busDaemon; ///< watches esca-healthd come and go
};

Service::Service(Identity identity, int argc, char **argv) : identity_(std::move(identity)), impl_(std::make_unique<Impl>())
{
    log::setService("esca-" + identity_.name + "d");
    std::string logLevel;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--session")
            session_ = true;
        else if (arg == "--config" && i + 1 < argc)
            configFile_ = argv[++i];
        else if (arg == "--log-level" && i + 1 < argc)
            logLevel = argv[++i];
        else
            extra_.push_back(arg);
    }
    config_ = Config::load(identity_.name, configFile_);
    if (logLevel.empty())
        logLevel = config_.get("log.level", "info");
    if (!log::setThreshold(logLevel))
        ESCA_WARN("unknown log level \"%s\"", logLevel.c_str());

    // Signals become events on the loop; they must be blocked before any
    // thread exists so that none of them receives them instead.
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGHUP);
    sigprocmask(SIG_BLOCK, &mask, nullptr);

    if (sd_event_new(&impl_->event) < 0)
        throw std::runtime_error("sd_event_new failed");
    impl_->bus = session_ ? sdbus::createSessionBusConnection() : sdbus::createSystemBusConnection();
}

Service::~Service()
{
    for (auto &t : impl_->timers)
        sd_event_source_unref(t.source);
    for (auto &w : impl_->fds)
        sd_event_source_unref(w.source);
    impl_->busDaemon.reset(); // proxies before the connection they use
    impl_->bus.reset();
    sd_event_unref(impl_->event);
}

sdbus::IConnection &Service::bus() { return *impl_->bus; }

sdbus::ObjectPath Service::objectPath() const
{
    std::string path = "/" + identity_.busName;
    for (char &c : path)
        if (c == '.')
            c = '/';
    return sdbus::ObjectPath { path };
}

void Service::every(std::chrono::milliseconds period, std::function<void()> fn)
{
    auto &t = impl_->timers.emplace_back();
    t.fn = std::move(fn);
    t.periodUsec = std::chrono::duration_cast<std::chrono::microseconds>(period).count();
    sd_event_add_time_relative(impl_->event, &t.source, CLOCK_MONOTONIC, t.periodUsec, 0, onTimer, &t);
}

void Service::after(std::chrono::milliseconds delay, std::function<void()> fn)
{
    auto &t = impl_->timers.emplace_back();
    t.fn = std::move(fn);
    sd_event_add_time_relative(impl_->event, &t.source, CLOCK_MONOTONIC,
                               std::chrono::duration_cast<std::chrono::microseconds>(delay).count(), 0, onTimer, &t);
}

void Service::watchFd(int fd, uint32_t events, std::function<void(uint32_t)> fn)
{
    auto &w = impl_->fds.emplace_back();
    w.fn = std::move(fn);
    if (sd_event_add_io(impl_->event, &w.source, fd, events, onFd, &w) < 0)
        throw std::runtime_error("cannot watch fd " + std::to_string(fd));
}

void Service::onReload(std::function<bool(const Config &, std::string &)> fn) { impl_->reload = std::move(fn); }

bool Service::reload(std::string &error)
{
    Config next;
    try {
        next = Config::load(identity_.name, configFile_);
    } catch (const std::exception &e) {
        error = e.what();
        return false;
    }
    if (impl_->reload && !impl_->reload(next, error))
        return false;
    config_ = std::move(next);
    return true;
}

void Service::setState(ServiceState state, const std::string &reason)
{
    if (impl_->stateKnown && state == impl_->state && reason == impl_->reason)
        return;
    impl_->state = state;
    impl_->reason = reason;
    impl_->stateKnown = true;
    sd_notifyf(0, "STATUS=%s%s%s", toString(state), reason.empty() ? "" : ": ", reason.c_str());
    reportState();
}

void Service::reportState()
{
    if (identity_.busName == "vn.sparc.esca.Health1" || !impl_->stateKnown)
        return; // healthd records its own state
    const ServiceState state = impl_->state;
    const std::string reason = impl_->reason;
    try {
        auto proxy = sdbus::createProxy(*impl_->bus, sdbus::ServiceName { "vn.sparc.esca.Health1" },
                                        sdbus::ObjectPath { "/vn/sparc/esca/Health1" });
        proxy->callMethod("ReportService")
            .onInterface("vn.sparc.esca.Health1")
            .withArguments("esca-" + identity_.name + "d", std::string(toString(state)), reason)
            .dontExpectReply();
    } catch (const sdbus::Error &e) {
        ESCA_DEBUG("cannot report state to esca-healthd: %s", e.getMessage().c_str());
    }
}

int Service::run()
{
    auto *self = this;
    sd_event_add_signal(impl_->event, nullptr, SIGTERM, [](sd_event_source *s, const signalfd_siginfo *, void *) {
        return sd_event_exit(sd_event_source_get_event(s), 0);
    }, nullptr);
    sd_event_add_signal(impl_->event, nullptr, SIGINT, [](sd_event_source *s, const signalfd_siginfo *, void *) {
        return sd_event_exit(sd_event_source_get_event(s), 0);
    }, nullptr);
    sd_event_add_signal(impl_->event, nullptr, SIGHUP, [](sd_event_source *, const signalfd_siginfo *, void *u) {
        auto *svc = static_cast<Service *>(u);
        std::string error;
        sd_notify(0, "RELOADING=1");
        if (svc->reload(error))
            ESCA_INFO("configuration reloaded");
        else
            ESCA_WARN("configuration kept: %s", error.c_str());
        sd_notify(0, "READY=1");
        return 0;
    }, self);

    // The watchdog is a timer on this loop: if the loop stops, so do the pings.
    uint64_t watchdogUsec = 0;
    if (sd_watchdog_enabled(0, &watchdogUsec) > 0 && watchdogUsec > 0)
        every(std::chrono::microseconds(watchdogUsec / 2) > std::chrono::milliseconds(1)
                  ? std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::microseconds(watchdogUsec / 2))
                  : std::chrono::milliseconds(1),
              [] { sd_notify(0, "WATCHDOG=1"); });

    impl_->bus->attachSdEventLoop(impl_->event);
    // A state reported before esca-healthd was on the bus is lost; report it
    // again whenever healthd (re)appears.
    impl_->busDaemon = sdbus::createProxy(*impl_->bus, sdbus::ServiceName { "org.freedesktop.DBus" },
                                          sdbus::ObjectPath { "/org/freedesktop/DBus" });
    impl_->busDaemon->uponSignal("NameOwnerChanged")
        .onInterface("org.freedesktop.DBus")
        .call([this](const std::string &name, const std::string &, const std::string &owner) {
            if (name == "vn.sparc.esca.Health1" && !owner.empty())
                reportState();
        });
    impl_->bus->requestName(sdbus::ServiceName { identity_.busName });
    sd_notify(0, "READY=1");
    if (!impl_->stateKnown)
        setState(ServiceState::Ok);
    ESCA_INFO("ready on %s (%s bus)", identity_.busName.c_str(), session_ ? "session" : "system");
    impl_->running = true;
    const int r = sd_event_loop(impl_->event);
    impl_->running = false;
    sd_notify(0, "STOPPING=1");
    ESCA_INFO("stopping");
    return r < 0 ? 1 : impl_->exitCode;
}

void Service::stop(int exitCode)
{
    impl_->exitCode = exitCode;
    sd_event_exit(impl_->event, exitCode);
}

} // namespace esca

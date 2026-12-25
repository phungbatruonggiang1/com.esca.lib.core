#include "esca/core/guard.hpp"

#include "esca/core/log.hpp"

namespace esca {
namespace {

const sdbus::ServiceName kGuard { "vn.sparc.esca.Guard1" };
const sdbus::ObjectPath kGuardPath { "/vn/sparc/esca/Guard1" };
constexpr const char *kGuardInterface = "vn.sparc.esca.Guard1";

} // namespace

GuardClient::GuardClient(sdbus::IConnection &bus, std::chrono::milliseconds timeout)
    : proxy_(sdbus::createProxy(bus, kGuard, kGuardPath)), timeout_(timeout)
{
}

GuardClient::~GuardClient() = default;

Decision GuardClient::check(const std::string &caller, const std::string &action, const std::string &target,
                            const std::map<std::string, sdbus::Variant> &args)
{
    Decision d;
    std::string decision;
    try {
        proxy_->callMethod("RequestAction")
            .onInterface(kGuardInterface)
            .withTimeout(timeout_)
            .withArguments(caller, action, target, args)
            .storeResultsTo(decision, d.reason, d.token);
    } catch (const sdbus::Error &e) {
        // Fail closed: no guard, no write.
        d.kind = Decision::Kind::Deny;
        d.reason = "guard unavailable: " + e.getMessage();
        ESCA_WARN("%s %s %s denied: %s", caller.c_str(), action.c_str(), target.c_str(), d.reason.c_str());
        return d;
    }
    d.kind = decision == "allow" ? Decision::Kind::Allow
             : decision == "confirm" ? Decision::Kind::Confirm
                                     : Decision::Kind::Deny;
    return d;
}

LevelWatcher::LevelWatcher(sdbus::IConnection &bus, Callback callback)
    : proxy_(sdbus::createProxy(bus, kGuard, kGuardPath)), callback_(std::move(callback))
{
    proxy_->uponSignal("LevelChanged")
        .onInterface(kGuardInterface)
        .call([this](uint32_t level, uint32_t previous, const std::vector<std::string> &reasons) {
            level_ = static_cast<int>(level);
            if (callback_)
                callback_(level_, static_cast<int>(previous), reasons);
        });
    proxy_->callMethodAsync("GetLevel")
        .onInterface(kGuardInterface)
        .uponReplyInvoke([this](std::optional<sdbus::Error> error, uint32_t level, std::vector<std::string> reasons) {
            if (error)
                return; // guard not running yet; the first LevelChanged will tell
            const int previous = level_;
            level_ = static_cast<int>(level);
            if (callback_ && previous != level_)
                callback_(level_, previous, reasons);
        });
}

LevelWatcher::~LevelWatcher() = default;

} // namespace esca

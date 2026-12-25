// Asking esca-guardd before a hardware write, and following the level
// (SDD-01 §5.2, SDD-72).
//
// The guard fails closed: no answer within 200 ms is a denial.

#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <sdbus-c++/sdbus-c++.h>

namespace esca {

struct Decision {
    enum class Kind { Allow, Deny, Confirm };
    Kind kind = Kind::Deny;
    std::string reason;
    std::string token; ///< set for Confirm; the answer comes as Guard1.Confirmed

    bool allowed() const { return kind == Kind::Allow; }
};

class GuardClient {
public:
    explicit GuardClient(sdbus::IConnection &bus,
                         std::chrono::milliseconds timeout = std::chrono::milliseconds(200));
    ~GuardClient();

    Decision check(const std::string &caller, const std::string &action, const std::string &target,
                   const std::map<std::string, sdbus::Variant> &args = {});

private:
    std::unique_ptr<sdbus::IProxy> proxy_;
    std::chrono::milliseconds timeout_;
};

/// Follows Guard1.LevelChanged. level() is -1 until the guard has answered.
class LevelWatcher {
public:
    using Callback = std::function<void(int level, int previous, const std::vector<std::string> &reasons)>;

    LevelWatcher(sdbus::IConnection &bus, Callback callback);
    ~LevelWatcher();

    int level() const { return level_; }

private:
    std::unique_ptr<sdbus::IProxy> proxy_;
    Callback callback_;
    int level_ = -1;
};

} // namespace esca

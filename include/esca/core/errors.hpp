// The platform's D-Bus error names (SDD-01 §6.1).

#pragma once

#include <string>

namespace esca::error {

inline constexpr const char *NotFound = "vn.sparc.esca.Error.NotFound";
inline constexpr const char *Busy = "vn.sparc.esca.Error.Busy";
inline constexpr const char *Denied = "vn.sparc.esca.Error.Denied";
inline constexpr const char *Throttled = "vn.sparc.esca.Error.Throttled";
inline constexpr const char *Unavailable = "vn.sparc.esca.Error.Unavailable";
inline constexpr const char *InvalidArgument = "vn.sparc.esca.Error.InvalidArgument";
inline constexpr const char *Timeout = "vn.sparc.esca.Error.Timeout";
inline constexpr const char *Internal = "vn.sparc.esca.Error.Internal";

/// Throws an sdbus::Error with that name, to be returned to the caller.
[[noreturn]] void raise(const char *name, const std::string &message);

} // namespace esca::error

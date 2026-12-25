// Structured logging to journald with ESCA fields.
//
//   ESCA_INFO("ready on %s", name);
//
// Every entry carries ESCA_SERVICE=<name set by setService>. When stderr is a
// terminal, or ESCA_LOG_STDERR is set, the line is also printed there.

#pragma once

#include <string>

namespace esca::log {

enum class Level { Debug = 7, Info = 6, Warning = 4, Error = 3 };

void setService(const std::string &name);
void setThreshold(Level level);

/// "debug", "info", "warning" or "error"; false when unknown.
bool setThreshold(const std::string &name);

void write(Level level, const char *event, const char *fmt, ...) __attribute__((format(printf, 3, 4)));

} // namespace esca::log

#define ESCA_DEBUG(...) ::esca::log::write(::esca::log::Level::Debug, nullptr, __VA_ARGS__)
#define ESCA_INFO(...) ::esca::log::write(::esca::log::Level::Info, nullptr, __VA_ARGS__)
#define ESCA_WARN(...) ::esca::log::write(::esca::log::Level::Warning, nullptr, __VA_ARGS__)
#define ESCA_ERROR(...) ::esca::log::write(::esca::log::Level::Error, nullptr, __VA_ARGS__)
/// An entry with ESCA_EVENT=<event>, which esca-logd can pick up.
#define ESCA_EVENT(level, event, ...) ::esca::log::write(level, event, __VA_ARGS__)

#include "esca/core/log.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <unistd.h>

#include <systemd/sd-journal.h>

namespace esca::log {
namespace {

std::mutex g_mutex;
std::string g_service = "esca";
Level g_threshold = Level::Info;

bool toStderr()
{
    static const bool value = isatty(STDERR_FILENO) || std::getenv("ESCA_LOG_STDERR") != nullptr;
    return value;
}

const char *name(Level level)
{
    switch (level) {
    case Level::Debug: return "debug";
    case Level::Info: return "info";
    case Level::Warning: return "warning";
    case Level::Error: return "error";
    }
    return "?";
}

} // namespace

void setService(const std::string &service)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_service = service;
}

void setThreshold(Level level)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_threshold = level;
}

bool setThreshold(const std::string &level)
{
    if (level == "debug") setThreshold(Level::Debug);
    else if (level == "info") setThreshold(Level::Info);
    else if (level == "warning" || level == "warn") setThreshold(Level::Warning);
    else if (level == "error") setThreshold(Level::Error);
    else return false;
    return true;
}

void write(Level level, const char *event, const char *fmt, ...)
{
    std::string service;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (static_cast<int>(level) > static_cast<int>(g_threshold))
            return;
        service = g_service;
    }
    char message[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(message, sizeof message, fmt, args);
    va_end(args);

    if (event)
        sd_journal_send("MESSAGE=%s", message, "PRIORITY=%d", static_cast<int>(level), "ESCA_SERVICE=%s",
                        service.c_str(), "ESCA_EVENT=%s", event, nullptr);
    else
        sd_journal_send("MESSAGE=%s", message, "PRIORITY=%d", static_cast<int>(level), "ESCA_SERVICE=%s",
                        service.c_str(), nullptr);
    if (toStderr())
        std::fprintf(stderr, "%s[%s]%s%s: %s\n", service.c_str(), name(level), event ? " " : "",
                     event ? event : "", message);
}

} // namespace esca::log

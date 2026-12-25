// Layered INI configuration (SDD-01 §5.3).
//
// For a service <name> the files are read in this order, later values win:
//
//   /usr/share/esca/<name>.conf        defaults shipped with the package
//   /etc/esca/<name>.conf              site configuration (or --config FILE)
//   /etc/esca/<name>.conf.d/*.conf     drop-ins, in name order
//
// ESCA_CONFIG_ROOT, when set, is put in front of /usr and /etc (tests).
// Keys are "section.key"; keys before any section are "key".

#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace esca {

class Config {
public:
    Config() = default;

    /// Loads the layers for `name`. Throws std::runtime_error with file and
    /// line on a syntax error; missing files are skipped.
    static Config load(const std::string &name, const std::string &override_file = {});

    /// Parses one INI text into this configuration (later keys win).
    void parse(const std::string &text, const std::string &origin);

    std::optional<std::string> find(const std::string &key) const;
    std::string get(const std::string &key, const std::string &fallback = {}) const;
    long getInt(const std::string &key, long fallback) const;
    double getDouble(const std::string &key, double fallback) const;
    bool getBool(const std::string &key, bool fallback) const;

    /// Comma-separated list, items trimmed, empty items dropped.
    std::vector<std::string> getList(const std::string &key) const;

    /// Every key under "section.", without the prefix.
    std::map<std::string, std::string> section(const std::string &section) const;

    const std::vector<std::string> &files() const { return files_; }

private:
    std::map<std::string, std::string> values_;
    std::vector<std::string> files_;
};

} // namespace esca

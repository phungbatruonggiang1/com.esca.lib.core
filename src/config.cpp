#include "esca/core/config.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace esca {
namespace {

std::string trim(const std::string &s)
{
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos)
        return {};
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

bool readFile(const fs::path &path, std::string &out)
{
    std::ifstream in(path);
    if (!in)
        return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

} // namespace

void Config::parse(const std::string &text, const std::string &origin)
{
    std::istringstream in(text);
    std::string line, section;
    int number = 0;
    while (std::getline(in, line)) {
        ++number;
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';')
            continue;
        if (t.front() == '[') {
            if (t.back() != ']')
                throw std::runtime_error(origin + ":" + std::to_string(number) + ": unterminated section");
            section = trim(t.substr(1, t.size() - 2));
            continue;
        }
        const auto eq = t.find('=');
        if (eq == std::string::npos)
            throw std::runtime_error(origin + ":" + std::to_string(number) + ": expected key = value");
        const std::string key = trim(t.substr(0, eq));
        if (key.empty())
            throw std::runtime_error(origin + ":" + std::to_string(number) + ": empty key");
        values_[section.empty() ? key : section + "." + key] = trim(t.substr(eq + 1));
    }
}

Config Config::load(const std::string &name, const std::string &override_file)
{
    const char *root_env = std::getenv("ESCA_CONFIG_ROOT");
    const fs::path root = root_env ? fs::path(root_env) : fs::path("/");
    Config c;
    auto add = [&c](const fs::path &p) {
        std::string text;
        if (!readFile(p, text))
            return;
        c.parse(text, p.string());
        c.files_.push_back(p.string());
    };
    add(root / "usr/share/esca" / (name + ".conf"));
    add(override_file.empty() ? root / "etc/esca" / (name + ".conf") : fs::path(override_file));
    const fs::path dropins = root / "etc/esca" / (name + ".conf.d");
    std::error_code ec;
    if (fs::is_directory(dropins, ec)) {
        std::vector<fs::path> files;
        for (const auto &e : fs::directory_iterator(dropins, ec))
            if (e.path().extension() == ".conf")
                files.push_back(e.path());
        std::sort(files.begin(), files.end());
        for (const auto &f : files)
            add(f);
    }
    return c;
}

std::optional<std::string> Config::find(const std::string &key) const
{
    const auto it = values_.find(key);
    if (it == values_.end())
        return std::nullopt;
    return it->second;
}

std::string Config::get(const std::string &key, const std::string &fallback) const
{
    return find(key).value_or(fallback);
}

long Config::getInt(const std::string &key, long fallback) const
{
    const auto v = find(key);
    if (!v)
        return fallback;
    try {
        return std::stol(*v);
    } catch (...) {
        throw std::runtime_error("config key " + key + ": not an integer: " + *v);
    }
}

double Config::getDouble(const std::string &key, double fallback) const
{
    const auto v = find(key);
    if (!v)
        return fallback;
    try {
        return std::stod(*v);
    } catch (...) {
        throw std::runtime_error("config key " + key + ": not a number: " + *v);
    }
}

bool Config::getBool(const std::string &key, bool fallback) const
{
    const auto v = find(key);
    if (!v)
        return fallback;
    if (*v == "true" || *v == "yes" || *v == "1" || *v == "on")
        return true;
    if (*v == "false" || *v == "no" || *v == "0" || *v == "off")
        return false;
    throw std::runtime_error("config key " + key + ": not a boolean: " + *v);
}

std::vector<std::string> Config::getList(const std::string &key) const
{
    std::vector<std::string> out;
    std::istringstream in(get(key));
    std::string item;
    while (std::getline(in, item, ','))
        if (!(item = trim(item)).empty())
            out.push_back(item);
    return out;
}

std::map<std::string, std::string> Config::section(const std::string &section) const
{
    std::map<std::string, std::string> out;
    const std::string prefix = section + ".";
    for (auto it = values_.lower_bound(prefix); it != values_.end() && it->first.rfind(prefix, 0) == 0; ++it)
        out[it->first.substr(prefix.size())] = it->second;
    return out;
}

} // namespace esca

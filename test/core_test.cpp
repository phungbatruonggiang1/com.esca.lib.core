// Tests of what needs no bus: configuration, SHA-256.

#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "check.hpp"
#include "esca/core/config.hpp"
#include "esca/core/sha256.hpp"

namespace fs = std::filesystem;

TEST("sha256 matches the FIPS 180-2 vectors")
{
    CHECK(esca::Sha256::hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(esca::Sha256::hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(esca::Sha256::hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    std::string million(1000000, 'a');
    CHECK(esca::Sha256::hex(million) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST("config parses sections, comments and types")
{
    esca::Config c;
    c.parse("# comment\nlevel = 2\n[rate]\nnormal_hz = 1\nwatch_hz=2.5\n; other\n[x]\non = yes\nlist = a, b ,,c\n", "t");
    CHECK(c.getInt("level", 0) == 2);
    CHECK(c.getInt("rate.normal_hz", 0) == 1);
    CHECK(c.getDouble("rate.watch_hz", 0) == 2.5);
    CHECK(c.getBool("x.on", false));
    CHECK(c.getList("x.list").size() == 3);
    CHECK(c.get("missing", "d") == "d");
    CHECK(c.section("rate").size() == 2);
    CHECK_THROWS(c.getInt("x.on", 0));
}

TEST("config syntax errors name file and line")
{
    esca::Config c;
    bool thrown = false;
    try {
        c.parse("a = 1\nbroken line\n", "file.conf");
    } catch (const std::runtime_error &e) {
        thrown = std::string(e.what()).find("file.conf:2") != std::string::npos;
    }
    CHECK(thrown);
}

TEST("config layers: defaults, site file, drop-ins in order")
{
    const fs::path root = fs::temp_directory_path() / "esca-core-test";
    fs::remove_all(root);
    fs::create_directories(root / "usr/share/esca");
    fs::create_directories(root / "etc/esca/demo.conf.d");
    std::ofstream(root / "usr/share/esca/demo.conf") << "a = 1\nb = 1\nc = 1\n";
    std::ofstream(root / "etc/esca/demo.conf") << "b = 2\nc = 2\n";
    std::ofstream(root / "etc/esca/demo.conf.d/20-last.conf") << "c = 4\n";
    std::ofstream(root / "etc/esca/demo.conf.d/10-first.conf") << "c = 3\n";
    setenv("ESCA_CONFIG_ROOT", root.c_str(), 1);
    const auto c = esca::Config::load("demo");
    CHECK(c.get("a") == "1");
    CHECK(c.get("b") == "2");
    CHECK(c.get("c") == "4");
    CHECK(c.files().size() == 4);
    fs::remove_all(root);
}

int main() { return check::run_all(); }

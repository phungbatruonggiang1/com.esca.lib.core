// SHA-256, for the Event Log's hash chain and the engine cache keys.
// Self-contained so the image needs no crypto library for it.

#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace esca {

class Sha256 {
public:
    Sha256();
    void update(const void *data, std::size_t size);
    void update(const std::string &s) { update(s.data(), s.size()); }
    std::array<std::uint8_t, 32> digest();
    std::string hex();

    static std::string hex(const std::string &data);

private:
    void block(const std::uint8_t *p);
    std::uint32_t h_[8];
    std::uint8_t buf_[64];
    std::size_t used_ = 0;
    std::uint64_t total_ = 0;
};

} // namespace esca

#pragma once

/**
 * Minimal SHA-256 used by the golden demo test to hash canonicalized draw data.
 * Self-tested against the FIPS-180 test vectors at startup.
 */

#include <stddef.h>
#include <stdint.h>

#include <array>
#include <string>

namespace distimgui
{
class Sha256
{
public:
    Sha256();

    void Update(const void* data, size_t size);
    std::array<uint8_t, 32> Final();

    static std::string Hex(const std::array<uint8_t, 32>& digest);
    static std::array<uint8_t, 32> Of(const void* data, size_t size);
    static bool SelfTest();

private:
    void Block(const uint8_t* block);

    std::array<uint32_t, 8> state_{};
    std::array<uint8_t, 64> buffer_{};
    size_t buffer_size_ = 0;
    uint64_t total_size_ = 0;
};
}  // namespace distimgui

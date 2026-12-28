#pragma once
#include <cstddef>
#include <cstdint>

// Character-mode packet: Ctrl/Alt flags followed by up to nine ASCII bytes.
struct Key {
    uint8_t bytes[5]{};
    size_t size = 0;
};
Key decode_key(const uint8_t *packet, size_t length);

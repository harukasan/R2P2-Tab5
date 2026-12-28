#include "keyboard.hpp"
#include <cstring>
#include <strings.h>

Key decode_key(const uint8_t *packet, size_t length) {
    Key result;
    if (length < 2 || length > 10) return result;
    const bool ctrl = packet[0] & 1;
    const bool alt = packet[0] & 4;
    if (alt) result.bytes[result.size++] = 27;
    if (length == 2) {
        uint8_t c = packet[1];
        if (ctrl) {
            if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
            if (c >= '@' && c <= '_') c &= 31;
            else if (c == ' ') c = 0;
            else if (c == '?') c = 127;
        }
        result.bytes[result.size++] = c;
        return result;
    }
    static constexpr struct { const char *name, *sequence; } keys[] = {
        {"enter", "\r"}, {"tab", "\t"}, {"esc", "\x1b"}, {"backspace", "\x7f"},
        {"del", "\x1b[3~"}, {"up", "\x1b[A"}, {"down", "\x1b[B"},
        {"right", "\x1b[C"}, {"left", "\x1b[D"},
    };
    for (const auto &key : keys) {
        if (strlen(key.name) == length - 1 &&
            !strncasecmp(reinterpret_cast<const char *>(packet + 1), key.name, length - 1)) {
            const size_t n = strlen(key.sequence);
            memcpy(result.bytes + result.size, key.sequence, n);
            result.size += n;
            return result;
        }
    }
    return {};
}

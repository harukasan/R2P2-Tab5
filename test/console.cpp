#include "keyboard.hpp"
#include "terminal.hpp"
#include <cassert>
#include <cstring>
#include <string>

static void check_key(const char *name, uint8_t flags, const char *expected) {
    uint8_t packet[10] = {flags};
    const auto len = strlen(name);
    assert(len <= 9);
    memcpy(packet + 1, name, len);
    auto key = decode_key(packet, len + 1);
    assert(key.size == strlen(expected) && memcmp(key.bytes, expected, key.size) == 0);
}

int main() {
    check_key("x", 0, "x");
    check_key("C", 1, "\x03");
    check_key("z", 1, "\x1a");
    check_key("m", 4, "\x1bm");
    check_key("enter", 0, "\r");
    check_key("BACKSPACE", 0, "\x7f");
    check_key("left", 0, "\x1b[D");
    check_key("DEL", 4, "\x1b\x1b[3~");
    check_key("?", 0, "?");
    check_key("unknown", 0, "");
    Terminal t;
    auto send = [&](const char *s) { while (*s) t.put(*s++); };
    auto reply = [&]() {
        std::string result;
        while (t.has_reply()) result += char(t.read_reply());
        assert(t.read_reply() == -1);
        return result;
    };
    send("\x1b[5n");
    assert(reply() == "\x1b[0n");
    send("\x1b[999B\x1b[999C\x1b[6n");
    assert(reply() == "\x1b[21;80R");
    send("\x1b[1;1Habc\x1b[1G\x1b[?25l$> irb\x1b[0K\x1b[6n");
    assert(reply() == "\x1b[1;7R" && !t.visible && t.cells[5].glyph == 'b');
    send("\x1b[?25h\x1b[3D\x1b[0J");
    assert(t.visible && t.cells[3].glyph == ' ' && t.cells[1].glyph == '>');
    send("\r\n\x1b[38;5;226m\x1b[48;5;29mA\x1b[m日");
    assert(t.y == 1 && t.x == 3);
    assert(t.cells[80].fg == 226 && t.cells[80].bg == 29);
    assert(t.cells[81].glyph == 0x65e5 && t.cells[82].glyph == 0);
    send("\x1b[1S");
    assert(t.cells[0].glyph == 'A');
    send("\x1b[1T");
    assert(t.cells[80].glyph == 'A');
    send("\x1b[2J\x1b[21;80Hxy");
    assert(t.y == 20 && t.x == 1 && t.cells[1599].glyph == 'x' && t.cells[1600].glyph == 'y');
}

#pragma once
#include <cstdint>

struct Cell {
    uint16_t glyph = ' ';
    uint8_t fg = 7, bg = 0;
};

class Terminal {
public:
    static constexpr int cols = 80, rows = 21;
    Cell cells[rows * cols];
    int x = 0, y = 0;
    bool visible = true;

    void put(uint8_t byte);
    bool has_reply() const { return reply[read_pos] != 0; }
    int read_reply() { return has_reply() ? reply[read_pos++] : -1; }

private:
    enum { text, escape, csi } state = text;
    int args[12]{}, last = 0;
    uint8_t fg = 7, bg = 0;
    bool inverse = false, wrap = false, private_mode = false;
    int remaining = 0;
    uint32_t unicode = 0;
    char reply[32]{};
    int read_pos = 0;

    void command(char op);
    void scroll(int lines);
    void newline();
    void print(uint16_t glyph);
    void colors();
};

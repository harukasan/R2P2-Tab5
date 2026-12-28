#include "terminal.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

void Terminal::scroll(int lines) {
    const int size = rows * cols;
    const int n = std::min(std::abs(lines), rows) * cols;
    if (lines > 0) {
        memmove(cells, cells + n, (size - n) * sizeof(Cell));
        std::fill(cells + size - n, cells + size, Cell{});
    } else {
        memmove(cells + n, cells, (size - n) * sizeof(Cell));
        std::fill(cells, cells + n, Cell{});
    }
}

void Terminal::newline() {
    wrap = false;
    x = 0;
    if (y == rows - 1) scroll(1);
    else ++y;
}

void Terminal::colors() {
    for (int i = 0; i <= last; ++i) {
        int p = args[i];
        if (p == 0) { fg = 7; bg = 0; inverse = false; }
        else if (p == 7 || p == 27) inverse = p == 7;
        else if (p == 39) fg = 7;
        else if (p == 49) bg = 0;
        else if (p >= 30 && p <= 37) fg = p - 30;
        else if (p >= 40 && p <= 47) bg = p - 40;
        else if (p >= 90 && p <= 97) fg = p - 90 + 8;
        else if (p >= 100 && p <= 107) bg = p - 100 + 8;
        else if ((p == 38 || p == 48) && i + 2 <= last && args[i + 1] == 5) {
            (p == 38 ? fg : bg) = args[i + 2];
            i += 2;
        }
    }
}

void Terminal::command(char op) {
    const int p = args[0], n = std::max(1, p);
    const int pos = y * cols + x;
    if (private_mode) {
        if (p == 25 && (op == 'h' || op == 'l')) visible = op == 'h';
        return;
    }
    switch (op) {
    case 'm': colors(); return;
    case 'n':
        // Answer PicoRuby's status and cursor queries locally, even without USB.
        if (p == 5 || p == 6) {
            read_pos = 0;
            if (p == 5) strcpy(reply, "\x1b[0n");
            else snprintf(reply, sizeof(reply), "\x1b[%d;%dR", y + 1, x + 1);
        }
        return;
    case 'A': y -= n; break;
    case 'B': y += n; break;
    case 'C': x += n; break;
    case 'D': x -= n; break;
    case 'E': y += n; x = 0; break;
    case 'F': y -= n; x = 0; break;
    case 'G': x = n - 1; break;
    case 'H': case 'f': y = n - 1; x = args[1] - 1; break;
    case 'S': scroll(n); break;
    case 'T': scroll(-n); break;
    case 'K': case 'J': {
        const int start = op == 'K' ? y * cols : 0;
        const int end = op == 'K' ? start + cols : rows * cols;
        std::fill(cells + (p == 0 ? pos : start), cells + (p == 1 ? pos + 1 : end),
                  Cell{' ', fg, bg});
        break;
    }
    default: return;
    }
    wrap = false;
    x = std::clamp(x, 0, cols - 1);
    y = std::clamp(y, 0, rows - 1);
}

void Terminal::print(uint16_t glyph) {
    const bool wide = (glyph >= 0x2e80 && glyph <= 0xa4cf) ||
                      (glyph >= 0xff01 && glyph <= 0xff60);
    if (wrap || (wide && x == cols - 1)) newline();
    Cell cell{glyph, inverse ? bg : fg, inverse ? fg : bg};
    cells[y * cols + x++] = cell;
    if (wide) {
        cell.glyph = 0;  // continuation cell
        cells[y * cols + x++] = cell;
    }
    if (x == cols) { wrap = true; --x; }
}

void Terminal::put(uint8_t byte) {
    if (remaining) {
        if ((byte & 0xc0) == 0x80) {
            unicode = (unicode << 6) | (byte & 63);
            if (!--remaining) print(unicode > 0xffff || unicode < 128 ? '?' : unicode);
            return;
        }
        remaining = 0;
        print('?');
    }
    if (byte == 27) { state = escape; return; }
    if (state == escape) {
        state = byte == '[' ? csi : text;
        last = 0;
        private_mode = false;
        memset(args, 0, sizeof(args));
        return;
    }
    if (state == csi) {
        if (byte == '?') private_mode = true;
        else if (byte >= '0' && byte <= '9')
            args[last] = std::min(9999, args[last] * 10 + byte - '0');
        else if (byte == ';') last = std::min(last + 1, 11);
        else { command(byte); state = text; }
        return;
    }
    if (byte == '\r') { x = 0; wrap = false; }
    else if (byte == '\n') newline();
    else if (byte == '\b') { x = std::max(0, x - 1); wrap = false; }
    else if (byte == '\t') { x = std::min(cols - 1, (x / 8 + 1) * 8); wrap = false; }
    else if (byte >= 32 && byte < 127) print(byte);
    else if (byte >= 0xc2 && byte <= 0xf4) {
        remaining = byte < 0xe0 ? 1 : byte < 0xf0 ? 2 : 3;
        unicode = byte & (63 >> remaining);
    }
}

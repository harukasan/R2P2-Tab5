#include <M5Unified.h>
#include <atomic>
#include <cstring>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "keyboard.hpp"
#include "terminal.hpp"

extern "C" {
#include "picoruby-esp32.h"
bool picorb_hal_stdin_push(uint8_t ch);
}

namespace {
constexpr char tag[] = "Tab5";
constexpr uint8_t keyboard_addr = 0x6d;
constexpr int i2c_hz = 100000;
constexpr int header = 48;
std::atomic<bool> connected{false};
Terminal term;
SemaphoreHandle_t screen_lock;
TaskHandle_t renderer;

bool read_reg(uint8_t reg, uint8_t *data, size_t size) {
    return M5.Ex_I2C.readRegister(keyboard_addr, reg, data, size, i2c_hz);
}

bool keyboard_begin() {
    uint8_t mode = 0;
    return M5.Ex_I2C.writeRegister8(keyboard_addr, 0x10, 2, i2c_hz)
        && read_reg(0x10, &mode, 1) && mode == 2;
}

bool read_keys() {
    // The A164 firmware reports the entire packet size, including modifiers.
    for (int i = 0; i < 8; ++i) {
        uint8_t length, packet[10];
        if (!read_reg(0x40, &length, 1)) return false;
        if (!length) return true;
        if (length < 2 || length > sizeof(packet) || !read_reg(0x50, packet, length))
            return false;
        Key key = decode_key(packet, length);
        for (size_t j = 0; j < key.size; ++j) picorb_hal_stdin_push(key.bytes[j]);
    }
    return true;
}

uint16_t color(uint8_t index) {
    static constexpr uint16_t palette[] = {
        0x0883, 0xf34b, 0x5e90, 0xfec8, 0x5d5f, 0xe45f, 0x47bb, 0xe75d,
        0x8410, 0xfbcf, 0x9ff4, 0xffb0, 0x967f, 0xf5bf, 0x97ff, 0xffff
    };
    if (index < 16) return palette[index];
    if (index >= 232) {
        int v = 8 + (index - 232) * 10;
        return M5.Display.color565(v, v, v);
    }
    static constexpr int cube[] = {0, 95, 135, 175, 215, 255};
    int v = index - 16;
    return M5.Display.color565(cube[v / 36], cube[v / 6 % 6], cube[v % 6]);
}

void draw_header(bool ready) {
    auto &lcd = M5.Display;
    lcd.fillRect(0, 0, 1280, header, 0x19a8);
    lcd.setFont(&fonts::AsciiFont8x16);
    lcd.setTextColor(0xffff, 0x19a8);
    lcd.drawString("R2P2  /  PicoRuby", 16, 8);
    lcd.setTextColor(ready ? 0x87f6 : 0xfec8, 0x19a8);
    lcd.drawString(ready ? "Keyboard connected" : "Keyboard offline", 976, 8);
}

void render(void *) {
    static Cell frame[Terminal::cols * Terminal::rows], previous[Terminal::cols * Terminal::rows];
    auto &lcd = M5.Display;
    lcd.setTextSize(2);
    bool first = true, ready = false;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(20)); // coalesce editor redraws
        xSemaphoreTake(screen_lock, portMAX_DELAY);
        memcpy(frame, term.cells, sizeof(frame));
        if (term.visible) {
            Cell &cursor = frame[term.y * Terminal::cols + term.x];
            cursor.fg = 0;
            cursor.bg = 14;
        }
        xSemaphoreGive(screen_lock);

        lcd.startWrite();
        if (first || ready != connected.load()) {
            ready = connected.load();
            draw_header(ready);
        }
        for (int i = 0; i < Terminal::cols * Terminal::rows; ++i) {
            const Cell &cell = frame[i];
            if (!first && !memcmp(&cell, &previous[i], sizeof(Cell))) continue;
            previous[i] = cell;
            if (!cell.glyph) continue;
            int x = i % Terminal::cols * 16;
            int y = header + i / Terminal::cols * 32;
            if (cell.glyph == ' ') {
                lcd.fillRect(x, y, 16, 32, color(cell.bg));
            } else {
                if (cell.glyph < 128) lcd.setFont(&fonts::AsciiFont8x16);
                else lcd.setFont(&fonts::efontJA_16);
                lcd.setTextColor(color(cell.fg), color(cell.bg));
                lcd.drawChar(cell.glyph, x, y);
            }
        }
        lcd.endWrite();
        first = false;
    }
}
} // namespace

// Called by PicoRuby's USB input task, the sole producer of its stdin buffer.
extern "C" void tab5_poll_keyboard() {
    static TickType_t last_attempt = 0;
    if (!connected.load()) {
        TickType_t now = xTaskGetTickCount();
        if (now - last_attempt < pdMS_TO_TICKS(1000)) return;
        last_attempt = now;
        if (!keyboard_begin()) return;
        connected.store(true);
        ESP_LOGI(tag, "Keyboard connected (0x6d, character mode)");
    } else if (!read_keys()) {
        connected.store(false);
        ESP_LOGW(tag, "Keyboard offline");
    } else return;
    if (renderer) xTaskNotifyGive(renderer);
}

// Terminal replies are produced and consumed on the PicoRuby task.
extern "C" int tab5_read_reply() { return term.read_reply(); }
extern "C" bool tab5_has_reply() { return term.has_reply(); }
extern "C" void tab5_write(const void *buf, int length) {
    xSemaphoreTake(screen_lock, portMAX_DELAY);
    for (int i = 0; i < length; ++i) term.put(static_cast<const uint8_t *>(buf)[i]);
    xSemaphoreGive(screen_lock);
    if (renderer) xTaskNotifyGive(renderer);
}

extern "C" void app_main() {
    auto cfg = M5.config();
    cfg.internal_mic = cfg.internal_spk = false;
    cfg.internal_imu = cfg.internal_rtc = false;
    M5.begin(cfg);
    M5.Power.setExtOutput(true);
    // Keep I2C0 available to Ruby on Port A (53/54). I2C1 is the internal bus.
    if (!M5.Ex_I2C.begin(LP_I2C_NUM_0, 0, 1)) {
        ESP_LOGE(tag, "Keyboard LP I2C initialization failed");
    }
    M5.Display.setRotation(3);
    M5.Display.setBrightness(150);
    screen_lock = xSemaphoreCreateMutex();
    ESP_LOGI(tag, "LCD %d x %d, board %d", M5.Display.width(), M5.Display.height(), M5.getBoard());
    if (M5.Display.width() == 1280 && M5.Display.height() == 720) {
        M5.Display.fillScreen(color(0));
        xTaskCreatePinnedToCore(render, "lcd", 8192, nullptr, 2, &renderer, 1);
        if (renderer) xTaskNotifyGive(renderer);
    }
    picoruby_esp32();
}

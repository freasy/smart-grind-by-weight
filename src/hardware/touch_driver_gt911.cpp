#include "../config/constants.h"

#if defined(HW_BOARD_GUITION_JC8048W550)

// GT911 capacitive touch driver for the Guition JC8048W550. Same TouchDriver
// interface as the Waveshare FT3168 driver; polled from the UI task.
// The GT911 INT line is not driven (its wiring is not confirmed), so the
// controller may answer on either of its two I2C addresses after reset.

#include "touch_driver.h"
#include "../config/logging.h"
#include <Arduino.h>
#include "esp_err.h"
#include "esp_log.h"

namespace {
constexpr uint32_t kTouchI2CFrequencyHz = 300000;
constexpr int kTouchI2CTimeoutMs = 5;
constexpr uint32_t kResetLowMs = 10;
constexpr uint32_t kResetSettleMs = 100;
constexpr char kTag[] = "TouchGT911";

constexpr uint16_t kRegProductId = 0x8140;     // 4 ASCII bytes, "911"
constexpr uint16_t kRegStatus = 0x814E;        // bit7 = buffer ready, bits0-3 = point count
constexpr uint8_t kStatusBufferReady = 0x80;
constexpr uint8_t kStatusPointCountMask = 0x0F;
// Status register followed by the first touch point:
// [0] status, [1] track id, [2..3] x (LE), [4..5] y (LE), [6..7] size
constexpr size_t kStatusAndPointLength = 8;

esp_err_t gt911_read(i2c_master_dev_handle_t device, uint16_t reg, uint8_t* data, size_t length) {
    const uint8_t reg_be[2] = {static_cast<uint8_t>(reg >> 8), static_cast<uint8_t>(reg & 0xFF)};
    return i2c_master_transmit_receive(device, reg_be, sizeof(reg_be), data, length, kTouchI2CTimeoutMs);
}

esp_err_t gt911_write_byte(i2c_master_dev_handle_t device, uint16_t reg, uint8_t value) {
    const uint8_t frame[3] = {static_cast<uint8_t>(reg >> 8), static_cast<uint8_t>(reg & 0xFF), value};
    return i2c_master_transmit(device, frame, sizeof(frame), kTouchI2CTimeoutMs);
}

void reset_controller() {
    pinMode(HW_TOUCH_RESET_PIN, OUTPUT);
    digitalWrite(HW_TOUCH_RESET_PIN, LOW);
    delay(kResetLowMs);
    digitalWrite(HW_TOUCH_RESET_PIN, HIGH);
    delay(kResetSettleMs);
}
}  // namespace

void TouchDriver::init() {
    if (initialized) {
        return;
    }

    if (bus_handle == nullptr) {
        i2c_master_bus_config_t bus_config = {};
        bus_config.i2c_port = I2C_NUM_0;
        bus_config.sda_io_num = static_cast<gpio_num_t>(HW_TOUCH_I2C_SDA_PIN);
        bus_config.scl_io_num = static_cast<gpio_num_t>(HW_TOUCH_I2C_SCL_PIN);
        bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
        bus_config.glitch_ignore_cnt = 7;
        bus_config.intr_priority = 0;
        bus_config.trans_queue_depth = 0;
        bus_config.flags.enable_internal_pullup = 1;
        bus_config.flags.allow_pd = 0;

        esp_err_t err = i2c_new_master_bus(&bus_config, &bus_handle);
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "Failed to initialize I2C bus: %s", esp_err_to_name(err));
            disabled = true;
            return;
        }
    }

    if (device_handle == nullptr) {
        reset_controller();

        uint16_t address = HW_TOUCH_I2C_ADDRESS;
        if (i2c_master_probe(bus_handle, address, kTouchI2CTimeoutMs) != ESP_OK) {
            address = HW_TOUCH_I2C_ADDRESS_ALT;
            if (i2c_master_probe(bus_handle, address, kTouchI2CTimeoutMs) != ESP_OK) {
                LOG_BLE("[TOUCH] ERROR: GT911 not found at 0x%02X or 0x%02X - touch disabled\n",
                        HW_TOUCH_I2C_ADDRESS, HW_TOUCH_I2C_ADDRESS_ALT);
                disabled = true;
                return;
            }
        }

        i2c_device_config_t device_config = {};
        device_config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        device_config.device_address = address;
        device_config.scl_speed_hz = kTouchI2CFrequencyHz;
        device_config.scl_wait_us = 0;
        device_config.flags.disable_ack_check = 0;  // GT911 always ACKs; surface real errors

        esp_err_t err = i2c_master_bus_add_device(bus_handle, &device_config, &device_handle);
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "Failed to attach touch device: %s", esp_err_to_name(err));
            disabled = true;
            return;
        }

        char product_id[5] = {0};
        err = gt911_read(device_handle, kRegProductId, reinterpret_cast<uint8_t*>(product_id), 4);
        if (err == ESP_OK) {
            LOG_BLE("[TOUCH] GT911 at 0x%02X, id %s\n", address, product_id);
        } else {
            LOG_BLE("[TOUCH] GT911 at 0x%02X, product id read failed: %s\n", address, esp_err_to_name(err));
        }
    }

    last_touch = {0, 0, false};
    initialized = true;
    disabled = false;

    // Initialize touch tracking
    last_touch_time = millis();
}

void TouchDriver::update() {
    if (!initialized || disabled || device_handle == nullptr) {
        return;
    }

    uint8_t buf[kStatusAndPointLength] = {0};
    esp_err_t err = gt911_read(device_handle, kRegStatus, buf, sizeof(buf));
    if (err != ESP_OK) {
        last_touch.pressed = false;
        return;
    }

    const uint8_t status = buf[0];
    if ((status & kStatusBufferReady) == 0) {
        // No new report since the last poll: keep the previous state.
        return;
    }

    const uint8_t points = status & kStatusPointCountMask;
    if (points > 0) {
        last_touch.x = static_cast<uint16_t>(buf[2] | (buf[3] << 8));
        last_touch.y = static_cast<uint16_t>(buf[4] | (buf[5] << 8));
        last_touch.pressed = true;
        last_touch_time = millis();
    } else {
        last_touch.pressed = false;
    }

    // Acknowledge the report so the GT911 can publish the next one.
    err = gt911_write_byte(device_handle, kRegStatus, 0);
    if (err != ESP_OK) {
        ESP_LOGW(kTag, "Failed to clear status: %s", esp_err_to_name(err));
    }
}

void TouchDriver::disable() {
    disabled = true;
    last_touch.pressed = false;  // Clear any active touch state
}

void TouchDriver::enable() {
    disabled = false;
}

uint32_t TouchDriver::get_ms_since_last_touch() const {
    if (!initialized || disabled) return 0;
    return millis() - last_touch_time;
}

#endif  // HW_BOARD_GUITION_JC8048W550

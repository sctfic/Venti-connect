#pragma once

#if CONFIG_IDF_TARGET_ESP32
#include <driver/gpio.h>
#include <driver/ledc.h>

// Always start at the stock idle levels. Manual tests are handled in Moteur.h.
static bool motorIdleConfigured;

static bool setIdleOutput(gpio_num_t pin, uint32_t level) {
    gpio_config_t c = {};
    c.pin_bit_mask = 1ULL << pin;
    c.mode = GPIO_MODE_OUTPUT;
    c.intr_type = GPIO_INTR_DISABLE;
    return gpio_set_level(pin, level) == ESP_OK && gpio_config(&c) == ESP_OK;
}

static bool configureMotorIdle() {
    // Preload before enabling output. GPIO15 is active low on the stock board.
    const bool supplyOff = setIdleOutput(GPIO_NUM_15, 1);
    const bool pwmOff = setIdleOutput(GPIO_NUM_4, 0);
    if (!supplyOff || !pwmOff) return false;
    // Arduino LEDC channel 5 on classic ESP32 maps to high-speed timer 2.
    ledc_timer_config_t timer = {};
    timer.speed_mode = LEDC_HIGH_SPEED_MODE;
    timer.timer_num = LEDC_TIMER_2;
    timer.duty_resolution = LEDC_TIMER_11_BIT;
    timer.freq_hz = 25000;
    timer.clk_cfg = LEDC_USE_APB_CLK;
    if (ledc_timer_config(&timer) != ESP_OK) return false;
    ledc_channel_config_t channel = {};
    channel.gpio_num = GPIO_NUM_4;
    channel.speed_mode = timer.speed_mode;
    channel.channel = LEDC_CHANNEL_5;
    channel.timer_sel = timer.timer_num;
    channel.intr_type = LEDC_INTR_DISABLE;
    channel.duty = 0;
    return ledc_channel_config(&channel) == ESP_OK &&
           ledc_get_duty(channel.speed_mode, channel.channel) == 0 &&
           ledc_get_freq(timer.speed_mode, timer.timer_num) == timer.freq_hz;
}

// Original start-up condition at 0x400e1a1c. These are raw counts, not volts.
constexpr bool stockPowerLow(unsigned adc33, bool gpio25High) {
    return !gpio25High && adc33 < 1000;
}
static_assert(stockPowerLow(999, false) && !stockPowerLow(1000, false) &&
              !stockPowerLow(999, true), "Stock supply threshold");

static bool powerSampleOK() {
    const unsigned adc33 = analogRead(33);
    return !stockPowerLow(adc33, digitalRead(25) == HIGH);
}

static bool powerForWrite() {
    // Extra check before destructive operations. The HTTP server remains available.
    for (unsigned i = 0; i < 3; ++i) {
        if (i) delay(50);
        if (!powerSampleOK()) return false;
    }
    return true;
}
#else
static bool powerSampleOK() { return true; }
static bool powerForWrite() { return true; }
#endif

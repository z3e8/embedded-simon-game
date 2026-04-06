#include "colors.h"
#include "leds.h"

// missing fields in struct init are auto-zero in c
const leds_message_t leds_off = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 0, ._header = 7}, // initializing other fields to zero
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
    },
    .end = {0xFFFF, 0xFFFF},
};


const leds_message_t leds_sw1 = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 8, ._header = 7, .red = 0x00, .green = 0xFF, .blue = 0x00},
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
    },
    .end = {0xFFFF, 0xFFFF},
};

const leds_message_t leds_sw2 = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 0, ._header = 7},
        {.brightness = 8, ._header = 7, .red = 0xFF, .green = 0x00, .blue = 0x00},
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
    },
    .end = {0xFFFF, 0xFFFF},
};

const leds_message_t leds_sw3 = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
        {.brightness = 8, ._header = 7, .red = 0xFF, .green = 0xB0, .blue = 0x00},
        {.brightness = 0, ._header = 7},
    },
    .end = {0xFFFF, 0xFFFF},
};

const leds_message_t leds_sw4 = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
        {.brightness = 8, ._header = 7, .red = 0x00, .green = 0x30, .blue = 0xFF},
    },
    .end = {0xFFFF, 0xFFFF},
};

const leds_message_t leds_all = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 8, ._header = 7, .red = 0x00, .green = 0xFF, .blue = 0x00},
        {.brightness = 8, ._header = 7, .red = 0xFF, .green = 0x00, .blue = 0x00},
        {.brightness = 8, ._header = 7, .red = 0xFF, .green = 0xB0, .blue = 0x00},
        {.brightness = 8, ._header = 7, .red = 0x00, .green = 0x30, .blue = 0xFF},
    },
    .end = {0xFFFF, 0xFFFF},
};

// bonus: interesting LED patterns (multi-LED layouts for animations)
const leds_message_t leds_right_pair = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 8, ._header = 7, .red = 0x00, .green = 0xFF, .blue = 0x00},
        {.brightness = 8, ._header = 7, .red = 0xFF, .green = 0x00, .blue = 0x00},
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
    },
    .end = {0xFFFF, 0xFFFF},
};

const leds_message_t leds_left_pair = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 0, ._header = 7},
        {.brightness = 0, ._header = 7},
        {.brightness = 8, ._header = 7, .red = 0xFF, .green = 0xB0, .blue = 0x00},
        {.brightness = 8, ._header = 7, .red = 0x00, .green = 0x30, .blue = 0xFF},
    },
    .end = {0xFFFF, 0xFFFF},
};

const leds_message_t leds_diag_a = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 8, ._header = 7, .red = 0x00, .green = 0xFF, .blue = 0x00},
        {.brightness = 0, ._header = 7},
        {.brightness = 8, ._header = 7, .red = 0xFF, .green = 0xB0, .blue = 0x00},
        {.brightness = 0, ._header = 7},
    },
    .end = {0xFFFF, 0xFFFF},
};

const leds_message_t leds_diag_b = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 0, ._header = 7},
        {.brightness = 8, ._header = 7, .red = 0xFF, .green = 0x00, .blue = 0x00},
        {.brightness = 0, ._header = 7},
        {.brightness = 8, ._header = 7, .red = 0x00, .green = 0x30, .blue = 0xFF},
    },
    .end = {0xFFFF, 0xFFFF},
};

const leds_message_t leds_white = {
    .start = {0x0000, 0x0000},
    .led = {
        {.brightness = 10, ._header = 7, .red = 0x80, .green = 0x80, .blue = 0x80},
        {.brightness = 10, ._header = 7, .red = 0x80, .green = 0x80, .blue = 0x80},
        {.brightness = 10, ._header = 7, .red = 0x80, .green = 0x80, .blue = 0x80},
        {.brightness = 10, ._header = 7, .red = 0x80, .green = 0x80, .blue = 0x80},
    },
    .end = {0xFFFF, 0xFFFF},
};

// bonus: accelerometer mode (build a one-lit LED frame for orientation/magnitude)
void SetSingleLedColor(
    leds_message_t *message,
    uint8_t led_index,
    uint8_t red,
    uint8_t green,
    uint8_t blue,
    uint8_t brightness)
{
    // start from all-off frame then write one led slot
    *message = leds_off;

    if (led_index >= 4) {
        return;
    }

    message->led[led_index].brightness = brightness;
    message->led[led_index]._header = 7;
    message->led[led_index].red = red;
    message->led[led_index].green = green;
    message->led[led_index].blue = blue;
}

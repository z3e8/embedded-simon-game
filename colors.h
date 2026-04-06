#ifndef colors_include
#define colors_include

#include <stdint.h>
#include "leds.h"

extern const leds_message_t leds_off;
extern const leds_message_t leds_sw1;
extern const leds_message_t leds_sw2;
extern const leds_message_t leds_sw3;
extern const leds_message_t leds_sw4;
extern const leds_message_t leds_all;
extern const leds_message_t leds_right_pair;
extern const leds_message_t leds_left_pair;
extern const leds_message_t leds_diag_a;
extern const leds_message_t leds_diag_b;
extern const leds_message_t leds_white;

void SetSingleLedColor(
    leds_message_t *message,
    uint8_t led_index,
    uint8_t red,
    uint8_t green,
    uint8_t blue,
    uint8_t brightness);

#endif // colors_include
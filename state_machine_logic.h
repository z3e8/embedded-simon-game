#ifndef state_machine_logic_include
#define state_machine_logic_include

#include <stdbool.h>
#include <stdint.h>
#include "leds.h"

#define BUTTON_COUNT 4
#define NO_BUTTON 0xFF

#define PERIOD 320 // 10 ms @ 32 kHz LFCLK
#define BUTTON_BOUNCE_LIMIT 3

#define SIMON_MAX_SEQUENCE 5

#define START_DELAY_TICKS 20
#define SEQUENCE_ON_TICKS 25
#define SEQUENCE_OFF_TICKS 10
#define NEXT_ROUND_DELAY_TICKS 20
#define PLAYER_TIMEOUT_TICKS 150
#define BOOT_ANIMATION_TICKS 12
#define WIN_ANIMATION_TICKS 8
#define LOSE_ANIMATION_TICKS 16
#define RECORD_ANIMATION_TICKS 6
#define ACCEL_CALIBRATION_SAMPLES 16

typedef enum {
    BUTTON_IDLE = 0,
    BUTTON_BOUNCING,
    BUTTON_PRESS
} button_state_t;

typedef struct {
    button_state_t state;
    uint32_t depressed_counter;
} button_t;

typedef struct {
    uint16_t period;
    bool sound_on;
} buzzer_state_t;

typedef enum {
    PHASE_BOOT_ANIMATION = 0,
    PHASE_BOOT_SELECTION,
    PHASE_WAIT_START_RELEASE,
    PHASE_START_DELAY,
    PHASE_SEQUENCE_ON,
    PHASE_SEQUENCE_OFF,
    PHASE_PLAYER_INPUT,
    PHASE_PLAYER_RELEASE,
    PHASE_NEXT_ROUND_DELAY,
    PHASE_WIN_ANIMATION,
    PHASE_LOSE_ANIMATION,
    PHASE_RECORD_ANIMATION,
    PHASE_ACCELEROMETER_MODE
} game_phase_t;

typedef struct {
    button_t buttons[BUTTON_COUNT];
    buzzer_state_t buzzer;
    const leds_message_t *leds;
    game_phase_t phase;
    uint8_t simon_sequence[SIMON_MAX_SEQUENCE];
    uint8_t current_round_length;
    uint8_t playback_index;
    uint8_t player_index;
    uint8_t active_button;
    uint8_t selected_difficulty;
    uint16_t phase_ticks;
    uint16_t animation_frame;
    uint16_t startup_seed_ticks;
    uint32_t current_game_ticks;
    uint32_t best_win_ticks;
    // accel filtered axes for mode display logic
    int32_t accel_filtered_x;
    int32_t accel_filtered_y;
    int32_t accel_filtered_z;
    // accel baseline for relative g color levels
    uint64_t accel_baseline_mag_sq;
    uint16_t accel_baseline_sum_count;
    uint8_t accel_led_index;
} state_t;

state_t GetInitialState(void);
state_t GetNextState(state_t current_state, uint32_t input);
void SetBuzzerState(buzzer_state_t buzzer);

#endif /* state_machine_logic_include */

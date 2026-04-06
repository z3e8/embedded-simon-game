#include "state_machine_logic.h"
#include "buttons.h"
#include "accelerometer.h"
#include "buzzer.h"
#include "colors.h"
#include "music.h"
#include "random.h"

// frame format for table-driven anim states
typedef struct {
    const leds_message_t *leds;
    buzzer_state_t note;
    uint16_t ticks;
} animation_frame_t;

static const uint32_t button_mask[BUTTON_COUNT] = {SW1, SW2, SW3, SW4};
static const uint16_t button_periods[BUTTON_COUNT] = {
    G7_LOAD, E7_LOAD, C7_LOAD, G6_LOAD
};
static const leds_message_t *const button_leds[BUTTON_COUNT] = {
    &leds_sw1, &leds_sw2, &leds_sw3, &leds_sw4
};

// bonus: user-selectable difficulty (sequence on/off timing and input timeout)
static const uint16_t difficulty_sequence_on[BUTTON_COUNT] = {30, 25, 18, 12};
static const uint16_t difficulty_sequence_off[BUTTON_COUNT] = {12, 10, 7, 5};
static const uint16_t difficulty_timeout[BUTTON_COUNT] = {220, 150, 110, 80};

#define ACCEL_FILTER_DIVISOR 4
#define ACCEL_DIRECTION_THRESHOLD 120
#define ACCEL_LED_BRIGHTNESS 10
#define ACCEL_LED1_X_EXPAND 300
#define ACCEL_LED1_Y_EXPAND 300

// bonus: interesting LED patterns (boot animation choreography)
static const animation_frame_t boot_animation[] = {
    {.leds = &leds_diag_a, .note = {G7_LOAD, true}, .ticks = BOOT_ANIMATION_TICKS},
    {.leds = &leds_diag_b, .note = {E7_LOAD, true}, .ticks = BOOT_ANIMATION_TICKS},
    {.leds = &leds_right_pair, .note = {C8_LOAD, true}, .ticks = BOOT_ANIMATION_TICKS},
    {.leds = &leds_left_pair, .note = {C7_LOAD, true}, .ticks = BOOT_ANIMATION_TICKS},
    {.leds = &leds_all, .note = {G6_LOAD, true}, .ticks = BOOT_ANIMATION_TICKS},
    {.leds = &leds_white, .note = {C8_LOAD, false}, .ticks = 5},
};

// bonus: interesting LED patterns (win animation)
static const animation_frame_t win_animation[] = {
    {.leds = &leds_right_pair, .note = {C7_LOAD, true}, .ticks = WIN_ANIMATION_TICKS},
    {.leds = &leds_left_pair, .note = {E7_LOAD, true}, .ticks = WIN_ANIMATION_TICKS},
    {.leds = &leds_diag_a, .note = {G7_LOAD, true}, .ticks = WIN_ANIMATION_TICKS},
    {.leds = &leds_diag_b, .note = {C8_LOAD, true}, .ticks = WIN_ANIMATION_TICKS},
    {.leds = &leds_all, .note = {G7_LOAD, true}, .ticks = WIN_ANIMATION_TICKS},
    {.leds = &leds_white, .note = {C8_LOAD, true}, .ticks = WIN_ANIMATION_TICKS},
    {.leds = &leds_off, .note = {G7_LOAD, false}, .ticks = 4},
};

// bonus: interesting LED patterns (lose animation)
static const animation_frame_t lose_animation[] = {
    {.leds = &leds_right_pair, .note = {G6_LOAD, true}, .ticks = LOSE_ANIMATION_TICKS},
    {.leds = &leds_left_pair, .note = {C7_LOAD, true}, .ticks = LOSE_ANIMATION_TICKS},
    {.leds = &leds_off, .note = {G6_LOAD, false}, .ticks = 6},
    {.leds = &leds_diag_b, .note = {G6_LOAD, true}, .ticks = LOSE_ANIMATION_TICKS},
    {.leds = &leds_diag_a, .note = {C7_LOAD, true}, .ticks = LOSE_ANIMATION_TICKS},
    {.leds = &leds_off, .note = {G6_LOAD, false}, .ticks = 6},
};

// bonus: fastest performance tracking (celebration when you beat best time)
static const animation_frame_t record_animation[] = {
    {.leds = &leds_white, .note = {C8_LOAD, true}, .ticks = RECORD_ANIMATION_TICKS},
    {.leds = &leds_diag_a, .note = {G7_LOAD, true}, .ticks = RECORD_ANIMATION_TICKS},
    {.leds = &leds_diag_b, .note = {E7_LOAD, true}, .ticks = RECORD_ANIMATION_TICKS},
    {.leds = &leds_all, .note = {C8_LOAD, true}, .ticks = RECORD_ANIMATION_TICKS},
    {.leds = &leds_right_pair, .note = {G7_LOAD, true}, .ticks = RECORD_ANIMATION_TICKS},
    {.leds = &leds_left_pair, .note = {E7_LOAD, true}, .ticks = RECORD_ANIMATION_TICKS},
    {.leds = &leds_off, .note = {C8_LOAD, false}, .ticks = 4},
};

// reusable message buffer for accel single-led output
static leds_message_t g_accel_led_message;

static button_t UpdateButton(button_t button, uint32_t input, uint32_t mask)
{
    button_t new_button = button;

    if ((input & mask) == 0) {
        switch (button.state) {
            case BUTTON_IDLE:
                new_button.state = BUTTON_BOUNCING;
                new_button.depressed_counter = 1;
                break;
            case BUTTON_BOUNCING:
                new_button.depressed_counter = button.depressed_counter + 1;
                if (new_button.depressed_counter > BUTTON_BOUNCE_LIMIT) {
                    new_button.state = BUTTON_PRESS;
                }
                break;
            case BUTTON_PRESS:
            default:
                break;
        }
    } else {
        new_button.state = BUTTON_IDLE;
        new_button.depressed_counter = 0;
    }

    return new_button;
}

static void SetIdleOutputs(state_t *state)
{
    state->buzzer.sound_on = false;
    state->leds = &leds_off;
}

static void SetButtonOutputs(state_t *state, uint8_t button_index)
{
    if (button_index >= BUTTON_COUNT) {
        SetIdleOutputs(state);
        return;
    }

    state->buzzer.period = button_periods[button_index];
    state->buzzer.sound_on = true;
    state->leds = button_leds[button_index];
}

static void SetAnimationOutputs(state_t *state, const animation_frame_t *frame)
{
    state->buzzer = frame->note;
    state->leds = frame->leds;
}

static uint8_t GetPressedEdge(const state_t *old_state, const state_t *new_state)
{
    for (int i = 0; i < BUTTON_COUNT; i++) {
        if ((old_state->buttons[i].state != BUTTON_PRESS) &&
            (new_state->buttons[i].state == BUTTON_PRESS)) {
            return (uint8_t)i;
        }
    }

    return NO_BUTTON;
}

static uint8_t GetHeldButton(const state_t *state)
{
    for (int i = 0; i < BUTTON_COUNT; i++) {
        if (state->buttons[i].state == BUTTON_PRESS) {
            return (uint8_t)i;
        }
    }

    return NO_BUTTON;
}

static uint8_t CountHeldButtons(const state_t *state)
{
    uint8_t held_count = 0;

    for (int i = 0; i < BUTTON_COUNT; i++) {
        if (state->buttons[i].state == BUTTON_PRESS) {
            held_count++;
        }
    }

    return held_count;
}

static bool IsAccelerometerComboHeld(const state_t *state)
{
    // bonus: accelerometer mode (SW1+SW4 chord to enter from boot / selection)
    return (state->buttons[0].state == BUTTON_PRESS) &&
           (state->buttons[3].state == BUTTON_PRESS);
}

static int32_t Abs32(int32_t value)
{
    if (value < 0) {
        return -value;
    }

    return value;
}

static uint64_t GetMagnitudeSq(int32_t x_value, int32_t y_value, int32_t z_value)
{
    return ((uint64_t)((int64_t)x_value * x_value)) +
           ((uint64_t)((int64_t)y_value * y_value)) +
           ((uint64_t)((int64_t)z_value * z_value));
}

static uint8_t GetAccelerometerLedIndex(state_t *state)
{
    int32_t x_value = state->accel_filtered_x;
    int32_t y_value = state->accel_filtered_y;
    int32_t tilt_total = Abs32(x_value) + Abs32(y_value);

    if (tilt_total < ACCEL_DIRECTION_THRESHOLD) {
        return state->accel_led_index;
    }

    // bonus: accelerometer mode (tilt → which LED is “up”)
    // 4-sector mapping with extra room for led1
    if ((x_value < ACCEL_LED1_X_EXPAND) && (y_value < ACCEL_LED1_Y_EXPAND)) {
        return 0;
    }

    if ((x_value < 0) && (y_value >= 0)) {
        return 1;
    }
    if ((x_value >= 0) && (y_value >= 0)) {
        return 2;
    }
    return 3;
}

static void SetAccelerometerOutputs(state_t *state, uint8_t led_index, uint8_t color_level)
{
    uint8_t red = 0x00;
    uint8_t green = 0x00;
    uint8_t blue = 0x00;

    if (color_level == 0) {
        green = 0xC0;
    } else if (color_level == 1) {
        red = 0xB0;
        green = 0x80;
    } else {
        red = 0xD0;
    }

    SetSingleLedColor(
        &g_accel_led_message,
        led_index,
        red,
        green,
        blue,
        ACCEL_LED_BRIGHTNESS);

    state->buzzer.sound_on = false;
    state->leds = &g_accel_led_message;
}

// bonus: accelerometer mode (WHO_AM_I failure / SPI debug on LEDs)
// ai assisted 
static void SetWhoAmIDebugOutput(state_t *state)
{
    // pack who_am_i bits into led index + rgb bits for quick field debug
    uint8_t who_am_i = AccelerometerGetLastWhoAmI();
    uint8_t led_index = (uint8_t)((who_am_i >> 3) & 0x03);
    uint8_t red = (who_am_i & 0x01U) ? 0xD0 : 0x00;
    uint8_t green = (who_am_i & 0x02U) ? 0xD0 : 0x00;
    uint8_t blue = (who_am_i & 0x04U) ? 0xD0 : 0x00;

    if (who_am_i == 0x00) {
        // all-zero read marker
        led_index = 0;
        red = 0x00;
        green = 0x00;
        blue = 0xD0;
    } else if (who_am_i == 0xFF) {
        // all-one read marker
        led_index = 3;
        red = 0x90;
        green = 0x90;
        blue = 0x90;
    }

    SetSingleLedColor(
        &g_accel_led_message,
        led_index,
        red,
        green,
        blue,
        ACCEL_LED_BRIGHTNESS);

    state->buzzer.sound_on = false;
    state->leds = &g_accel_led_message;
}

static void StartAccelerometerMode(state_t *state)
{
    // bonus: accelerometer mode (optional lazy init)
    // lazy init keeps boot path fast if accel mode is never used
    if (!AccelerometerAvailable()) {
        InitializeAccelerometer();
    }

    state->phase = PHASE_ACCELEROMETER_MODE;
    state->active_button = NO_BUTTON;
    state->phase_ticks = 0;
    state->animation_frame = 0;
    state->accel_filtered_x = 0;
    state->accel_filtered_y = 0;
    state->accel_filtered_z = 0;
    state->accel_baseline_mag_sq = 0;
    state->accel_baseline_sum_count = 0;
    state->accel_led_index = 0;
    SetAccelerometerOutputs(state, 0, 0);
}

// ai assisted
static void UpdateAccelerometerMode(state_t *state)
{
    // bonus: accelerometer mode (sample, orientation LED, magnitude color)
    accelerometer_sample_t sample;
    uint64_t magnitude_sq;
    uint64_t baseline_sq;
    uint8_t color_level = 0;
    uint8_t accel_debug_status;

    if (!AccelerometerReadSample(&sample)) {
        accel_debug_status = AccelerometerGetDebugStatus();
        switch (accel_debug_status) {
            case ACCEL_DEBUG_WHOAMI_FAIL:
                // show raw who_am_i bits for spi debug
                SetWhoAmIDebugOutput(state);
                break;
            case ACCEL_DEBUG_CONFIG_WRITE_FAIL:
                // led3 yellow = config write fail
                SetSingleLedColor(&g_accel_led_message, 2, 0xC0, 0x80, 0x00, ACCEL_LED_BRIGHTNESS);
                break;
            case ACCEL_DEBUG_CONFIG_READ_FAIL:
                // led4 magenta = config read fail
                SetSingleLedColor(&g_accel_led_message, 3, 0x90, 0x00, 0x90, ACCEL_LED_BRIGHTNESS);
                break;
            case ACCEL_DEBUG_SAMPLE_READ_FAIL:
                // led1 cyan = sample read fail
                SetSingleLedColor(&g_accel_led_message, 0, 0x00, 0x90, 0x90, ACCEL_LED_BRIGHTNESS);
                break;
            default:
                // led1 white = unknown accel fail
                SetSingleLedColor(&g_accel_led_message, 0, 0x80, 0x80, 0x80, ACCEL_LED_BRIGHTNESS);
                break;
        }
        state->buzzer.sound_on = false;
        state->leds = &g_accel_led_message;
        return;
    }

    state->accel_filtered_x =
        ((state->accel_filtered_x * (ACCEL_FILTER_DIVISOR - 1)) + sample.x) / ACCEL_FILTER_DIVISOR;
    state->accel_filtered_y =
        ((state->accel_filtered_y * (ACCEL_FILTER_DIVISOR - 1)) + sample.y) / ACCEL_FILTER_DIVISOR;
    state->accel_filtered_z =
        ((state->accel_filtered_z * (ACCEL_FILTER_DIVISOR - 1)) + sample.z) / ACCEL_FILTER_DIVISOR;

    state->accel_led_index = GetAccelerometerLedIndex(state);

    magnitude_sq = GetMagnitudeSq(
        state->accel_filtered_x,
        state->accel_filtered_y,
        state->accel_filtered_z);

    if (state->accel_baseline_sum_count < ACCEL_CALIBRATION_SAMPLES) {
        // quick baseline so color maps to relative g spikes
        state->accel_baseline_mag_sq += magnitude_sq;
        state->accel_baseline_sum_count++;
        SetSingleLedColor(
            &g_accel_led_message,
            state->accel_led_index,
            0x80,
            0x80,
            0x80,
            ACCEL_LED_BRIGHTNESS);
        state->buzzer.sound_on = false;
        state->leds = &g_accel_led_message;
        return;
    }

    baseline_sq = state->accel_baseline_mag_sq / state->accel_baseline_sum_count;
    if (baseline_sq == 0) {
        baseline_sq = 1;
    }

    if (magnitude_sq > ((baseline_sq * 21) / 10)) {
        color_level = 2;
    } else if (magnitude_sq > ((baseline_sq * 15) / 10)) {
        color_level = 1;
    }

    SetAccelerometerOutputs(state, state->accel_led_index, color_level);
}

// bonus: fastest performance tracking (ticks counted toward best-time comparison)
static bool CountScoreTick(game_phase_t phase)
{
    switch (phase) {
        case PHASE_SEQUENCE_ON:
        case PHASE_SEQUENCE_OFF:
        case PHASE_PLAYER_INPUT:
        case PHASE_PLAYER_RELEASE:
        case PHASE_NEXT_ROUND_DELAY:
            return true;
        default:
            return false;
    }
}

// bonus: user-selectable difficulty (sequence pace and input timeout lookups)
static uint16_t GetSequenceOnTicks(const state_t *state)
{
    return difficulty_sequence_on[state->selected_difficulty];
}

static uint16_t GetSequenceOffTicks(const state_t *state)
{
    return difficulty_sequence_off[state->selected_difficulty];
}

static uint16_t GetPlayerTimeoutTicks(const state_t *state)
{
    return difficulty_timeout[state->selected_difficulty];
}

static void FillRandomSequence(state_t *state)
{
    uint16_t seed = state->startup_seed_ticks;
    uint16_t button_timing_mix = 0;

    // mix in button hold timing from boot so seed changes more across runs
    for (int i = 0; i < BUTTON_COUNT; i++) {
        button_timing_mix ^= (uint16_t)(state->buttons[i].depressed_counter << (i * 3));
    }
    seed ^= button_timing_mix;
    seed ^= (uint16_t)((state->selected_difficulty + 1) << 10);

    if (seed == 0) {
        seed = 1;
    }

    srand(seed);

    for (int i = 0; i < SIMON_MAX_SEQUENCE; i++) {
        state->simon_sequence[i] = (uint8_t)rand();
    }
}

static void GetAnimationData(
    game_phase_t phase,
    const animation_frame_t **animation,
    uint8_t *animation_length)
{
    switch (phase) {
        case PHASE_WIN_ANIMATION:
            *animation = win_animation;
            *animation_length = (uint8_t)(sizeof(win_animation) / sizeof(win_animation[0]));
            break;
        case PHASE_LOSE_ANIMATION:
            *animation = lose_animation;
            *animation_length = (uint8_t)(sizeof(lose_animation) / sizeof(lose_animation[0]));
            break;
        case PHASE_RECORD_ANIMATION:
            *animation = record_animation;
            *animation_length = (uint8_t)(sizeof(record_animation) / sizeof(record_animation[0]));
            break;
        case PHASE_BOOT_ANIMATION:
        default:
            *animation = boot_animation;
            *animation_length = (uint8_t)(sizeof(boot_animation) / sizeof(boot_animation[0]));
            break;
    }
}

static void StartLoopingAnimation(state_t *state, game_phase_t phase)
{
    const animation_frame_t *animation;
    uint8_t animation_length;

    GetAnimationData(phase, &animation, &animation_length);
    (void)animation_length;
    state->phase = phase;
    state->animation_frame = 0;
    state->phase_ticks = animation[0].ticks;
    SetAnimationOutputs(state, &animation[0]);
}

static void AdvanceLoopingAnimation(state_t *state, game_phase_t phase)
{
    const animation_frame_t *animation;
    const animation_frame_t *frame;
    uint8_t animation_length;

    GetAnimationData(phase, &animation, &animation_length);
    frame = &animation[state->animation_frame];
    SetAnimationOutputs(state, frame);

    if (state->phase_ticks > 1) {
        state->phase_ticks--;
        return;
    }

    state->animation_frame++;
    if (state->animation_frame >= animation_length) {
        state->animation_frame = 0;
    }

    state->phase_ticks = animation[state->animation_frame].ticks;
}

static void ResetToBootAnimation(state_t *state)
{
    state->current_round_length = 0;
    state->playback_index = 0;
    state->player_index = 0;
    state->active_button = NO_BUTTON;
    state->current_game_ticks = 0;
    state->accel_filtered_x = 0;
    state->accel_filtered_y = 0;
    state->accel_filtered_z = 0;
    state->accel_baseline_mag_sq = 0;
    state->accel_baseline_sum_count = 0;
    StartLoopingAnimation(state, PHASE_BOOT_ANIMATION);
}

static void StartNewGame(state_t *state)
{
    FillRandomSequence(state);
    state->current_round_length = 1;
    state->playback_index = 0;
    state->player_index = 0;
    state->active_button = NO_BUTTON;
    state->phase_ticks = 0;
    state->animation_frame = 0;
    state->current_game_ticks = 0;
}

state_t GetInitialState(void)
{
    state_t state = {0};

    for (int i = 0; i < BUTTON_COUNT; i++) {
        state.buttons[i].state = BUTTON_IDLE;
    }

    state.buzzer.period = G7_LOAD;
    state.buzzer.sound_on = false;
    state.leds = &leds_off;
    state.active_button = NO_BUTTON;
    state.selected_difficulty = 1;
    state.startup_seed_ticks = 1;
    state.best_win_ticks = 0;
    state.current_game_ticks = 0;
    state.accel_led_index = 0;
    StartLoopingAnimation(&state, PHASE_BOOT_ANIMATION);

    return state;
}

state_t GetNextState(state_t current_state, uint32_t input)
{
    state_t new_state = current_state;
    uint8_t pressed_button;
    uint8_t held_button;
    uint8_t held_count;

    for (int i = 0; i < BUTTON_COUNT; i++) {
        new_state.buttons[i] = UpdateButton(current_state.buttons[i], input, button_mask[i]);
    }

    pressed_button = GetPressedEdge(&current_state, &new_state);
    held_button = GetHeldButton(&new_state);
    held_count = CountHeldButtons(&new_state);

    if (new_state.startup_seed_ticks != 0xFFFF) {
        new_state.startup_seed_ticks++;
    }

    if ((current_state.phase != PHASE_ACCELEROMETER_MODE) &&
        IsAccelerometerComboHeld(&new_state)) {
        // bonus: accelerometer mode (enter from boot animation via SW1+SW4)
        StartAccelerometerMode(&new_state);
        return new_state;
    }

    if (CountScoreTick(current_state.phase)) {
        new_state.current_game_ticks++;
    }

    SetIdleOutputs(&new_state);

    switch (current_state.phase) {
        case PHASE_BOOT_ANIMATION:
            if (pressed_button != NO_BUTTON) {
                new_state.phase = PHASE_BOOT_SELECTION;
                new_state.active_button = pressed_button;
                SetButtonOutputs(&new_state, pressed_button);
            } else {
                AdvanceLoopingAnimation(&new_state, PHASE_BOOT_ANIMATION);
            }
            break;

        case PHASE_BOOT_SELECTION:
            // bonus: user-selectable difficulty (which button you start from sets level)
            if (IsAccelerometerComboHeld(&new_state)) {
                StartAccelerometerMode(&new_state);
            } else if (held_button != NO_BUTTON) {
                if (new_state.active_button == NO_BUTTON) {
                    new_state.active_button = held_button;
                }
                SetButtonOutputs(&new_state, held_button);
            } else if (current_state.active_button != NO_BUTTON) {
                // bonus: user-selectable difficulty (commit level from held start button)
                new_state.selected_difficulty = current_state.active_button;
                StartNewGame(&new_state);
                new_state.phase = PHASE_START_DELAY;
                new_state.phase_ticks = START_DELAY_TICKS;
            } else {
                new_state.phase = PHASE_BOOT_ANIMATION;
                AdvanceLoopingAnimation(&new_state, PHASE_BOOT_ANIMATION);
            }
            break;

        case PHASE_WAIT_START_RELEASE:
            if (held_button != NO_BUTTON) {
                new_state.active_button = held_button;
                SetButtonOutputs(&new_state, held_button);
            } else {
                new_state.active_button = NO_BUTTON;
                new_state.phase = PHASE_START_DELAY;
                new_state.phase_ticks = START_DELAY_TICKS;
            }
            break;

        case PHASE_START_DELAY:
            if (current_state.phase_ticks > 1) {
                new_state.phase_ticks = current_state.phase_ticks - 1;
            } else {
                new_state.phase = PHASE_SEQUENCE_ON;
                new_state.phase_ticks = GetSequenceOnTicks(&new_state);
                new_state.playback_index = 0;
            }
            break;

        case PHASE_SEQUENCE_ON:
            SetButtonOutputs(&new_state, current_state.simon_sequence[current_state.playback_index]);
            if (current_state.phase_ticks > 1) {
                new_state.phase_ticks = current_state.phase_ticks - 1;
            } else {
                new_state.phase = PHASE_SEQUENCE_OFF;
                new_state.phase_ticks = GetSequenceOffTicks(&new_state);
            }
            break;

        case PHASE_SEQUENCE_OFF:
            if (current_state.phase_ticks > 1) {
                new_state.phase_ticks = current_state.phase_ticks - 1;
            } else if ((current_state.playback_index + 1) < current_state.current_round_length) {
                new_state.playback_index = current_state.playback_index + 1;
                new_state.phase = PHASE_SEQUENCE_ON;
                new_state.phase_ticks = GetSequenceOnTicks(&new_state);
            } else {
                new_state.playback_index = 0;
                new_state.player_index = 0;
                new_state.phase = PHASE_PLAYER_INPUT;
                new_state.phase_ticks = GetPlayerTimeoutTicks(&new_state);
            }
            break;

        case PHASE_PLAYER_INPUT:
            if (pressed_button != NO_BUTTON) {
                if (pressed_button == current_state.simon_sequence[current_state.player_index]) {
                    new_state.active_button = pressed_button;
                    new_state.phase = PHASE_PLAYER_RELEASE;
                    SetButtonOutputs(&new_state, pressed_button);
                } else {
                    StartLoopingAnimation(&new_state, PHASE_LOSE_ANIMATION);
                }
            } else if (held_button != NO_BUTTON) {
                SetButtonOutputs(&new_state, held_button);
            } else if (current_state.phase_ticks > 1) {
                new_state.phase_ticks = current_state.phase_ticks - 1;
            } else {
                StartLoopingAnimation(&new_state, PHASE_LOSE_ANIMATION);
            }
            break;

        case PHASE_PLAYER_RELEASE:
            if (held_button == current_state.active_button) {
                SetButtonOutputs(&new_state, held_button);
            } else if ((current_state.player_index + 1) >= current_state.current_round_length) {
                new_state.active_button = NO_BUTTON;
                if (current_state.current_round_length >= SIMON_MAX_SEQUENCE) {
                    // bonus: fastest performance tracking (new best vs. earlier wins this session)
                    if ((current_state.best_win_ticks == 0) ||
                        (current_state.current_game_ticks < current_state.best_win_ticks)) {
                        new_state.best_win_ticks = current_state.current_game_ticks;
                        StartLoopingAnimation(&new_state, PHASE_RECORD_ANIMATION);
                    } else {
                        StartLoopingAnimation(&new_state, PHASE_WIN_ANIMATION);
                    }
                } else {
                    new_state.current_round_length = current_state.current_round_length + 1;
                    new_state.player_index = 0;
                    new_state.playback_index = 0;
                    new_state.phase = PHASE_NEXT_ROUND_DELAY;
                    new_state.phase_ticks = NEXT_ROUND_DELAY_TICKS;
                    new_state.leds = &leds_white;
                }
            } else {
                new_state.active_button = NO_BUTTON;
                new_state.player_index = current_state.player_index + 1;
                new_state.phase = PHASE_PLAYER_INPUT;
                new_state.phase_ticks = GetPlayerTimeoutTicks(&new_state);
            }
            break;

        case PHASE_NEXT_ROUND_DELAY:
            new_state.leds = &leds_white;
            if (current_state.phase_ticks > 1) {
                new_state.phase_ticks = current_state.phase_ticks - 1;
            } else {
                new_state.phase = PHASE_SEQUENCE_ON;
                new_state.phase_ticks = GetSequenceOnTicks(&new_state);
                new_state.playback_index = 0;
            }
            break;

        case PHASE_WIN_ANIMATION:
        case PHASE_LOSE_ANIMATION:
        case PHASE_RECORD_ANIMATION:
            // bonus: reset via multiple buttons pressed simultaneously
            if (held_count >= 2) {
                ResetToBootAnimation(&new_state);
            } else {
                AdvanceLoopingAnimation(&new_state, current_state.phase);
            }
            break;

        case PHASE_ACCELEROMETER_MODE:
            // bonus: reset via multiple buttons pressed simultaneously
            if (held_count >= 2) {
                ResetToBootAnimation(&new_state);
            } else {
                UpdateAccelerometerMode(&new_state);
            }
            break;

        default:
            ResetToBootAnimation(&new_state);
            break;
    }

    return new_state;
}

void SetBuzzerState(buzzer_state_t buzzer)
{
    if (buzzer.sound_on) {
        EnableBuzzer();
    } else {
        DisableBuzzer();
    }

    SetBuzzerPeriod(buzzer.period);
}

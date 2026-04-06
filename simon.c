
/*
 * Copyright (c) 2026, Caleb Kemere
 * All rights reserved, see LICENSE.md
 *
 */

#include <ti/devices/msp/msp.h>
#include "delay.h"
#include "buttons.h"
#include "timing.h"
#include "buzzer.h"
#include "leds.h"
#include "colors.h"
#include "accelerometer.h"
#include "state_machine_logic.h"

int message_len = sizeof(leds_message_t)/sizeof(uint16_t);

int main(void)
{
    // init all hw blocks once on boot
    InitializeButtonGPIO();
    InitializeBuzzer();
    InitializeLEDInterface();
    // bonus: accelerometer mode (driver init; mode entered from state machine)
    InitializeAccelerometer();
    InitializeTimerG0();

    DisableBuzzer();

    state_t state = GetInitialState();

    SetTimerG0Delay(PERIOD);
    EnableTimerG0();

    while (1) {
        if (timer_wakeup) {
            uint32_t input;

            // one state-machine step per timer tick
            timer_wakeup = false;
            input = GPIOA->DIN31_0 & (SW1 + SW2 + SW3 + SW4);
            state = GetNextState(state, input);
            SetBuzzerState(state.buzzer);

            while (!SendSPIMessage((uint16_t *)state.leds, message_len)) {
                // wait for previous spi frame to finish
            }
        }

        // sleep until next irq to save power
        __WFI();
    }

}


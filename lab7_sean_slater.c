// Sean C Slater
// 2021

// CSE 3442
// Lab 7

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "tm4c123gh6pm.h"

// pin defines
#define PIN_4 16
#define PIN_5 32
#define PIN_6 64
#define PIN_7 128

// Initialize Hardware
void initHw() {
    // set up 40MHz
    SYSCTL_RCC_R = SYSCTL_RCC_XTAL_16MHZ | SYSCTL_RCC_OSCSRC_MAIN | SYSCTL_RCC_USESYSDIV | (4 << SYSCTL_RCC_SYSDIV_S);

    // enable clocks
    SYSCTL_RCGCPWM_R |= SYSCTL_RCGCPWM_R0;                              // enable clocks to PWM0
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R1;                            // enable clocks to gpio port b
    _delay_cycles(3);

    // configure pins
    GPIO_PORTB_AFSEL_R |= PIN_4 | PIN_5 | PIN_6 | PIN_7;                // alternative function select for pins 4-7
    GPIO_PORTB_PCTL_R &= ~(GPIO_PCTL_PB6_M | GPIO_PCTL_PB7_M);          // clear bits
    GPIO_PORTB_PCTL_R &= ~(GPIO_PCTL_PB4_M | GPIO_PCTL_PB5_M);
    GPIO_PORTB_PCTL_R |= GPIO_PCTL_PB6_M0PWM0 | GPIO_PCTL_PB7_M0PWM1;   // set for alt function selection
    GPIO_PORTB_PCTL_R |= GPIO_PCTL_PB4_M0PWM2 | GPIO_PCTL_PB5_M0PWM3;
    GPIO_PORTB_DEN_R |= PIN_4 | PIN_5 | PIN_6 | PIN_7;                  // digital enable pins 6 & 7
}

void initializePwm(void) {
    // ~19.53 kHz square wave, 50% duty cycle default
    SYSCTL_RCC_R |= SYSCTL_RCC_USEPWMDIV;                               // turn on PWM
    SYSCTL_RCC_R |= SYSCTL_RCC_PWMDIV_2;                                // set PWM clock to 20Mhz

    // configure generator 0
    PWM0_0_CTL_R = 0;                                                   // set updates to be immediate
    PWM0_0_GENA_R = PWM_0_GENA_ACTCMPAD_ZERO | PWM_0_GENA_ACTLOAD_ONE;  // set low output for compare values, and high for load value
    PWM0_0_GENB_R = PWM_0_GENB_ACTCMPAD_ZERO | PWM_0_GENB_ACTLOAD_ONE;
    PWM0_0_LOAD_R = 1000;                                               // 20MHz / 20kHz = 1000, set load value to 1000
    PWM0_0_CMPA_R = 500;                                                // default will be a 50% duty cycle
    PWM0_0_CMPB_R = 500;
    PWM0_0_CTL_R = 1;                                                   // turn on PWM0

    // configure generator 1
    PWM0_1_CTL_R = 0;
    PWM0_1_GENA_R = PWM_1_GENA_ACTCMPAD_ZERO | PWM_1_GENA_ACTLOAD_ONE;
    PWM0_1_GENB_R = PWM_1_GENB_ACTCMPAD_ZERO | PWM_1_GENB_ACTLOAD_ONE;
    PWM0_1_LOAD_R = 1000;
    PWM0_1_CMPA_R = 500;
    PWM0_1_CMPB_R = 500;
    PWM0_1_CTL_R = 1;

    // PWM finalize
    PWM0_INVERT_R = PWM_INVERT_PWM0INV | PWM_INVERT_PWM1INV | PWM_INVERT_PWM2INV | PWM_INVERT_PWM1INV;
                                                                        // invert outputs
    PWM0_ENABLE_R = PWM_ENABLE_PWM0EN | PWM_ENABLE_PWM1EN | PWM_ENABLE_PWM2EN | PWM_ENABLE_PWM3EN;
                                                                        // enable outputs on PWM0-3
}

void setPwmDutyCycle(uint8_t id, uint16_t pwmA, uint16_t pwmB) {
    // input will be out of 100, e.g. 80% will be 80
    PWM0_0_CTL_R = 0;                                                   // set immediate updates to parameters
    PWM0_1_CTL_R = 0;

    int load_val = PWM0_0_LOAD_R;                                       // calculate duty cycle
    int cmpa_val = (load_val * pwmA) / 100;
    int cmpb_val = (load_val * pwmB) / 100;

    // check if calling for output high
    if (cmpa_val == load_val)
        cmpa_val--;
    if (cmpb_val == load_val)
        cmpb_val--;

    if (id) {
        // id=1, set 1a and 1b
        PWM0_1_CMPA_R = cmpa_val;                                       // set duty cycle
        PWM0_1_CMPB_R = cmpb_val;
    } else {
        // id=0, set 0a and 0b
        PWM0_0_CMPA_R = cmpa_val;                                       // set duty cycle
        PWM0_0_CMPB_R = cmpb_val;
    }

    PWM0_0_CTL_R = 1;                                                   // reset
    PWM0_1_CTL_R = 1;
}

// main (obviously)
int main(void) {
    // init
    initHw();
    initializePwm();

    // lab 7 stuff
    /* mapping:
                0:  A = M0PWM0 (B6)
                    B = M0PWM1 (B7)
                1:  A = M0PWM2 (B4)
                    B = M0PWM3 (B5)    */

    // uncomment the one you wish to test
    //setPwmDutyCycle(0, 80, 0);                                          // 80% output on pwmA, low on pwmB
    //setPwmDutyCycle(1, 50, 0);                                          // 50% output on pwmA, low on pwmB
    //setPwmDutyCycle(0, 90, 100);                                        // 80% output on pwmA, high on pwmB
    //setPwmDutyCycle(1, 0, 80);                                          // Low output on pwmA, 80% on pwmB
    //setPwmDutyCycle(0, 0, 50);                                          // Low output on pwmA, 50% on pwmB
    //setPwmDutyCycle(1, 100, 80);                                        // High output on pwmA, 80% on pwmB

    setPwmDutyCycle(0, 30, 70);

    while(true);
}

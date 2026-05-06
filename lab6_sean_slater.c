// Sean C Slater
// 2021

// CSE 3442
// Lab 6

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include "tm4c123gh6pm.h"

// UART0 defines
#define UART_TX_MASK 2
#define UART_RX_MASK 1

// pin defines
#define PIN_4 16
#define PIN_6 64

// Initialize Hardware
void initHw() {
    // set up 40MHz
    SYSCTL_RCC_R = SYSCTL_RCC_XTAL_16MHZ | SYSCTL_RCC_OSCSRC_MAIN | SYSCTL_RCC_USESYSDIV | (4 << SYSCTL_RCC_SYSDIV_S);

    // enable clocks
    SYSCTL_RCGCWTIMER_R |= SYSCTL_RCGCWTIMER_R1 | SYSCTL_RCGCWTIMER_R0; // enable clocks to wide timers
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R2;                            // enable clocks to gpio port c
    _delay_cycles(3);

    // configure pins
    // two pins will be clock in
    GPIO_PORTC_AFSEL_R |= PIN_4;                                        // alternative function for pin 4
    GPIO_PORTC_AFSEL_R |= PIN_6;                                        // alternative function for pin 6
    GPIO_PORTC_PCTL_R &= ~(GPIO_PCTL_PC6_M | GPIO_PCTL_PC4_M);          // clear bits
    GPIO_PORTC_PCTL_R |= GPIO_PCTL_PC6_WT1CCP0 | GPIO_PCTL_PC4_WT0CCP0; // set bits
                                                                        // set alt functions to wtimer0/1 (note, no OR= operation)
    GPIO_PORTC_DEN_R |= PIN_4 | PIN_6;                                  // digital enable pins 4&6

    // configure timer 0
    WTIMER0_CTL_R &= ~TIMER_CTL_TAEN;                                   // disable timer before configure
    WTIMER0_CFG_R = 4;                                                  // configure as 32-bit counter (A only)
    WTIMER0_TAMR_R = TIMER_TAMR_TAMR_CAP | TIMER_TAMR_TACDIR;           // configure for edge count mode, count up
    WTIMER0_IMR_R = 0;                                                  // turn-off interrupts
    WTIMER0_TAV_R = 0;                                                  // zero counter for first period
    WTIMER0_CTL_R |= TIMER_CTL_TAEN;                                    // turn-on counter
    NVIC_EN3_R &= ~(1 << (INT_WTIMER1A-16-94));                         // turn-off interrupt 110 (WTIMER0A)

    // configure timer 1
    WTIMER1_CTL_R &= ~TIMER_CTL_TAEN;                                   // disable timer before configure
    WTIMER1_CFG_R = 4;                                                  // configure as 32-bit counter (A only)
    WTIMER1_TAMR_R = TIMER_TAMR_TAMR_CAP | TIMER_TAMR_TACDIR;           // configure for edge count mode, count up
    WTIMER1_IMR_R = 0;                                                  // turn-off interrupts
    WTIMER1_TAV_R = 0;                                                  // zero counter for first period
    WTIMER1_CTL_R |= TIMER_CTL_TAEN;                                    // turn-on counter
    NVIC_EN3_R &= ~(1 << (INT_WTIMER1A-16-96));                         // turn-off interrupt 112 (WTIMER1A)
}

// Initialize UART0
void initUart0() {
    // Enable clocks
    SYSCTL_RCGCUART_R |= SYSCTL_RCGCUART_R0;
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R0;
    _delay_cycles(3);

    // Configure UART0 pins
    GPIO_PORTA_DIR_R |= UART_TX_MASK;                                   // enable output on UART0 TX pin
    GPIO_PORTA_DIR_R &= ~UART_RX_MASK;                                  // enable input on UART0 RX pin
    GPIO_PORTA_DEN_R |= UART_TX_MASK | UART_RX_MASK;                    // enable digital on UART0 pins
    GPIO_PORTA_AFSEL_R |= UART_TX_MASK | UART_RX_MASK;                  // use peripheral to drive PA0, PA1
    GPIO_PORTA_PCTL_R &= ~(GPIO_PCTL_PA1_M | GPIO_PCTL_PA0_M);          // clear bits 0-7
    GPIO_PORTA_PCTL_R |= GPIO_PCTL_PA1_U0TX | GPIO_PCTL_PA0_U0RX;       // select UART0 to drive pins PA0 and PA1: default, added for clarity

    // Configure UART0 to 115200 baud, 8N1 format as DEFAULT
    UART0_CTL_R = 0;                                                    // turn-off UART0 to allow safe programming
    UART0_CC_R = UART_CC_CS_SYSCLK;                                     // use system clock (40 MHz)
    UART0_IBRD_R = 21;                                                  // set integer (115200 baud)
    UART0_FBRD_R = 45;                                                  // set fraction
    UART0_LCRH_R = UART_LCRH_WLEN_8 | UART_LCRH_FEN;                    // configure for 8N1 w/ 16-level FIFO
    UART0_CTL_R = UART_CTL_TXE | UART_CTL_RXE | UART_CTL_UARTEN;        // enable TX, RX, and module
}

// Blocking function that writes a serial character when the UART buffer is not full
void putcUart0(char c) {
    while (UART0_FR_R & UART_FR_TXFF);                                  // wait if uart0 tx fifo full
    UART0_DR_R = c;                                                     // write character to fifo
}

// Blocking function that writes a string when the UART buffer is not full
void putsUart0(char* str) {
    uint8_t i = 0;
    while (str[i] != '\0')
        putcUart0(str[i++]);
}

// sets the current encoder position
void setEncoderPosition(uint8_t id, int32_t position) {
    if (id)
        WTIMER1_TAV_R = position;
    else
        WTIMER1_TAV_R = position;
}

// gets the current position
int32_t getEncoderPosition(uint8_t id) {
    if (id)
        return WTIMER1_TAV_R;                                           // return value in timer 1
    else
        return WTIMER0_TAV_R;                                           // return value in timer 0
}

// select increment mode
void selectEncoderIncMode(uint8_t id) {
    if (id) {
        WTIMER1_TAMR_R |= TIMER_TAMR_TACDIR;                            // set direction bit to 1 (up)
        //WTIMER1_TAMATCHR_R = 256;
    } else {
        WTIMER0_TAMR_R |= TIMER_TAMR_TACDIR;                            // set direction bit to 1 (up)
        //WTIMER0_TAMATCHR_R = 256;
    }
}

// select decrement mode
void selectEncoderDecMode(uint8_t id) {
    if (id) {
        WTIMER1_TAMR_R &= ~TIMER_TAMR_TACDIR;                           // set direction bit to 0 (up)
        WTIMER1_TAMATCHR_R = -256;
    } else {
        WTIMER0_TAMR_R &= ~TIMER_TAMR_TACDIR;                           // set direction bit to 0 (up)
        WTIMER0_TAMATCHR_R = -256;
    }
}

// main (obviously)
int main(void) {
    // init
    initHw();
    initUart0();

    // lab6 stuff
    char left_s[12];
    char right_s[12];

    setEncoderPosition(0, 0);                                           // zeros both counters
    setEncoderPosition(1, 0);

    selectEncoderIncMode(0);                                            // set both to inc
    selectEncoderIncMode(1);

    while (true) {
        if (getEncoderPosition(1) >= 10)                                // if counter hits 10, set to dec
            selectEncoderDecMode(1);
        if (getEncoderPosition(0) >= 10)
            selectEncoderDecMode(0);

        if (getEncoderPosition(1) <= -10)                               // if counter hits -10, set to inc
            selectEncoderIncMode(1);
        if (getEncoderPosition(0) <= -10)
            selectEncoderIncMode(0);

        if (getEncoderPosition(0) >= 10)                                // when id=0 hits 10, set to decrement
            selectEncoderDecMode(0);                                    // this seems redundant?

        int left = getEncoderPosition(0);                               // print out counters
        int right = getEncoderPosition(1);
        sprintf(left_s, "left:\t%d\t\t", left);
        sprintf(right_s, "right:\t%d\n\r", right);
        putsUart0(left_s);
        putsUart0(right_s);

        _delay_cycles(10e6);
    }
}

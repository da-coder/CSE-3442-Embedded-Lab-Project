// Sean C Slater
// 2021

// CSE 3442
// Lab 10

#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "tm4c123gh6pm.h"

// pin defines
#define PIN_0 1
#define PIN_2 4
#define PIN_3 8
#define PIN_4 16
#define PIN_5 32
#define PIN_6 64
#define PIN_7 128
#define PUSH_BUTTON_MASK 16                                         // pin 4

// UART
#define UART_TX_MASK 2
#define UART_RX_MASK 1

// bitband
#define _DRV8833_SLEEP_ (*((volatile uint32_t *)(0x42000000 + (0x400053FC-0x40000000)*32 + 0*4)))
#define TRIG (*((volatile uint32_t *)(0x42000000 + (0x400253FC-0x40000000)*32 + 2*4)))
#define ECHO (*((volatile uint32_t *)(0x42000000 + (0x400253FC-0x40000000)*32 + 3*4)))

// general defines
#define MAX_CHARS 80
#define MAX_FIELDS 5
#define MAX_INST 12

// structs
typedef struct _instruction
{
    uint8_t command;
    int8_t subcommand;
    int16_t argument;
} instruction;
typedef struct _USER_DATA
{
    char buffer[MAX_CHARS+1];
    uint8_t fieldCount;
    uint8_t fieldPosition[MAX_FIELDS];
    char fieldType[MAX_FIELDS];
} USER_DATA;

// global variable
char inst_chart[MAX_INST][MAX_CHARS] = {
    "forward",                                                          // 0
    "reverse",                                                          // 1
    "cw",                                                               // 2
    "ccw",                                                              // 3
    "wait",                                                             // 4
    "pause",                                                            // 5
    "stop",                                                             // 6
    "list",                                                             // 7
    "delete",                                                           // 8
    "insert",                                                           // 9
    "run",                                                              // 10
    "go"                                                                // 11
};
int args_chart[MAX_INST] = {
    0,                                                                  // 0
    0,                                                                  // 1
    0,                                                                  // 2
    0,                                                                  // 3
    1,                                                                  // 4
    1,                                                                  // 5
    0,                                                                  // 6
    0,                                                                  // 7
    1,                                                                  // 8
    1,                                                                  // 9
    0,                                                                  // 10
    2                                                                   // 11
};

// Initialize Hardware
void initHw() {
    // set up 40MHz
    SYSCTL_RCC_R = SYSCTL_RCC_XTAL_16MHZ | SYSCTL_RCC_OSCSRC_MAIN | SYSCTL_RCC_USESYSDIV | (4 << SYSCTL_RCC_SYSDIV_S);

    // enable clocks
    SYSCTL_RCGCPWM_R |= SYSCTL_RCGCPWM_R0;                              // enable clocks to PWM0
    SYSCTL_RCGCWTIMER_R |= SYSCTL_RCGCWTIMER_R1 | SYSCTL_RCGCWTIMER_R0; // enable clocks to wide timers
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R1;                            // enable clocks to gpio port b
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R2;                            // enable clocks to gpio port c
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R5;                            // enable clocks to gpio port f
    _delay_cycles(3);

    // configure pins on port B
    GPIO_PORTB_AFSEL_R |= PIN_4 | PIN_5 | PIN_6 | PIN_7;                // alternative function select for pins 4-7
    GPIO_PORTB_PCTL_R &= ~(GPIO_PCTL_PB6_M | GPIO_PCTL_PB7_M);          // clear bits
    GPIO_PORTB_PCTL_R &= ~(GPIO_PCTL_PB4_M | GPIO_PCTL_PB5_M);
    GPIO_PORTB_PCTL_R |= GPIO_PCTL_PB6_M0PWM0 | GPIO_PCTL_PB7_M0PWM1;   // set for alt function selection
    GPIO_PORTB_PCTL_R |= GPIO_PCTL_PB4_M0PWM2 | GPIO_PCTL_PB5_M0PWM3;
    GPIO_PORTB_DEN_R |= PIN_0 | PIN_4 | PIN_5 | PIN_6 | PIN_7;          // digital enable pins 6 & 7
    GPIO_PORTB_DIR_R |= PIN_0;                                          // set pin 0 as output
    GPIO_PORTB_PUR_R |= PIN_0;                                          // pull up resistor on pin 0

    // configure pins on port C
    GPIO_PORTC_AFSEL_R |= PIN_4;                                        // alternative function for pin 4
    GPIO_PORTC_AFSEL_R |= PIN_6;                                        // alternative function for pin 6
    GPIO_PORTC_PCTL_R &= ~(GPIO_PCTL_PC6_M | GPIO_PCTL_PC4_M);          // clear bits
    GPIO_PORTC_PCTL_R |= GPIO_PCTL_PC6_WT1CCP0 | GPIO_PCTL_PC4_WT0CCP0; // set bits
    GPIO_PORTC_PUR_R = PIN_4 | PIN_6;                                   // pull up resistor for gate drain in hall effect sensor
    GPIO_PORTC_DEN_R |= PIN_4 | PIN_6;                                  // digital enable pins 4&6

    // configure pins on port F
    GPIO_PORTF_DIR_R |= PIN_2;                                          // pin 2 is output
    GPIO_PORTF_DIR_R &= ~PIN_3;                                         // pin 3 is input
    GPIO_PORTF_DIR_R &= ~PUSH_BUTTON_MASK;                              // pin 4 is input
    GPIO_PORTF_DEN_R |= PIN_2 | PIN_3;                                  // enable pin 2 and 3
    GPIO_PORTF_DEN_R |= PUSH_BUTTON_MASK;                               // enable pushbutton
    GPIO_PORTF_PUR_R |= PUSH_BUTTON_MASK;                               // enable internal pull-up for push button

    // configure timer 0
    WTIMER0_CTL_R &= ~TIMER_CTL_TAEN;                                   // disable timer before configure
    WTIMER0_CFG_R = 4;                                                  // configure as 32-bit counter (A only)
    WTIMER0_TAMR_R = TIMER_TAMR_TAMR_CAP | TIMER_TAMR_TACDIR;           // configure for edge count mode, count up
    WTIMER0_IMR_R = 0;                                                  // turn-off interrupts
    WTIMER0_TAV_R = 0;                                                  // zero counter for first period
    WTIMER0_CTL_R |= TIMER_CTL_TAEN;                                    // turn-on counter
    WTIMER0_TAMATCHR_R = 0;
    NVIC_EN3_R &= ~(1 << (INT_WTIMER1A-16-94));                         // turn-off interrupt 110 (WTIMER0A)

    // configure timer 1
    WTIMER1_CTL_R &= ~TIMER_CTL_TAEN;                                   // disable timer before configure
    WTIMER1_CFG_R = 4;                                                  // configure as 32-bit counter (A only)
    WTIMER1_TAMR_R = TIMER_TAMR_TAMR_CAP | TIMER_TAMR_TACDIR;           // configure for edge count mode, count up
    WTIMER1_IMR_R = 0;                                                  // turn-off interrupts
    WTIMER1_TAV_R = 0;                                                  // zero counter for first period
    WTIMER1_CTL_R |= TIMER_CTL_TAEN;                                    // turn-on counter
    WTIMER1_TAMATCHR_R = 0;
    NVIC_EN3_R &= ~(1 << (INT_WTIMER1A-16-96));                         // turn-off interrupt 112 (WTIMER1A)
}

void initializePwm(void) {
    // ~19.53 kHz square wave, 50% duty cycle default
    SYSCTL_RCC_R |= SYSCTL_RCC_USEPWMDIV;                               // enable PWM
    SYSCTL_RCC_R |= SYSCTL_RCC_PWMDIV_2;                                // set PWM clock to 20Mhz

    // configure generator 0
    PWM0_0_CTL_R = 0;                                                   // set updates to instant, set to count down mode, disable
    PWM0_0_GENA_R = PWM_0_GENA_ACTCMPAD_ZERO | PWM_0_GENA_ACTLOAD_ONE;  // set low output for compare values, and high for load value
    PWM0_0_GENB_R = PWM_0_GENB_ACTCMPBD_ZERO | PWM_0_GENB_ACTLOAD_ONE;
    PWM0_0_LOAD_R = 1000;                                               // 20MHz / 20kHz = 1000, set load value to 1000
    PWM0_0_CMPA_R = 500;                                                // default will be a 50% duty cycle
    PWM0_0_CMPB_R = 499;
    PWM0_0_CTL_R = 1;                                                   // enable

    // configure generator 1
    PWM0_1_CTL_R = 0;
    PWM0_1_GENA_R = PWM_1_GENA_ACTCMPAD_ZERO | PWM_1_GENA_ACTLOAD_ONE;
    PWM0_1_GENB_R = PWM_1_GENB_ACTCMPBD_ZERO | PWM_1_GENB_ACTLOAD_ONE;
    PWM0_1_LOAD_R = 1000;
    PWM0_1_CMPA_R = 500;
    PWM0_1_CMPB_R = 499;
    PWM0_1_CTL_R = 1;

    // PWM finalize
    PWM0_INVERT_R |= PWM_INVERT_PWM0INV | PWM_INVERT_PWM1INV | PWM_INVERT_PWM2INV | PWM_INVERT_PWM3INV;
                                                                        // invert outputs
    PWM0_ENABLE_R |= PWM_ENABLE_PWM0EN | PWM_ENABLE_PWM1EN | PWM_ENABLE_PWM2EN | PWM_ENABLE_PWM3EN;
                                                                        // enable outputs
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

// Blocking function that returns with serial data once the buffer is not empty
char getcUart0() {
    while (UART0_FR_R & UART_FR_RXFE);                  // wait if uart0 rx fifo empty
    return UART0_DR_R & 0xFF;                           // get character from fifo
}

// get string from UART (user input)
int getsUart0(USER_DATA* data) {
    int count = 0;                                      // init local variable for count set to 0

    while (true) {
        char a = getcUart0();                           // get a character from uart
        putcUart0(a);                                   // echo back to user
        switch (a) {                                    // switch:case superior to if:else for char (e.g. 127 is also >= 32)
            case 8:                                     // if char is backspace
            case 127:                                   // if char is backspace (127)
                if (count > 0) count--;                 // if count > 0; decrement count
                break;
            case 13:                                    // if char is return
                data->buffer[count] = '\0';             // add null to end
                return 0;                               // return success
            default:
                if (a >= 32) {                          // is char printable?
                    data->buffer[count] = a;            // save char in buffer
                    count++;                            // increment count
                }
                if (count == MAX_CHARS) {               // is count == max chars?
                    data->buffer[count] = '\0';         // add null to end
                    return 0;                           // return success
                }
                break;
        }
    }
}

// sets the current encoder position
void setEncoderPosition(uint8_t id, int32_t position) {
    if (id)
        WTIMER1_TAV_R = position;
    else
        WTIMER0_TAV_R = position;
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
    } else {
        WTIMER0_TAMR_R |= TIMER_TAMR_TACDIR;                            // set direction bit to 1 (up)
    }
}

// select decrement mode
void selectEncoderDecMode(uint8_t id) {
    if (id) {
        WTIMER1_TAMR_R &= ~TIMER_TAMR_TACDIR;                           // set direction bit to 0 (up)
    } else {
        WTIMER0_TAMR_R &= ~TIMER_TAMR_TACDIR;                           // set direction bit to 0 (up)
    }
}

// set the PWM duty cycles on specified wheel
void setPwmDutyCycle(uint8_t id, uint16_t pwmA, uint16_t pwmB) {
    // input will be out of 100, e.g. 80% will be 80
    PWM0_0_CTL_R = 0;                                                   // disable
    PWM0_1_CTL_R = 0;

    uint16_t load_val = PWM0_0_LOAD_R;                                  // calculate duty cycle
    uint16_t cmpa_val = ((load_val * pwmA) / 100) - 1;                  // using uint16_t, it will only overwrite lower 16 bits of register
    uint16_t cmpb_val = ((load_val * pwmB) / 100) - 1;

    if (cmpa_val > load_val)                                            // overflow check, if 0-1 for uint
        cmpa_val = 0;
    if (cmpb_val > load_val)
        cmpb_val = 0;

    if (id) {                                                           // which wheel?
        PWM0_1_CMPA_R = cmpa_val;                                       // set compare values
        PWM0_1_CMPB_R = cmpb_val;
    } else {
        PWM0_0_CMPA_R = cmpa_val;
        PWM0_0_CMPB_R = cmpb_val;
    }

    PWM0_0_CTL_R |= 1;                                                  // enable
    PWM0_1_CTL_R |= 1;
}

// wheel / navigation functions

// returns if wheel is moving, 0 being stopped
int isWheelMoving(uint16_t id) {
    uint16_t freeze_frame = getEncoderPosition(id);                     // grab current position
    int timer = 40e4;                                                   // set for 1ms

    while ((getEncoderPosition(id) - freeze_frame) < 1) {               // leave loop if place changes by 2
        timer--;                                                        // decrement timer
        if (timer == 0) {
            putsUart0("wheel not moving!\n\r");
            break;
        }
    }

    return timer;                                                       // only returns 0 if timer ran out (wheel is not moving)
}

// set the wheel speed based on specified speed and angular velocity
void setSpeedAndOmega(int8_t speed, int16_t omega) {
    // define
    int x = 0;
    int y = 0;
    int j = 0;
    int k = 0;

    // convert (+omega means right, -omega means left; omega [-100:100])
    if (omega >= 0) {
        if (speed >= 0) {
            // +speed +omega
            y = speed;                                                  // drive outside wheel at normal speed
            j = (speed * (100-omega))/100;                              // drive inside wheel at slower speed

            y = (y / 2) + 50;                                           // convert to PWM bounds [50:100]
            j = (j / 2) + 50;
        } else {
            // -speed +omega
            x = speed;
            k = (speed * (100-omega))/100;

            x = (-x / 2) + 50;
            k = (-k / 2) + 50;
        }
    } else {
        if (speed >= 0) {
            // +speed -omega
            y = (speed * (100+omega))/100;
            j = speed;

            y = (y / 2) + 50;
            j = (j / 2) + 50;
        } else {
            // -speed -omega
            x = (speed * (100+omega))/100;
            k = speed;

            x = (-x / 2) + 50;
            k = (-k / 2) + 50;
        }
    }

    // set PWM settings
    setPwmDutyCycle(0, x, y);                                           // forward is: +y, +j
    setPwmDutyCycle(1, j, k);                                           // reverse is: +x, +k
}

// full stop
int stop() {
    setPwmDutyCycle(0, 100, 100);                                       // brake both wheels
    setPwmDutyCycle(1, 100, 100);

    setEncoderPosition(0, 1);                                           // reset encoder position
    setEncoderPosition(1, 1);

    return 0;                                                           // return success
}

// full forward
int forward(uint16_t dist_cm) {
    setEncoderPosition(0, 1);                                           // reset position
    setEncoderPosition(1, 1);

    uint16_t distance = dist_cm * 10;                                   // calculate distance

    setPwmDutyCycle(0, 0, 80);                                          // go forward
    setPwmDutyCycle(1, 80, 0);

    if (dist_cm) {                                                      // if no distance specified, continue indef
        while(getEncoderPosition(0) < distance);                        // iterate until distance gone
        setPwmDutyCycle(0, 100, 100);                                   // brake wheel
        setPwmDutyCycle(1, 100, 100);
    }

    return 0;                                                           // return success
}

// full reverse
int reverse(uint16_t dist_cm) {
    setEncoderPosition(0, 1);                                           // reset position
    setEncoderPosition(1, 1);

    uint16_t distance = dist_cm * 10;                                   // calculate distance

    setPwmDutyCycle(0, 80, 0);                                          // go reverse
    setPwmDutyCycle(1, 0, 80);

    if (dist_cm) {                                                      // if no distance specified, continue indef
        while(getEncoderPosition(0) < distance);                        // iterate until distance gone
        setPwmDutyCycle(0, 100, 100);                                   // brake wheel
        setPwmDutyCycle(1, 100, 100);
    }

    return 0;                                                           // return success
}

// hard to port
int ccw(uint16_t degrees) {
    setEncoderPosition(0, 1);                                           // reset position
    setEncoderPosition(1, 1);

    uint16_t degs = (degrees * 30) / 100;                               // calculate degrees

    setPwmDutyCycle(0, 0, 80);                                          // go clockwise
    setPwmDutyCycle(1, 0, 80);

    int left_wheel_done = 0;                                            // tracker for if left wheel is done
    int right_wheel_done = 0;                                           // tracker for if right wheel is done
    while (!left_wheel_done || !right_wheel_done) {                     // iterate until both are done
        if (getEncoderPosition(0) > degs) {                             // gone the angle?
            setPwmDutyCycle(0, 100, 100);                               // brake wheel
            left_wheel_done = 1;                                        // flag as done
        }
        if (getEncoderPosition(1) > degs) {
            setPwmDutyCycle(1, 100, 100);
            right_wheel_done = 1;
        }
    }

    return 0;                                                           // return success
}

// hard to starboard
int cw(uint16_t degrees) {
    setEncoderPosition(0, 1);                                           // reset position
    setEncoderPosition(1, 1);

    uint16_t degs = (degrees * 30) / 100;                               // calculate degrees

    setPwmDutyCycle(0, 80, 0);                                          // go counterclockwise
    setPwmDutyCycle(1, 80, 0);

    int left_wheel_done = 0;                                            // tracker for if left wheel is done
    int right_wheel_done = 0;                                           // tracker for if right wheel is done
    while (!left_wheel_done || !right_wheel_done) {                     // iterate until both are done
        if (getEncoderPosition(0) > degs) {                             // gone the angle?
            setPwmDutyCycle(0, 100, 100);                               // stop driving wheel
            left_wheel_done = 1;                                        // flag as done
        }
        if (getEncoderPosition(1) > degs) {
            setPwmDutyCycle(1, 100, 100);
            right_wheel_done = 1;
        }
    }

    return 0;                                                           // return success
}

// wait functions

// Blocking function that returns only when SW1 is pressed
void waitPbPress()
{
    while(GPIO_PORTF_DATA_R & PUSH_BUTTON_MASK) {}
}

// wait specified number of ms
void waitms(int ms) {
    int i = ms*40e3;                                                    // calculate clocks (approximate)
    while (i) {
        i--;                                                            // decrement each
    }
}

// wait until certain distance is hit
void waitDist(int cm) {
    int dist = cm * 100;                                                // calculate var
    int prev = dist;                                                    // we assume we aren't already at the distance
    while (true) {                                                      // endless loop
        TRIG = 1;                                                       // set TRIG high
        int i = 60;
        while (i)                                                       // wait 15us
            i--;
        TRIG = 0;                                                       // set TRIG low
        while (!ECHO) {}                                                // wait for ECHO to go high
        while (ECHO)                                                    // wait for ECHO to go low
            i++;                                                        // increment count

        if (i >= dist && dist > prev) {                                // check if we passed distance
            return;
        }
        if (i <= dist && dist < prev) {                                // check other direction
            return;
        }

        prev = i;                                                       // preserve last distance
        i = 40e3;
        while (i)                                                       // wait for reset
            i--;
    }
}

// fields stuff

// parse buffer for fields
int parseFields(USER_DATA* data) {
    int x = 0;                                          // index
    int p = 2;                                          // previous char type (0=num, 1=alpha, 2=delim)
    data->fieldCount = 0;                               // should start at 0
    int fields = data->fieldCount;                      // slim down code using local var
    char a = ' ';                                       // current char
    while (a != '\0') {                                 // iterate until we hit null terminator
        a = data->buffer[x];                            // grab new item in buffer

        if ((a >= 48 && a <= 57) || a == 46 || a == 45) {
            // is numeric
            if (p == 2) {
                if (fields == MAX_FIELDS)
                    return 1;                           // too many fields found, return fail

                data->fieldPosition[fields] = x;
                                                        // store index of field
                data->fieldType[fields] = 'n';          // store type of field as numeric
                fields++;                               // increment field count
            }
            p = 0;                                      // update previous
        } else if ((a >= 65 && a <= 90) || (a >= 97 && a <= 122)) {
            // is alphabetic
            if (p == 2) {
                if (fields == MAX_FIELDS)
                    return 1;                           // too many fields found, return fail

                data->fieldPosition[fields] = x;
                                                        // store index of field
                data->fieldType[fields] = 'a';          // store type of field as alpha
                fields++;                               // increment field count
            }
            p = 1;                                      // update previous
        } else if (a >= 32) {
            // is printable
            data->buffer[x] = '\0';                     // set delim to null
            p = 2;                                      // update previous
        }

        x++;                                            // increment x
    }

    data->fieldCount = fields;                          // update field count

    return 0;                                           // return success
}

// returns a pointer to the start of the field specified
char* getFieldString(USER_DATA* data, uint8_t fieldNumber) {
    char* return_me;

    // check bounds
    if (fieldNumber >= data->fieldCount) {
        return NULL;
    }

    // grab pointer to starting char
    return_me = &(data->buffer[data->fieldPosition[fieldNumber]]);
    return return_me;
}

// returns the int value of the field specified, 0 otherwise
int32_t getFieldInteger(USER_DATA* data, uint8_t fieldNumber) {
    int return_me = 0;

    // check bounds
    if (fieldNumber >= data->fieldCount) {
        return NULL;
    }

    // check if numeric
    if (data->fieldType[fieldNumber] == 'n') {
        return_me = atoi(&(data->buffer[data->fieldPosition[fieldNumber]]));
    }

    return return_me;
}

// check if command specified matches field, minimum arguments provided
bool isCommand(USER_DATA* data, const char strCommand[], uint8_t minArguments) {
    // grab first field argument
    char* first_field = &(data->buffer[data->fieldPosition[0]]);

    // check against specified command
    if (strcmp(strCommand, first_field) != 0)
        return 0;                                       // command did not match

    // check number of arguments
    if (minArguments > data->fieldCount-1)
        return 0;                                       // insufficient arguments provided

    // return
    return 1;
}

int whichCommand(USER_DATA* data) {
    int i;
    for (i=0; i<MAX_INST; i++) {                        // iterate over inst chart
        if (isCommand(data, inst_chart[i], args_chart[i])) {
                                                        // does this match the i'th command in chart?
            return i;                                   // match found return inst number
        }
    }

    return -1;                                          // no match found
}

int executeInstruction(instruction i) {
    switch (i.command) {
        case 0:
            forward(i.argument);                        // go forwards
            return 1;
        case 1:
            reverse(i.argument);                        // reverse
            return 1;
        case 2:
            cw(i.argument);                             // clockwise turn
            return 1;
        case 3:
            ccw(i.argument);                            // counterclockwise
            return 1;
        case 4:
            if (i.subcommand == 1) {                    // if waiting on PB press
                waitPbPress();                          // wait for PB press
            } else {
                waitDist(i.argument);                   // wait on distance
            }
            return 1;
        case 5:
            waitms(i.argument);                         // wait specified ms
            return 1;
        case 11:
            setSpeedAndOmega(i.subcommand, i.argument);
            return 1;
        default:
            stop();                                     // stop wheels
            return 1;
    }
}

// main (obviously)
int main(void) {
    USER_DATA data;                                     // defines
    instruction i[MAX_INST];
    char print_me[MAX_CHARS];
    int x = 0;
    int num_of_inst = 0;
    int index = 0;
    int getting_commands = 1;
    int insert_mode = 0;

    initHw();                                           // init
    initializePwm();
    initUart0();

    for (x=0; x<MAX_INST; x++) {                        // initialize inst array
        i[x].command = 0;
        i[x].subcommand = 0;
        i[x].argument = 0;
    }
    x = 0;                                              // reset x

    while (getting_commands) {
        putsUart0("enter command: ");                       // get user input
        if (insert_mode) {                                  // decide if inserting or not
            putsUart0("(insert) ");                         // inform user
            insert_mode = 0;                                // reset insert_mode
        } else {
            index = num_of_inst;                            // insert at end
        }
        getsUart0(&data);
        putsUart0("\n\r");
        parseFields(&data);                                 // parse user input
        x = whichCommand(&data);
        switch (x) {                                        // parse instruction
            case 4:                                         // wait (string arg)
                i[index].command = x;
                strcpy(print_me, getFieldString(&data, 1));
                if (strcmp(print_me, "pb") == 0) {
                    i[index].subcommand = 1;
                } else if (strcmp(print_me, "distance") == 0) {
                    i[index].subcommand = 0;
                    i[index].argument = getFieldInteger(&data, 2);
                }
                num_of_inst++;
                break;
            case 7:                                         // list
                for (x=0; x<num_of_inst; x++) {             // iterate over each instruction
                    sprintf(print_me, "%d %s %d %d\n\r", x, inst_chart[i[x].command], i[x].subcommand, i[x].argument);
                    putsUart0(print_me);                    // print based on inst_chart
                }
                break;
            case 8:                                         // delete
                for (x=getFieldInteger(&data, 1); x<num_of_inst-1; x++) {
                    i[x].command = i[x+1].command;
                    i[x].argument = i[x+1].argument;
                }
                num_of_inst--;
                break;
            case 9:                                         // insert
                for (x=num_of_inst; x>getFieldInteger(&data, 1); x--) {
                    i[x].command = i[x-1].command;
                    i[x].argument = i[x-1].argument;
                }                                           // number of instruction variable increase handled by next pass!
                insert_mode = 1;                            // set insert mode to line
                index = x;                                  // set index
                break;
            case 10:                                        // run
                getting_commands = 0;
                break;
            case 11:                                        // go
                i[index].command = x;
                i[index].subcommand = getFieldInteger(&data, 1);;
                i[index].argument = getFieldInteger(&data, 2);
                num_of_inst++;
                break;
            case -1:
                putsUart0("error: not a command\n\r");
                break;
            default:                                        // general add instruction
                i[index].command = x;
                i[index].argument = getFieldInteger(&data, 1);
                if (i[index].argument == NULL) {            // set to 0 if no arg specified (likely will never run)
                    i[index].argument = 0;
                }
                num_of_inst++;
                break;
        }
    }

    _DRV8833_SLEEP_ = 1;                                    // execute instructions
    int program_counter = 0;
    while(executeInstruction(i[program_counter])) {         // execute stored instruction
        program_counter++;                                  // increment counter
        if (program_counter >= num_of_inst) {
            putsUart0("end of instructions, resetting to position 0\n\r");
            program_counter = 0;
        }
    }

    putsUart0("done!\n\r");
    while(true);                                            // endless loop
}

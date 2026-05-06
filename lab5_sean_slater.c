// Sean C Slater
// 2021

// CSE 3442
// Lab 5

#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "tm4c123gh6pm.h"

// UART0 defines
#define UART_TX_MASK 2
#define UART_RX_MASK 1

// definitions for lab
#define DEBUG
#define MAX_CHARS 80
#define MAX_FIELDS 5
typedef struct _USER_DATA
{
    char buffer[MAX_CHARS+1];
    uint8_t fieldCount;
    uint8_t fieldPosition[MAX_FIELDS];
    char fieldType[MAX_FIELDS];
} USER_DATA;

// Initialize Hardware
void initHw() {
    // Configure HW to work with 16 MHz XTAL, PLL enabled, sysdivider of 5, creating system clock of 40 MHz
    SYSCTL_RCC_R = SYSCTL_RCC_XTAL_16MHZ | SYSCTL_RCC_OSCSRC_MAIN | SYSCTL_RCC_USESYSDIV | (4 << SYSCTL_RCC_SYSDIV_S);

    // Enable clocks
    SYSCTL_RCGCGPIO_R = SYSCTL_RCGCGPIO_R5;
    _delay_cycles(3);
}

// Initialize UART0
void initUart0() {
    // Configure HW to work with 16 MHz XTAL, PLL enabled, system clock of 40 MHz
    SYSCTL_RCC_R = SYSCTL_RCC_XTAL_16MHZ | SYSCTL_RCC_OSCSRC_MAIN | SYSCTL_RCC_USESYSDIV | (4 << SYSCTL_RCC_SYSDIV_S);

    // Set GPIO ports to use APB (not needed since default configuration -- for clarity)
    SYSCTL_GPIOHBCTL_R = 0;

    // Enable clocks
    SYSCTL_RCGCUART_R |= SYSCTL_RCGCUART_R0;
    SYSCTL_RCGCGPIO_R |= SYSCTL_RCGCGPIO_R0;
    _delay_cycles(3);

    // Configure UART0 pins
    GPIO_PORTA_DIR_R |= UART_TX_MASK;                   // enable output on UART0 TX pin
    GPIO_PORTA_DIR_R &= ~UART_RX_MASK;                  // enable input on UART0 RX pin
    GPIO_PORTA_DR2R_R |= UART_TX_MASK;                  // set drive strength to 2mA (not needed since default configuration -- for clarity)
    GPIO_PORTA_DEN_R |= UART_TX_MASK | UART_RX_MASK;    // enable digital on UART0 pins
    GPIO_PORTA_AFSEL_R |= UART_TX_MASK | UART_RX_MASK;  // use peripheral to drive PA0, PA1
    GPIO_PORTA_PCTL_R &= ~(GPIO_PCTL_PA1_M | GPIO_PCTL_PA0_M); // clear bits 0-7
    GPIO_PORTA_PCTL_R |= GPIO_PCTL_PA1_U0TX | GPIO_PCTL_PA0_U0RX;
                                                        // select UART0 to drive pins PA0 and PA1: default, added for clarity

    // Configure UART0 to 115200 baud, 8N1 format as DEFAULT
    UART0_CTL_R = 0;                                    // turn-off UART0 to allow safe programming
    UART0_CC_R = UART_CC_CS_SYSCLK;                     // use system clock (40 MHz)
    UART0_IBRD_R = 21;                                  // set integer (115200 baud)
    UART0_FBRD_R = 45;                                  // set fraction
    UART0_LCRH_R = UART_LCRH_WLEN_8 | UART_LCRH_FEN;    // configure for 8N1 w/ 16-level FIFO
    UART0_CTL_R = UART_CTL_TXE | UART_CTL_RXE | UART_CTL_UARTEN;
                                                        // enable TX, RX, and module
}

// Blocking function that writes a serial character when the UART buffer is not full
void putcUart0(char c) {
    while (UART0_FR_R & UART_FR_TXFF);                  // wait if uart0 tx fifo full
    UART0_DR_R = c;                                     // write character to fifo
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

// parse buffer for fields
int parseFields(USER_DATA* data) {
    int x = 0;                                          // index
    int p = 2;                                          // previous char type (0=num, 1=alpha, 2=delim)
    int fields = data->fieldCount;                      // slim down code using local var
    char a = ' ';                                       // current char
    while (a != '\0') {                                 // iterate until we hit null terminator
        a = data->buffer[x];                            // grab new item in buffer

        if ((a >= 48 && a <= 57) || a == 46) {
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

// main (obviously)
int main(void) {
    // init
    USER_DATA data;
    initHw();
    initUart0();

    // lab stuff
    data.fieldCount = 0;                                // this was initializing to nonzero, 2 hours of debugging later
    getsUart0(&data);
        #ifdef DEBUG
        putsUart0(data.buffer);
        putcUart0('\n');
        putcUart0('\r');
        #endif
    parseFields(&data);
        #ifdef DEBUG
        uint8_t i;
        for (i=0; i<data.fieldCount; i++) {
            putcUart0(data.fieldType[i]);
            putcUart0('\t');
            putsUart0(&(data.buffer[data.fieldPosition[i]]));
            putcUart0('\n');
            putcUart0('\r');
        }
        #endif
    // command evaluation
    // set add, data -> add and data are integers
    bool valid = false;
    if (isCommand(&data, "set", 2)) {
        int32_t add = getFieldInteger(&data, 1);
        int32_t cmd_data = getFieldInteger(&data, 2);
        valid = true;

        // do something with this information
    }
    // alert ON|OFF -> alert ON or alert OFF are the expected commands
    if (isCommand(&data, "alert", 1)) {
        char* str = getFieldString(&data, 1);
        valid = true;

        // process the string with your custom strcmp instruction, then do something
    }
    if (!valid)
        putsUart0("Invalid command\r\n");

    // all done!
    return 0;
}

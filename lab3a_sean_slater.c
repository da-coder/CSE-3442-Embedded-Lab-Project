// CSE 3442-001
// lab 3
// Sean Slater

#include <stdint.h>
#include <stdbool.h>
#include "tm4c123gh6pm.h"

// wait one second then return *assuming a 40MHz clock
void wait1Second(void)
{
    // at 40MHz, 40M cycles is one second
    // need to add push / pop to keep registers intact                             cycles in loop      once
    __asm("             B    START");           // skip over unexecutable code                          2
    __asm("FORTY_MIL:   .field 0x98967E");      // 9,999,998
    __asm("START:       LDR  R0, FORTY_MIL");   // load into register 0                                 2
    __asm("LOOP0:       SUB  R0, #1");          // decrement register 0             1
    __asm("             CMP  R0, #0");          // compare to 0                     1
    __asm("             BNE  LOOP0");           // allows going back                2                   1 *for pipeline refill
    __asm("             NOP");                  // no operation                                         1
    __asm("             BX   LR");              // leave function                                       2
                                                //                                 -----------------------
                                                //                                  4 * 9,999,998     + 8
                                                //                                             40,000,000 = 1s@40MHz
}

int main(void)
{
    // Configure HW to work with 16 MHz XTAL, PLL enabled, sysdivider of 5, creating system clock of 40 MHz
    SYSCTL_RCC_R = SYSCTL_RCC_XTAL_16MHZ | SYSCTL_RCC_OSCSRC_MAIN | SYSCTL_RCC_USESYSDIV | (4 << SYSCTL_RCC_SYSDIV_S);
    _delay_cycles(3);

    wait1Second();

    return 0;
}

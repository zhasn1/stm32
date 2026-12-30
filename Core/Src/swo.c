#include "stm32f4xx.h"
#include <stdio.h>

// Turn off semihosting or the program stops when printf starts
__asm(".global __use_no_semihosting");
__asm(".global __ARM_use_no_argv");

FILE __stdout;

int fputc(int ch, FILE *f)
{
    (void)f;
    ITM_SendChar((uint32_t)ch);
    return ch;
}

int ferror(FILE *f)
{
    (void)f;
    return 0;
}

void _ttywrch(int ch)
{
    ITM_SendChar((uint32_t)ch);
}

void _sys_exit(int return_code)
{
    (void)return_code;
    while (1)
    {
    }
}

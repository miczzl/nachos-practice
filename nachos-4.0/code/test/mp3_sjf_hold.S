#define IN_ASM
#include "syscall.h"

    .text
    .globl __start
__start:
    addiu $8, $0, 100
1:
    addiu $8, $8, -1
    bne $8, $0, 1b
    nop

    addiu $4, $0, 0
    addiu $2, $0, SC_Exit
    syscall

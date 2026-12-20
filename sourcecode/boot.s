/* boot.s: GRUB hands control here */
.set ALIGN,    1<<0             /* align loaded modules on page boundaries */
.set MEMINFO,  1<<1             /* ask GRUB for memory info */
.set FLAGS,    ALIGN | MEMINFO
.set MAGIC,    0x1BADB002
.set CHECKSUM, -(MAGIC + FLAGS)

.section .multiboot
.align 4
.long MAGIC
.long FLAGS
.long CHECKSUM

.section .bss
.align 16
stack_bottom:
.skip 16384                     /* 16 KB stack */
stack_top:

.section .text
.global _start
.type _start, @function
_start:
    mov $stack_top, %esp
    sub $8, %esp                /* keeps esp 16-byte aligned at the call */
    push %ebx                   /* arg 2: pointer to multiboot info */
    push %eax                   /* arg 1: magic, should be 0x2BADB002 */
    call kernel_main
    cli
1:  hlt
    jmp 1b                      /* if kernel_main ever returns, sleep forever */
.extern isr_handler

/* table of stub addresses, filled in by the macro below */
.section .data
.global isr_stub_table
isr_stub_table:

.section .text

.macro ISR num
.global isr\num
isr\num:
.if ((\num == 8) | ((\num >= 10) & (\num <= 14)) | (\num == 17) | (\num == 21) | (\num == 29) | (\num == 30))
    /* the CPU already pushed an error code for these vectors */
.else
    push $0                 /* dummy error code so every frame looks the same */
.endif
    push $\num               /* interrupt number */
    jmp isr_common
.section .data
    .long isr\num           /* add this stub's address to the table */
.section .text
.endm

.irp num, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47
    ISR \num
.endr

isr_common:
    pusha
    push %ds
    push %es
    push %fs
    push %gs
    mov $0x10, %ax          /* kernel data segment */
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    cld                     /* C code expects the direction flag cleared */
    push %esp               /* argument: pointer to struct regs */
    call isr_handler
    add $4, %esp
    pop %gs
    pop %fs
    pop %es
    pop %ds
    popa
    add $8, %esp            /* drop int_no + err_code */
    iret
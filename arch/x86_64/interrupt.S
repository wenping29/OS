/*
 * interrupt.S — x86_64 中断入口 stub
 *
 * 为每个向量生成入口，保存全部通用寄存器，构造 interrupt_frame_t，
 * 调用 C 分发器 isr_dispatch，恢复寄存器后 iretq。
 */

/* 宏：无错误码的中断入口（pushes dummy error_code = 0） */
.macro ISR_NOERR vec
    .align 16
    .global isr_\vec
    .type isr_\vec, @function
    isr_\vec:
        pushq $0              /* error_code = 0 */
        pushq $\vec           /* vector 号 */
        jmp isr_common_stub
.endm

/* 宏：带错误码的异常入口（CPU 已压入 error_code） */
.macro ISR_ERR vec
    .align 16
    .global isr_\vec
    .type isr_\vec, @function
    isr_\vec:
        pushq $\vec
        jmp isr_common_stub
.endm

/* 异常 0..31：8/10/11/12/13/14/17/21/29/30 带错误码，其余无 */
ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29
ISR_ERR   30
ISR_NOERR 31

/* 中断 32..255：全部无错误码（宏展开生成） */
.irp vec, 32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,\
64,65,66,67,68,69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,85,86,87,88,89,90,91,92,93,94,95,96,\
97,98,99,100,101,102,103,104,105,106,107,108,109,110,111,112,113,114,115,116,117,118,119,120,121,122,123,124,125,126,127,\
128,129,130,131,132,133,134,135,136,137,138,139,140,141,142,143,144,145,146,147,148,149,150,151,152,153,154,155,156,157,158,159,\
160,161,162,163,164,165,166,167,168,169,170,171,172,173,174,175,176,177,178,179,180,181,182,183,184,185,186,187,188,189,190,191,\
192,193,194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,210,211,212,213,214,215,216,217,218,219,220,221,222,223,\
224,225,226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,242,243,244,245,246,247,248,249,250,251,252,253,254,255
    ISR_NOERR \vec
.endr

.section .text
.global isr_common_stub
.type isr_common_stub, @function
isr_common_stub:
    /* 此时栈上已按 interrupt_frame_t 逆序准备好：
     * [vector][error_code][CPU: rip/cs/rflags/rsp/ss] */
    pushq %rax
    pushq %rbx
    pushq %rcx
    pushq %rdx
    pushq %rsi
    pushq %rdi
    pushq %rbp
    pushq %r8
    pushq %r9
    pushq %r10
    pushq %r11
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15

    movq %rsp, %rdi              /* 第一参数：interrupt_frame_t* */
    cld
    call isr_dispatch

    popq %r15
    popq %r14
    popq %r13
    popq %r12
    popq %r11
    popq %r10
    popq %r9
    popq %r8
    popq %rbp
    popq %rdi
    popq %rsi
    popq %rdx
    popq %rcx
    popq %rbx
    popq %rax

    addq $16, %rsp               /* 跳过 error_code + vector */
    iretq
.size isr_common_stub, . - isr_common_stub

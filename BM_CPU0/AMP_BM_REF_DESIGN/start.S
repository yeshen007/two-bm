/*
 *
 * Copyright (C) 2014 Embest Technology Co., Ltd. <http://www.embest-tech.com>
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *  - Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *  - Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *  - Neither the name of Embest Technology Co., Ltd. nor the
 *    names of its contributors may be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS", 
 * it is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 */

	 
	.globl start
	.globl ledblink
	.globl ledblink1

	.globl usr_stack_end
	

.equ    PRRR,  0xff0a81a8
.equ    NMRR,  0x40e040e0

#define Mode_USR 0x10
#define Mode_FIQ 0x11
#define Mode_IRQ 0x12
#define Mode_SVC 0x13
#define Mode_ABT 0x17
#define Mode_UND 0x1B
#define Mode_SYS 0x1F

#define I_Bit    0x80 
#define F_Bit    0x40 

#define TTB_S           (1 << 1)
#define TTB_RGN_NC      (0 << 3)
#define TTB_RGN_OC_WBWA (1 << 3)
#define TTB_RGN_OC_WT   (2 << 3)
#define TTB_RGN_OC_WB   (3 << 3)
#define TTB_NOS         (1 << 5)
#define TTB_IRGN_NC     ((0 << 0) | (0 << 6))
#define TTB_IRGN_WBWA   ((0 << 0) | (1 << 6))
#define TTB_IRGN_WT     ((1 << 0) | (0 << 6))
#define TTB_IRGN_WB     ((1 << 0) | (1 << 6))

/* PTWs cacheable, inner WB not shareable, outer WB not shareable */
#define TTB_FLAGS_UP    TTB_IRGN_WB|TTB_RGN_OC_WB
#define PMD_FLAGS_UP    PMD_SECT_WB

/* PTWs cacheable, inner WBWA shareable, outer WBWA not shareable */
#define TTB_FLAGS_SMP   TTB_IRGN_WBWA|TTB_S|TTB_NOS|TTB_RGN_OC_WBWA
#define PMD_FLAGS_SMP   PMD_SECT_WBWA|PMD_SECT_S

#define CONFIG_OSC_TIMER1_BASE 			0xffd01000
#define CONFIG_OSC_TIMER_CUR_CNT				0x4
		
start:	
        b	reset
        LDR     PC, Undefined_Addr
        LDR     PC, SVC_Addr	
        LDR     PC, Prefetch_Addr
        LDR     PC, Abort_Addr
        NOP     @ Reserved for secure montor calls
        LDR     PC, IRQ_Addr
        LDR     PC, FIQ_Addr
        
        
Undefined_Addr:	 .word     CPU_ARM_ExceptUndefInstrHndlr
SVC_Addr:        .word     CPU_ARM_ExceptSwiHndlr
Prefetch_Addr:   .word     CPU_ARM_ExceptPrefetchAbortHndlr
Abort_Addr:      .word     CPU_ARM_ExceptDataAbortHndlr
IRQ_Addr:        .word     CPU_ARM_ExceptIrqHndlr
FIQ_Addr:        .word     CPU_ARM_ExceptFiqHndlr


reset:

	@@ 设置为svc管理模式，禁止IRQ和FIQ中断
	mrs	r0, cpsr			
	bic	r0, r0, #0x1f
	orr	r0, r0, #0xd3
	msr	cpsr_cxsf,r0		@ c:[7:0] x:[15:8] s:[23:16] f:[31:24] 

	
	@@ 失效L1 i-cache和 L1 d-cache,使能之前需要,在
    mov     r0, #0					@ r0 = 0x00000000
 	mcr     p15, 0, r0, c7, c5, 0   @ 使失效I-cache,ICIALLU,Invalidate all instruction caches to PoU
    mcr     p15, 2, r0, c0, c0, 0	@ 将0x00000000写入CSSELR(Cache Size Selection Register，选择当前CCSIDR)，选择L1 D-cache的CCSIDR
    															
    mrc     p15, 1, r0, c0, c0, 0	@ r0 = CCSIDR(Cache Size ID Registers,Provides information about the architecture of the caches selected by CSSELR)
    ldr     r1, =0x7fff				@ r1 = 0x7fff
    and     r2, r1, r0, lsr #13		@ r2 = r1 & (r0 >> 13), NumSets - 1
									
    ldr     r1, =0x3ff				@ r1 = 0x3ff
    and     r3, r1, r0, lsr #3      @ r3 = r1 & (r0 >> 3) ,NumWays - 1
    								
    add     r2, r2, #1              @ r2 = NumSets

	@@ now r0 = CCSIDR, r1 = NumWays - 1, r2 = NumSets
    and     r0, r0, #0x7	@ r0 = r0 & 7,(Log2(Number of words in cache line)) - 2 = log2(N/4)
  	add     r0, r0, #4    @ SetShift , r0 = log2(N/4) + 4 = log2(N) + 2 = log2(n/4) + 2 = log2(n), 没加错这里N是字数，换成字节数n

    clz     r1, r3          @ WayShift , r1 = (NumWays - 1)的前导零数  
    add     r4, r3, #1      @ NumWays , r4 = NumWays
    
    @@ now r0 = log2(N), N = Number of words in cache line
    @@ 	   r1 = WayShift,ARMV7 B4.2.1
    @@	   r2 = NumSets
    @@     r4 = NumWays
1:      
	sub     r2, r2, #1      @ NumSets--
    mov     r3, r4          @ r3 = NumWays
2:     
	subs    r3, r3, #1      		@ r3 = NumWays - 1 
    mov     r5, r3, lsl r1			@ r5 = (NumWays -1)<<WayShift
    mov     r6, r2, lsl r0			@ r6 = (NumSets-1)<<SetShift
    orr     r5, r5, r6     			@ Reg = ((NumWays -1)<<WayShift)|((NumSets-1)<<SetShift),ARMV7 B4.2.1
    mcr     p15, 0, r5, c7, c6, 2	@ DCISW, Invalidate data cache line by set/way
    bgt     2b						@ 内循环way
    cmp     r2, #0
    bgt     1b						@ 外循环set
    dsb	
    isb



	@@ 将异常向量表映射到0x00000000,为了后面能够设置特定地址的向量表 
	mrc     p15, 0, r0, c1, c0, 0   @ r0 = SCTLR
    bic     r0, #(0x1<<13)    		@ V = 0
    mcr     p15, 0, r0, c1, c0, 0   @ Write CP15 SCTLR Register


    @@ 将异常向量地址重新映射到start处 
    ldr     r0, =start  
    mcr     p15, 0, r0, c12, c0, 0  @ Set VBAR

	@@ neon和floating设置
    mrc     p15, 0, r0, c1, c0, 2	@ Read CPACR into r0
    orr     r0, r0, #(0x3<<20)		@ OR in User and Privileged access for CP10
    orr     r0, r0, #(0x3<<22)		@ OR in User and Privileged access for CP11
    bic		r0, r0, #(3<<30) 		@ Clear ASEDIS/D32DIS if set
    mcr     p15, 0, r0, c1, c0, 2	@ Store new access permissions into CPACR
    isb								@ Ensure side-effect of CPACR is visible
    mov     r0, #(0x1<<30)  		@ Create value with FPEXC (bit 30) set in r0
	@vmsr	fpexc, r0 				@ Enable VFP and SIMD extensions
	mcr     p10, 7, r0, cr8, cr0, 0 @ alternate mnemonic for vmsr fpexc, r0

	@@ 设置栈,这是svc模式下的栈，然后可以在svc模式下调用c语言函数
	ldr sp, =usr_stack_end


	@@ 建立设置页表,页表基地址通过r0返回
	bl  build_PGTL

	@@ Set TTBCR to use N=0
	mrc p15, 0, r1, c2, c0, 2   @ Read TTBCR into r1
	bic r1, r1, #0x7 			@ clear bit[0:2],make N=0,so only use ttbr0
	mcr p15, 0, r1, c2, c0, 2   @ Write r1 to TTBCR

	isb
	dsb

	@@ 设置页表的基地址,See ARMv7-A,R, section B4.1.154, r0中存放build_PGTL返回的页表基地址
	orr    r0, r0, #TTB_FLAGS_SMP		@ 打开第1，3，5和6位
	mcr    p15, 0, r0, c2, c0, 0		@ 写TTBR0

	isb
	dsb

	@@ 设置内存访问不在检查页表的权限位,这里换成客户模式比较妥当
	ldr    r0, =0xFFFFFFFF             @ Set full access for all domains
	@ldr	r0, =0x55555555				@ Set client access for all domains
	mcr    p15, 0, r0, c3, c0, 0		
	
	@@ 使能smp,广播cache和tlb操作,不在armv7中定义，在a9中定义,ACTLR
	@mov r0, #0x41	@ 使能FW位的广播
	@mcr	p15, 0, r0, c1, c0, 1
	isb
	dsb
	
	mov	r0, #0
	mcr	p15, 0, r0, c7, c5, 0		@ 失效icache,多此一举,在开头失效了，因为没有使能因此icache不会工作
	
	isb
	dsb
	
	@@ 失效TLBs
	mcr	p15, 0, r0, c8, c7, 0       
	
	dsb
	isb
	
	
jump_to_virt:	
	
	ldr sp, =usr_stack_end		@ 设置栈
	
	@@ set the stack pinters for svc and irq mode. We don@t do anything
	@@ that needs a stack in the other modes so do not bother 
	@@ setting them up
	msr     CPSR_c, #Mode_IRQ | I_Bit | F_Bit		@ 切换为IRQ模式并关irq中断和fiq中断
	ldr	sp,=irq_stack_end							@ 设置IRQ模式的栈
    msr     CPSR_c, #Mode_SVC | I_Bit | F_Bit		@ 切换回SVC模式并关irq中断和fiq中断
	
	@@ 清bss 
	ldr	r0,=bss_start		@ find start of bss segment
	ldr	r1,=bss_end			@ stop here
	mov	r2, #0x00000000		@ clear value
clbss_l:	
	str	r2, [r0]		@ clear BSS location
	cmp	r0, r1			@ are we at the end yet
	add	r0, r0, #4		@ increment clear index pointer
	bne	clbss_l			@ keep clearing till at end

	@b ledblink

	ldr	pc, =main	@ 跳转到main



delay:
	push {r5}
	@mov r5, #0x4000000
	mov r5, #0xf000
1:	subs r5,r5,#1
	cmp r5,#0
	bne 1b
	pop {r5}
	mov pc,lr


	.align
UART1BASE:
        .word 0xFF903000

GPIO5_BASE_ADDR:
        .word 0xff709000

GPIO5_DIR_ADDR:
        .word 0xff709004

on_led:
	ldr r2,GPIO5_DIR_ADDR
	ldr r1,[r2, #0]
	orr r1, r1, #(0xf<<12)		
	str r1,[r2]
	ldr r2,GPIO5_BASE_ADDR
	ldr r1,[r2, #0]
	bic r1, r1, #(0xf<<12)
	str r1,[r2]
	mov pc, lr


off_led:
	ldr r2,GPIO5_BASE_ADDR
	ldr r1,[r2, #0]
	orr r1, r1, #(0xf<<12)
	str r1,[r2]
	mov pc, lr


ledblink:
	bl on_led
	bl delay
	bl off_led
	bl delay
	b ledblink

ledblink1:
	push {lr}
	bl on_led
	bl delay
	bl off_led
	bl delay
	pop {lr}
	mov pc, lr

/*
***************************************************************************
*						Embest Tech co., ltd
*						 www.embest-tech.com
***************************************************************************
*
*this small code is for loading the bare metal from the 0x0 address.
*
*/


	@@__CPUINIT
	.arch	armv7-a


	.globl secondary_trampoline
	.align 4
secondary_trampoline:
		movw	r2, #:lower16:0xffd080c4  @cpu1start_addr_reg
		movt    r2, #:upper16:0xffd080c4  @now r2 = 0xffd080c4 

		ldr 	r0, [r2]
		bx      r0			@跳到cpu1start_addr_reg中指定的地址执行，即0x1F000000
		@@ldr	r1, [r0]
		@@bx	r1


	.globl secondary_trampoline_end
	.align 4
secondary_trampoline_end:




	.data 
	.align 5
fiq_stack_start:	
	.space 1024
fiq_stack_end:	
	.space 4096
irq_stack_end:	
	.space 16384
usr_stack_end:
	.space 4096
usr_heap_end:

 

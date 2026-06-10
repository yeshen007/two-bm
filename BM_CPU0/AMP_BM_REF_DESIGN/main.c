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


#include <bm.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dma.h>
#include <twd.h>
#include <bmlog.h>
#include <iic_bitbang.h>
#include <io.h>
#include <fpga_manager.h>
#include <qspi.h>
#include <boot_mode.h>
#include <sd_load.h>
#include <amp_config.h>

/*
 *the functions and variables help the main function added by yeshen are all in this file 
*/
#include "helper.c"
#include "vector_handler.h"
//#include "mm.h"



#define UARTDEBUG
#ifdef UARTDEBUG
#define UART_DEBUG(format...) uartprintf(format)
#else
#define UART_DEBUG(format...) 
#endif


volatile u32 gCacheCoherence = 0;
struct amp_share_param *asp = (struct amp_share_param *)SH_MEM_START;
raw_spinlock_fn _raw_spinlock = NULL;
raw_spinunlock_fn _raw_spinunlock = NULL;
u32 *p_pvt = (u32 *)(SH_MEM_START + 0x300000); 		//offset 3MB
u32 gFPGA_IRQ_req = 0;
printk_fn printk = NULL;
u32 gARM_IRQ_ack = 0;
u32 gINTtestDone = 0;

#if 0
/***********************************

************************************/
#define YESHEN_GPIO_15_17

static volatile int cpu0task_pending = 0;
static volatile int cpu1task_pending = 0;
static unsigned long cpu1start_addr_reg = 0xffd080c4;		
static unsigned long sys_manager_base_addr = 0xffd08000;
static unsigned long rst_manager_base_addr = 0xffd05000;



/* 定时器寄存器组结构体 */
struct yeshen_timer {
	u32	load_val;		//加载计数值
	u32	curr_val;		//读取当前计数值
	u32	ctrl;			//控制寄存器，使能禁止计时器，选择用户模式或自由模式，中断屏蔽
	u32	eoi;			//清除中断
	u32	int_stat;		//中断状态
};

/* OSC1TIMER0 */
static const struct yeshen_timer *yeshen_timer_base = (void *)0xFFD00000;

/* 初始化计时器OSC1TIMER0, 23.Timer ,Timer Programming Model*/
static void yeshen_timer_init(void)
{
    u32 reg;
    
    /* 禁止计时器 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg &= ~(0x1<<0);
    writel(reg, &yeshen_timer_base->ctrl);
    
    /* 选择用户自定义计数模式 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg |= 0x1<<1;
    writel(reg, &yeshen_timer_base->ctrl);
        
    /* 屏蔽计时器中断 */
     reg = readl(&yeshen_timer_base->ctrl);
     reg |= 0x1<<2;
    writel(reg, &yeshen_timer_base->ctrl);
    
    /* 加载计数值 */
	writel(0x77777777, &yeshen_timer_base->load_val);	
    
    /* 使能计时器 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg |= 0x1<<0;
    writel(reg, &yeshen_timer_base->ctrl);    


}


/* 读取计时器的当前计数值 */
static u32 yeshen_read_timer(void)
{
	return readl(&yeshen_timer_base->curr_val);
}


/* 延时msec毫秒 */
static void yeshen_mdelay_nobreak(unsigned int msec)
{
	unsigned int now, last;
	int tmo;
	
	tmo = msec * 25000;	//msec毫秒对应的定时器时钟周期计数
	last = yeshen_read_timer();				//读取当前周期计数值
    
    /* tmo减少到小于或等于0说明延时到了 */
	while (tmo > 0) {
		now = yeshen_read_timer();	//读取当前周期计数值
		if (last >= now)	// 一般情况，计数寄存器没有益出
			tmo -= last - now;
		else				// 计数寄存器益出 
			tmo -= 0x77777777 - now + last;
		last = now;
	}
}

static void led17_on(void)
{
	
	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg &= ~(0x1<<17);	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

static void led17_off(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<17;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

static void led17_blink(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg ^= 0x1<<17;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}


static void led15_on(void)
{
	
	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg &= ~(0x1<<15);	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

static void led15_off(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<15;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

static void led15_blink(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg ^= 0x1<<15;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

static void led53_off(void)
{
	
	volatile u32 reg;
	reg = readl(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg &= ~(0x1<<24);	
	writel(reg, HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

static void led53_on(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<24;	
	writel(reg, HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

static void led53_blink(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg ^= 0x1<<24;	
	writel(reg, HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}




void delayN(void)
{
	volatile u32 i = 0xFFF000;
	while(i>0) i--;
}

void delayN1(void)
{
	volatile u32 i = 5;
	while(i>0) {
		delayN();
		i--;
	}
}

void delayN2(void)
{
	volatile u32 i = 10;
	while(i>0) {
		delayN();
		i--;
	}
}




void gic_sgi0_handler (void *p_arg)
{
	led17_on();
	cpu0task_pending = 1;
	
}

void gic_sgi1_handler (void *p_arg)
{
	led15_on();
	cpu1task_pending = 1;
	
}

#if 1

void gic_sgi2_handler (void *p_arg)
{
	led17_on();
	uartprintf("after clear,deal with gic 2,and parg %x\r\n",p_arg);
	cpu0task_pending = 1;
	
}

void gic_sgi3_handler (void *p_arg)
{
	led15_on();
	uartprintf("after clear,deal with gic 3,and parg %x\r\n",p_arg);	
	cpu1task_pending = 1;
}


#endif 




void  gic_sgi0_init (void)
{

	gic_Int_vect_reg((u16)GIC_SGI0,
                     (irq_fn_ptr_t)gic_sgi0_handler,
                     (void *)0);		//注册cpu0（bm）的sgi0中断处理函数gic_sgi0_handler

    gic_Int_en(GIC_SGI0);		//使能sgi0


}

void  gic_sgi1_init (void)
{

	gic_Int_vect_reg((u16)GIC_SGI1,
                     (irq_fn_ptr_t)gic_sgi1_handler,
                     (void *)0);		//注册cpu1（bm）的sgi1中断处理函数gic_sgi1_handler

    gic_Int_en(GIC_SGI1);		//使能sgi1


}

#if 1

void  gic_sgi2_init (void)
{

	gic_Int_vect_reg((u16)GIC_SGI2,
                     (irq_fn_ptr_t)gic_sgi2_handler,
                     (void *)0x0);		

    gic_Int_en(GIC_SGI2);		


}

void  gic_sgi3_init (void)
{

	gic_Int_vect_reg((u16)GIC_SGI3,
                     (irq_fn_ptr_t)gic_sgi3_handler,
                     (void *)0x0);		

    gic_Int_en(GIC_SGI3);		


}

#endif



void InitPeripheral(void)
{
	u32 reg;

#ifdef YESHEN_GPIO53
	reg =  readl((const volatile void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DIR_OFFSET));		
	reg |= 0x1<<24;
	writel(reg, (void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DIR_OFFSET));			//gpio53配置为输出
//	reg = readl((const volatile void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
//	reg |= 0x1<<24;
//	writel(reg, (void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio53输出高电平
	reg = readl((const volatile void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
	reg &= ~(0x1<<24);	
	writel(reg, (void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio53输出低电平
#endif
	

#ifdef YESHEN_GPIO_15_17
	reg =  readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET));		
	reg |= 0x1<<17;
	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET));			//gpio17配置为输出
	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
	reg |= 0x1<<17;
	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio17输出高电平,灭
//	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
//	reg &= ~(0x1<<17);	
//	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio17输出低电平,亮

	reg =  readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET));		
	reg |= 0x1<<15;
	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET));			//gpio15配置为输出
	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
	reg |= 0x1<<15;
	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio15输出高电平,灭
//	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
//	reg &= ~(0x1<<15);	
//	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio15输出低电平,亮
#endif


}

extern char secondary_trampoline, secondary_trampoline_end;

void boot_bm_on_cpu1(void)
{
	int trampoline_size;

	/* 开桥 */
	writel(0, 0xffd0501c);
	
	/* 映射复位异常向量，将secondary_trampoline和secondary_trampoline_end之间的代码搬运到0x0地址处*/
	trampoline_size = &secondary_trampoline_end - &secondary_trampoline;	//
	memcpy(0, &secondary_trampoline, trampoline_size);

	
	/* 将0x1F000000作为CPU1启动运行的地址 */
	writel(CPU1_START, cpu1start_addr_reg);

	asm __volatile__("dsb");

	/* 将CPU1从复位状态释放,然后cpu1从0x0地址开始执行 */
	writel(0x0, rst_manager_base_addr + 0x10);		

}


void debug_handler(void)
{
	uartprintf("enter core0 dubug handler\r\n");
}

void * byte_memset(void * s, u8 c, u32 count)
{
	u8 *xs = (u8 *)s;

	while (count--)
		*xs++ = c;

	return s;
}

void * word_memset(void * s, int c, u32 count)
{
	unsigned long *sl = (unsigned long *) s;
	unsigned long cl = 0;
	char *s8;
	int i;

	/* do it one word at a time (32 bits or 64 bits) while possible */
	if ( ((ulong)s & (sizeof(*sl) - 1)) == 0) {			//如果地址4字节对齐
		for (i = 0; i < sizeof(*sl); i++) {		
			cl <<= 8;
			cl |= c & 0xff;
		}
		while (count >= sizeof(*sl)) {
			*sl++ = cl;
			count -= sizeof(*sl);
		}
	}
	/* fill 8 bits at a time */
	s8 = (char *)sl;
	while (count--)
		*s8++ = c;

	return s;
}

#endif




int  main (void)
{
	u32 *p;
	s32 i;
	s32 j;
	volatile u32 cpu_flag;

	/* 检测在哪个cpu核上跑, a9 MPIDR         */
	asm __volatile__("dsb\n"
	"isb\n"
	"mrc p15, 0, %0, c0, c0, 5\n"
	"dsb\n"
	"isb\n"
	:"=r"(cpu_flag) : :"memory", "cc");	

	cpu_flag &= 0x3;	//CPU ID	


	/* 不该跑这条分支 */
	if (cpu_flag) {
		
		uartprintf("run on the wrong core,should run on core0.......\n");
		
		while (1) ;
	
	}

	/* 应该跑这条分支 */
	if (cpu_flag == 0) {
		malloc(5);
	
		InitPeripheral();	//初始化gpio,双核通信开始前17灭，15灭
		yeshen_timer_init(); //初始化定时器

		/* 证明cpu0已经启动,亮led17亮两秒 */
		uartprintf("cpu0.bin start running on cpu0.....\n");
		

		cpu_local_irq_disable(); //关闭本cpu的irq
		
		/**** 初始化GIC,包括设置和使能分发器和cpu接口 ******/
		//cpu0_gic_init();
		cpu0_gic_Int_init();
		/**** hook ISR callback ******/
		gic_sgi0_init();		//注册cpu0的sgi0中断处理函数，并使能sgi0
		
		/**** interrupt ready *****/
		cpu_local_irq_enable();		//使能本cpu的irq


		//启动cpu1
		boot_bm_on_cpu1();

		//yeshen_mdelay_nobreak(100);

		//
		// 使能SCU
		// --------
		asm __volatile__("dsb\n"
		"isb\n"
		"mrc    p15, 4, r0, c15, c0, 0\n"		
		"ldr	r1, [r0, #0x0]\n"
		"orr	r1, r1, #0x1\n"
		"str	r1, [r0, #0x0]\n"
		"dsb\n"
		"isb\n"
		: : :"memory", "cc");


		//
		// Join SMP
		// ---------
		asm __volatile__("dsb\n"
		"isb\n"
		"mov	 r0, #0x41\n"
		"mcr	 p15, 0, r0, c1, c0, 1\n"
		"dsb\n"
		"isb\n"
		: : :"memory", "cc");		

		
		//
		// 使能MMU和cache
		// ---------
		/* b0000 0000 0000 0000 0001 1000 0000 0101 ,开mmu和l1 cache,分支预测，虚拟地址开始作用 */
		asm __volatile__("dsb\n"
		"isb\n"
		"mrc    p15, 0, r1, c1, c0, 0\n"		
		"ldr	r2, =0x1805\n"
		"orr	r1, r1, r2\n"
		"mcr    p15, 0, r1, c1, c0, 0\n"
		"dsb\n"
		"isb\n"
		: : :"memory", "cc");


		void *p = malloc(10);
		uartprintf("addr of malloc return is %p\r\n",p);
		while (1) {
			led17_blink();
			yeshen_mdelay_nobreak(300);
		}

		u8 *pp;
		u32 *ppp;

#if 1
		/*
		* this part is prefetch abort test
		*/	
//		reinit_irq_handler_table();
//		reinit_vector();


		uartprintf("begin to test data abort\r\n");
		raise_data_abort_test();
		uartprintf("should not be returned to here\r\n");
		while (1) ;

#endif
		

#if 1
		/*
		* this part is for wbwa ddr virtual memory test
		*/
		while (1) {
			if (cpu0task_pending == 1) {
				//verify data from shared buf written by core1
				ppp = (u32 *)SHARE_BUF_MMU_START; 	
				for (i = 0; i < SHARE_BUF_SIZE/4; i++) {
					if (*ppp != SHARE_BUF_CORE1_NUM)
						uartprintf("check buf from core1 failed! i=0x%x, ,ppp=0x%x, *ppp=0x%x\r\n", i, ppp, *ppp);
					ppp++;
					
				}

				//write data to shared buf for core1 to read
				word_memset(SHARE_BUF_MMU_START, SHARE_BUF_CORE0_NUM, SHARE_BUF_SIZE/4);
				
				//dessert flag
				cpu0task_pending = 0;
				
				//turn off led17
				led17_off();
				
				//rasie sgi to core1 to start verify
				gic_raise_interrupt(CPU1, GIC_SGI1);

			}
		}
#endif

#if 1
		/*
		* this part is for wbwa on chip virtual memory test
		*/
		while (1) {
			if (cpu0task_pending == 1) {
				//verify data from shared buf written by core1
				ppp = (u32 *)SHARE_BUF_OCRAM_START; 	
				for (i = 0; i < SHARE_BUF_SIZE/4; i++) {
					if (*ppp != SHARE_BUF_CORE1_NUM)
						uartprintf("check buf from core1 failed! i=0x%x, ,ppp=0x%x, *ppp=0x%x\r\n", i, ppp, *ppp);
					ppp++;
					
				}

				//write data to shared buf for core1 to read
				word_memset(SHARE_BUF_OCRAM_START, SHARE_BUF_CORE0_NUM, SHARE_BUF_SIZE/4);
				
				//dessert flag
				cpu0task_pending = 0;
				
				//turn off led17
				led17_off();
				
				//rasie sgi to core1 to start verify
				gic_raise_interrupt(CPU1, GIC_SGI1);

			}
		}
#endif


		/*
		* this part is for nc virtual memory test
		*/
		while (1) {
			if (cpu0task_pending == 1) {
				//verify data from shared buf written by core1
				pp = (u8 *)SHARE_BUF_NOMMU_START;		
				for (i = 0; i < SHARE_BUF_SIZE; i++) {
					if (*pp != SHARE_BUF_CORE1_BYTE_NUM)
						uartprintf("check buf from core1 failed! i=0x%x, ,pp=0x%x, *pp=0x%x\r\n", i, pp, *pp);
					pp++;
					//uartprintf("i=%d,*p=%x\r\n", i, *pp);
				}
				//uartprintf("core0 verify data from core1 finish\r\n");
				//write data to shared buf for core1 to read
				byte_memset(SHARE_BUF_NOMMU_START, SHARE_BUF_CORE0_BYTE_NUM, SHARE_BUF_SIZE);
				//uartprintf("core0 write data to buf finish\r\n");
				//dessert flag
				cpu0task_pending = 0;
				
				//turn off led17
				led17_off();
				
				//rasie sgi to core1 to start verify
				gic_raise_interrupt(CPU1, GIC_SGI1);
//				uartprintf("core0 raise sgi 1 to core1 finish\r\n");
			}
		}		
	


		/*
		* this part is for sgi test only
		*/
		//等待双核通信
		while (1) {
			if (cpu0task_pending == 1) {	
				cpu0task_pending = 0;
				/* 延时半秒熄灭led17,几乎同时触发中断给cpu0,led15亮 */
				yeshen_mdelay_nobreak(500);		
				led17_off();
				gic_raise_interrupt(CPU1, GIC_SGI1);		
			}
		}

	}
	


}

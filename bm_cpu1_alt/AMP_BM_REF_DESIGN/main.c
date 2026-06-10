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


/* include compiler built-in stuff */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <inttypes.h>


/* include bm stuff */
#include "bmlog.h"
#include "io.h"
#include "types.h"
#include "amp_config.h"
#include "regs.h"
#include "mmap.h"
#include "irq.h"



/* include yeshen stuff */
#include "helper.h"
//#include "mm.h"


/* include altera stuff */
#include "utils.h"
#include "alt_generalpurpose_io.h"
#include "alt_interrupt.h"


/* altera test stuff */

typedef struct ALT_TEST_TIMER_CONTEXT_s
{
    // Number of times interrupt has been called.
    volatile int count;

    // Current part of the grey code to be displayed.
    volatile int code;
}
ALT_TEST_TIMER_CONTEXT_t;


ALT_TEST_TIMER_CONTEXT_t data = {0,0};

ALT_STATUS_CODE socfpga_int_config(ALT_INT_INTERRUPT_t int_id,
                                  alt_int_callback_t callback,
                                  void * context,uint32_t int_target);
void fpga_int_callback(uint32_t icciar, void * context);
ALT_STATUS_CODE disable_global_int(void);
ALT_STATUS_CODE init_global_int(void);
ALT_STATUS_CODE enable_global_int(void);
void fpga_interrupt_init(void);





#define UARTDEBUG
#ifdef UARTDEBUG
#define UART_DEBUG(format...) uartprintf(format)
#else
#define UART_DEBUG(format...) 
#endif



struct amp_share_param *asp = (struct amp_share_param *)SH_MEM_START;

/* 楠岃瘉ptr鎸囧悜鐨剆ize瀛楄妭鏄惁閮戒负val鎸囧悜鐨勫瓧鑺� */
int verify(u8 *ptr, u8 *val, u32 size)
{
	u32 i;
	for (i = 0; i < size; i++) {
		if (memcmp(ptr+i, val, 1)) 
			return -1;
	}
	return 0;
}

void watchdog_disable(void)
{
	u32 reg;
	reg = readl(0xffd05014);
	reg |= 0x1<<6;
	writel(reg, 0xffd05014);

	reg = readl(0xffd05014);
	reg &= ~(0x1<<6);
	writel(reg, 0xffd05014);

}


int  main (void)
{
	s32 i;
	s32 j;
	s32 alt_ret;
	volatile u32 cpu_flag;

	asm __volatile__("dsb\n"
	"isb\n"
	"mrc p15, 0, %0, c0, c0, 5\n"
	"dsb\n"
	"isb\n"
	:"=r"(cpu_flag) : :"memory", "cc");	

	cpu_flag &= 0x3;


	if (cpu_flag == 0) {
		
		uartprintf("run on the wrong core,should run on core1.......\n");
		
		while (1) ;
	
	}
	


	if (cpu_flag) {

		uartprintf("cpu1.bin start running on cpu1.....\n");	
			

#if 0		
		cpu_local_irq_disable(); 
		
		/**** interrupt initialize*******/ 	
// 		cpu1_gic_Int_init();
		cpu1_gic_init();
		/**** hook ISR callback ******/
		gic_sgi1_init();		
		

		/**** interrupt ready *****/
		cpu_local_irq_enable(); 	
#endif


#if 1
		disable_global_int();

		init_global_int();

		enable_global_int();
#endif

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
		// enable MMU cache
		// ---------
		asm __volatile__("dsb\n"
		"isb\n"
		"mrc	p15, 0, r1, c1, c0, 0\n"		
		"ldr	r2, =0x1805\n"
		"orr	r1, r1, r2\n"
		"mcr	p15, 0, r1, c1, c0, 0\n"
		"dsb\n"
		"isb\n"
		: : :"memory", "cc");

		//
		// enable l2 cache
		// ---------
		gree_cache_system_enable();	

		asm __volatile__("isb");

		/* test */
		while (1) {
			yeshen_mdelay_nobreak(300);
			gic_raise_interrupt(CPU0, GIC_SGI0);
		}
		
#if 0
		/*
		* this part is for test without mutex and semaphore
		*/
		u32 size = 1024;
		u32 *p = 0x20000000;		//鍏变韩鍐呭瓨鍦板潃
		u64 cnt = 0;
		u64 val_cnt = 0xffffffffffffffff;
		u32 wrong_cnt = 0;
		s32 ret;
		while (1) {
			cnt++;
			val_cnt--;
			led15_blink();
			//yeshen_mdelay_nobreak(100); 
			
			/* 寰�鍏变韩鍐呭瓨鍐�16涓猚nt鐨勭涓�瀛楄妭 */
			memset(p, val_cnt & 0xff, size);

			/* 楠岃瘉杩�16涓暟鎹槸鍚︽纭� */
			ret = verify((u8 *)p, (u8 *)&val_cnt, size);
			if (ret) {
				wrong_cnt++;
				//uartprintf("core1 wrong cnt %d\r\n",wrong_cnt);
			}

		}
#endif	


#if 0
		/*
		* this part is for mutex and semaphore test and use mutex with block
		*/
		u32 *p = 0x20000000;		//鍏变韩鍐呭瓨鍦板潃
		u64 cnt = 0;
		u32 wrong_cnt = 0;
		s32 ret;		
		void *mutex;					
		mutex = init_mutex();	//鍒濆鍖栭攣
		while (1) {
			cnt++;
			//led15_blink();
			//yeshen_mdelay_nobreak(100);

			/* 鍔犻攣 */
			lock_mutex(mutex);

			/* 寰�鍏变韩鍐呭瓨鍐�16涓猚nt鐨勭涓�瀛楄妭 */
			memset(p, cnt & 0xff, 16);

			/* 楠岃瘉杩�16涓暟鎹槸鍚︽纭� */
			ret = verify((u8 *)p, (u8 *)&cnt, 16);
			if (ret) {
				wrong_cnt++;
				uartprintf("core1 wrong cnt %d\r\n",wrong_cnt);
			}		

			/* 瑙ｉ攣 */
			unlock_mutex(mutex);
		}

#endif	



#if 0
		/*
		* this part is for mutex and semaphore test and use semaphore with block
		*/
		u32 *p = 0x20000000;		//鍏变韩鍐呭瓨鍦板潃
		u32 cnt = 0xffffffff;
		u32 wrong_cnt = 0;
		s32 ret;		
		void *sem;					
		sem = init_semaphore(1);	//鍒濆鍖栦俊鍙烽噺涓�1
		while (1) {
			cnt--;
			led15_blink();
			yeshen_mdelay_nobreak(100); 

			/* 鑾峰彇淇″彿閲� */
			sem_dec(sem);

			/* 寰�鍏变韩鍐呭瓨鍐�16涓猚nt鐨勭涓�瀛楄妭 */
			memset(p, cnt & 0xff, 16);

			/* 楠岃瘉杩�16涓暟鎹槸鍚︽纭� */
			ret = verify((u8 *)p, (u8 *)&cnt, 16);
			if (ret) {
				wrong_cnt++;
				uartprintf("core1 wrong cnt %d\r\n",wrong_cnt);
			}		

			/* 閲婃斁淇″彿閲� */
			sem_inc(sem);
		}
						
#endif	

#if 0	
		/*
		* this part is for mutex and semaphore test and use mutex without block
		*/
		u32 *p = 0x20000000;		//鍏变韩鍐呭瓨鍦板潃
		u32 cnt = 0xffffffff;
		u32 wrong_cnt = 0;
		u32 lock_cnt = 0;
		s32 ret;		
		void *mutex;					
		mutex = init_mutex();	//鍒濆鍖栭攣
		while (1) {
			cnt--;

			/* 鍔犻攣 */
			ret = lock_mutex_noblock(mutex);
			if (ret == -1) {
				lock_cnt++;
				led15_blink();
				yeshen_mdelay_nobreak(50);
				continue;
			}
			
			/* 寰�鍏变韩鍐呭瓨鍐�16涓猚nt鐨勭涓�瀛楄妭 */
			memset(p, cnt & 0xff, 16);

			/* 楠岃瘉杩�16涓暟鎹槸鍚︽纭� */
			ret = verify((u8 *)p, (u8 *)&cnt, 16);
			if (ret) {
				wrong_cnt++;
				uartprintf("core1 wrong cnt %d\r\n",wrong_cnt);
			}
			/* 瑙ｉ攣 */
			unlock_mutex_noblock(mutex);
			 
		}
						
#endif	


#if 0
		/*
		* this part is for mutex and semaphore test and use semaphore without block
		*/
		u32 *p = 0x20000000;		//鍏变韩鍐呭瓨鍦板潃
		u32 cnt = 0xffffffff;
		u32 wrong_cnt = 0;
		u32 lock_cnt = 0;
		s32 ret;		
		void *sem;					
		sem = init_semaphore(1);	//鍒濆鍖栦俊鍙烽噺
		while (1) {
			cnt--;

			/* 鑾峰彇淇″彿閲� */
			ret = sem_dec_noblock(sem);
			if (ret == -1) {
				lock_cnt++;
				led17_blink();
				yeshen_mdelay_nobreak(50);
				continue;
			}
			
			/* 寰�鍏变韩鍐呭瓨鍐�16涓猚nt鐨勭涓�瀛楄妭 */
			memset(p, cnt & 0xff, 16);

			/* 楠岃瘉杩�16涓暟鎹槸鍚︽纭� */
			ret = verify((u8 *)p, (u8 *)&cnt, 16);
			if (ret) {
				wrong_cnt++;
				uartprintf("core1 wrong cnt %d\r\n",wrong_cnt);
			}
			/* 閲婃斁淇″彿閲� */
			sem_inc_noblock(sem);
			 
		}
								
#endif	





#if 0
		/*
		* this part is neon inter test with cache without verify
		*/
		s32 count = 0;
		count = 0;
		gic_raise_interrupt(CPU0, GIC_SGI0);	
		while (1) {
			if (cpu1task_pending == 1) {
					
				//normal operation
				normal_addl_noverify(456, 123, 0x8000); 			
				normal_subl_noverify(456, 123, 0x8000);
				//uartprintf("normal inter operation counting %d\r\n", count++);

				//dessert flag
				cpu1task_pending = 0;
				
				//turn off led15
				led15_off();

				//rasie sgi to core0 to start verify
				gic_raise_interrupt(CPU0, GIC_SGI0);

			}
		}
#endif		

#if 0
		/*
		* this part is vfp test with cache without verify
		*/
		s32 count = 0;
		count = 0;
		gic_raise_interrupt(CPU0, GIC_SGI0);	
		while (1) {
			if (cpu1task_pending == 1) {
					
				//normal operation
				normal_mul_noverify(456.123, 123.456, 0x8000); 			
				normal_div_noverify(456.123, 123.456, 0x8000);
				//uartprintf("normal float operation counting %d\r\n", count++);

				//dessert flag
				cpu1task_pending = 0;
				
				//turn off led15
				led15_off();

				//rasie sgi to core0 to start verify
				gic_raise_interrupt(CPU0, GIC_SGI0);

			}
		}
#endif	


#if 0

		/*
		* this part is vfp float test with cache
		*/
	
		//initilze opd1 and opd2 memory
		float_memset(SHARE_BUF_NEON_OPD1, 654.321, SHARE_BUF_NEON_SIZE);
		float_memset(SHARE_BUF_NEON_OPD2, 123.456, SHARE_BUF_NEON_SIZE);

		//neon float operation	
		normal_float_div(SHARE_BUF_NEON_OPD1,SHARE_BUF_NEON_OPD2,NEON_RESULT,SHARE_BUF_NEON_SIZE);
		
		//rasie sgi to core0 to start verify
		gic_raise_interrupt(CPU0, GIC_SGI0);
		while (1) {
			if (cpu1task_pending == 1) {
				//verify data from shared buf written by core0
				if (normal_mul_verify(SHARE_BUF_NEON_OPD1,SHARE_BUF_NEON_OPD2,NEON_RESULT,SHARE_BUF_NEON_SIZE))
					uartprintf("check data failed from core0\r\n");

				//vfp operation
				normal_float_div(SHARE_BUF_NEON_OPD1,SHARE_BUF_NEON_OPD2,NEON_RESULT,SHARE_BUF_NEON_SIZE);
				
				//dessert flag
				cpu1task_pending = 0;
				
				//turn off led15
				led15_off();

				//rasie sgi to core0 to start verify
				gic_raise_interrupt(CPU0, GIC_SGI0);

			}
		}

#endif	



#if 0
		/*
		* this part is neon inter test with cache
		*/
		u32 *opd1;
		u32 *opd2;
		u32 *result;
		//initilze opd1 and opd2 memory
		word_memset(SHARE_BUF_NEON_OPD1, 0xAAAAAAAA, SHARE_BUF_NEON_SIZE);
		word_memset(SHARE_BUF_NEON_OPD2, 0x55555555, SHARE_BUF_NEON_SIZE);
			
		//neon operation
		opd1 = (u32 *)SHARE_BUF_NEON_OPD1; 
		opd2 = (u32 *)SHARE_BUF_NEON_OPD2;
		result = (u32 *)NEON_RESULT;
		normal_subl(opd1,opd2,result,SHARE_BUF_NEON_SIZE);
	
		//rasie sgi to core0 to start verify
		gic_raise_interrupt(CPU0, GIC_SGI0);	
		while (1) {
			if (cpu1task_pending == 1) {
				//verify data from shared buf written by core0
				opd1 = (u32 *)SHARE_BUF_NEON_OPD1; 
				opd2 = (u32 *)SHARE_BUF_NEON_OPD2;
				result = (u32 *)NEON_RESULT;
				for (i = 0; i < SHARE_BUF_NEON_SIZE; i++) {
					if (*result != (*opd1 + *opd2))
						uartprintf("check sum from core0 neon count failed! i=0x%x, *opd1=0x%x, *opd2=0x%x, *result=0x%x\r\n", i, *opd1, *opd2, *result);
					opd1++;
					opd2++;
					result++;
				}
					
				//neon operation
				opd1 = (u32 *)SHARE_BUF_NEON_OPD1; 
				opd2 = (u32 *)SHARE_BUF_NEON_OPD2;
				result = (u32 *)NEON_RESULT;
				normal_subl(opd1,opd2,result,SHARE_BUF_NEON_SIZE);

				//dessert flag
				cpu1task_pending = 0;
				
				//turn off led15
				led15_off();

				//rasie sgi to core0 to start verify
				gic_raise_interrupt(CPU0, GIC_SGI0);

			}
		}
#endif


#if 0
		/*
		* this part is for wbwa ddr virtual memory test
		*/
		u32 *ppp;
		word_memset(SHARE_BUF_MMU_START, SHARE_BUF_CORE1_NUM, SHARE_BUF_SIZE/4);
		//rasie sgi to core1 to start verify
		gic_raise_interrupt(CPU0, GIC_SGI0);	

		while (1) {
			if (cpu1task_pending == 1) {
				//verify data from shared buf written by core0
				ppp = (u32 *)SHARE_BUF_MMU_START; 
				for (i = 0; i < SHARE_BUF_SIZE/4; i++) {
					if (*ppp != SHARE_BUF_CORE0_NUM)
						uartprintf("check buf from core0 failed! i=0x%x, ppp=0x%x, *ppp=0x%x\r\n", i, ppp, *ppp);
					ppp++;

				}

				//write data to shared buf for core0 to read
				word_memset(SHARE_BUF_MMU_START, SHARE_BUF_CORE1_NUM, SHARE_BUF_SIZE/4);
				uartprintf("core1 write data to buf finish\r\n");
				//uartprintf("counting %d\r\n",count++);
				//dessert flag
				cpu1task_pending = 0;
				
				//turn off led15
				led15_off();

				//rasie sgi to core0 to start verify
				gic_raise_interrupt(CPU0, GIC_SGI0);


			}
		}
#endif

#if 0		
		/*
		* this part is for wbwa on chip virtual memory test
		*/
		u32 *ppp;
		word_memset(SHARE_BUF_OCRAM_START, SHARE_BUF_CORE1_NUM, SHARE_BUF_SIZE/4);
		//rasie sgi to core0 to start verify
		gic_raise_interrupt(CPU0, GIC_SGI0);	

		while (1) {
			if (cpu1task_pending == 1) {
				//verify data from shared buf written by core0
				ppp = (u32 *)SHARE_BUF_OCRAM_START; 
				for (i = 0; i < SHARE_BUF_SIZE/4; i++) {
					if (*ppp != SHARE_BUF_CORE0_NUM)
						uartprintf("check buf from core0 failed! i=0x%x, ppp=0x%x, *ppp=0x%x\r\n", i, ppp, *ppp);
					ppp++;

				}

				//write data to shared buf for core0 to read
				word_memset(SHARE_BUF_OCRAM_START, SHARE_BUF_CORE1_NUM, SHARE_BUF_SIZE/4);
				//uartprintf("counting %d\r\n",count++);
				//dessert flag
				cpu1task_pending = 0;
				
				//turn off led15
				led15_off();
	
				//rasie sgi to core0 to start verify
				gic_raise_interrupt(CPU0, GIC_SGI0);


			}
		}
#endif


		
	}
 


}



/* altera test stuff */

void PDI_Interrupt_Init(void)
{

	ALT_STATUS_CODE status = ALT_E_SUCCESS;


    // PDI�ж���������gpio12
//	socfpga_int_config(ALT_INT_INTERRUPT_GPIO0,EcatIsr, &ecs_data,0x1);
	// 0 = input (default). 1 = output.
	alt_gpio_port_datadir_set(ALT_GPIO_PORTA,ALT_GPIO_BIT12, 0);

	// level-sensitive ( =0) or edge-triggered ( =1)
	alt_gpio_port_int_type_set(ALT_GPIO_PORTA,ALT_GPIO_BIT12, (uint32_t)1<<12);

   //  interrupt polarity of the signals  0: active-low or falling-edge mode (default)
	alt_gpio_port_int_pol_set(ALT_GPIO_PORTA,ALT_GPIO_BIT12, 0);

//	alt_gpio_port_debounce_set(ALT_GPIO_PORTA,ALT_GPIO_BIT12, (uint32_t)1<<12);

	alt_gpio_port_int_mask_set(ALT_GPIO_PORTA,ALT_GPIO_BIT12, 0);

	alt_gpio_port_int_enable(ALT_GPIO_PORTA, (uint32_t)1<<12);

	alt_int_dist_priority_set(ALT_INT_INTERRUPT_GPIO0,0x20);

	alt_int_dist_secure_enable(ALT_INT_INTERRUPT_GPIO0);
//	alt_int_dist_secure_disable(ALT_INT_INTERRUPT_GPIO0);

	alt_int_dist_enable(ALT_INT_INTERRUPT_GPIO0);

}

ALT_STATUS_CODE disable_global_int(void)
{

	ALT_STATUS_CODE status = ALT_E_SUCCESS;
	
	if (status == ALT_E_SUCCESS)
	{
		status = alt_int_global_disable();
	}

	
	if (status == ALT_E_SUCCESS)
	{
		status = alt_int_cpu_disable();
	}


	return status;

}


ALT_STATUS_CODE init_global_int(void)
{
	ALT_STATUS_CODE status = ALT_E_SUCCESS;

	// Initialize the global and CPU interrupt items
	if (status == ALT_E_SUCCESS)
		{
			status = alt_int_global_init();
		}
	if (status == ALT_E_SUCCESS)
		{
			status = alt_int_cpu_init();
		}

//	alt_int_cpu_config_set(0,1,1);

	return status;

}

ALT_STATUS_CODE enable_global_int(void)
{

	ALT_STATUS_CODE status = ALT_E_SUCCESS;

	// Enable the CPU and global interrupt
	if (status == ALT_E_SUCCESS)
	{
		// alt_setbits_word(alt_int_base_cpu + 0x0, 0x1);
		status = alt_int_cpu_enable();
	}

	if (status == ALT_E_SUCCESS)
	{
		//alt_setbits_word(alt_int_base_dist + 0x0, 0x1);
		status = alt_int_global_enable();
	}

	return status;

}



void fpga_interrupt_init(void)
{
	ALT_STATUS_CODE status = ALT_E_SUCCESS;

	if(status == ALT_E_SUCCESS)
		status = socfpga_int_config( ALT_INT_INTERRUPT_F2S_FPGA_IRQ0,
				fpga_int_callback, &data,0x2);


	//  Interrupt Configuration Registers
	if(status == ALT_E_SUCCESS)
	status = alt_int_dist_trigger_set(ALT_INT_INTERRUPT_F2S_FPGA_IRQ0,
			ALT_INT_TRIGGER_EDGE);

	alt_int_dist_priority_set(ALT_INT_INTERRUPT_F2S_FPGA_IRQ0,0x10);

	// Interrupt Security Registers   (group0)
//	if(status == ALT_E_SUCCESS)

	alt_int_dist_secure_enable(ALT_INT_INTERRUPT_F2S_FPGA_IRQ0);
//		alt_int_dist_secure_disable(ALT_INT_INTERRUPT_F2S_FPGA_IRQ0);
	 // Enable the distributor

	 if (status == ALT_E_SUCCESS)
	 {
		 status = alt_int_dist_enable(ALT_INT_INTERRUPT_F2S_FPGA_IRQ0);

	 }
}


//
// Initializes and enables the interrupt controller.
//
ALT_STATUS_CODE socfpga_int_config(ALT_INT_INTERRUPT_t int_id,
                                  alt_int_callback_t callback,
                                  void * context,uint32_t int_target)
{
	 ALT_STATUS_CODE status = ALT_E_SUCCESS;

	  //
	 // Setup the interrupt specific items
	 //

	 if (status == ALT_E_SUCCESS)
	 {
		 status = alt_int_isr_register(int_id, callback, context);
	 }

	 if (   (status == ALT_E_SUCCESS)
		 && (int_id >= 32)) // Ignore target_set() for non-SPI interrupts.
	 {

		 status = alt_int_dist_target_set(int_id, int_target);
	 }

    return status;

}


void fpga_int_callback(uint32_t icciar, void * context)
{
	;
}


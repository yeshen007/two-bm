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
void sgi0_callback(uint32_t icciar, void * context);


ALT_STATUS_CODE init_global_int(void);
ALT_STATUS_CODE enable_global_int(void);
ALT_STATUS_CODE disable_global_int(void);
void fpga_interrupt_init(void);




struct heap_block {
	unsigned char *ptr;
	int size;
};

#define MOD (1<<12)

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

u32 next_seed = 1;

u32 mrand(void)
{
	next_seed = next_seed * 1103515245 + 12543;
	return (u32)(next_seed>>16) % 32768;
}


#define UARTDEBUG
#ifdef UARTDEBUG
#define UART_DEBUG(format...) uartprintf(format)
#else
#define UART_DEBUG(format...) 
#endif

struct amp_share_param *asp = (struct amp_share_param *)SH_MEM_START;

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

	cpu_flag &= 0x3;	//CPU ID	



	if (cpu_flag) {
		
		uartprintf("run on the wrong core,should run on core0.......\n");
		
		while (1) ;
	
	}

	
	if (cpu_flag == 0) {
	
		uartprintf("cpu0.bin start running on cpu0.....\n");
		InitPeripheral();	
		yeshen_timer_init(); 

		watchdog_disable();
		alt_ret = test_bridge_setup(ALT_BRIDGE_H2F);
		alt_ret = test_bridge_setup(ALT_BRIDGE_LWH2F);
		alt_ret = test_fpga_setup();


#if 0
		cpu_local_irq_disable(); 
		
		/**** interrupt initialize ******/
		cpu0_gic_init();

		gic_Int_pri(GIC_SGI1, 0x80);
		gic_Int_pri(GIC_SGI2, 0xa0);
		gic_Int_pri(GIC_SGI3, 0xa8);
		
		/**** hook ISR callback ******/
		gic_sgi0_init();	
		gic_sgi1_init();
		gic_sgi2_init();
		gic_sgi3_init();
		
		/**** interrupt ready *****/
		cpu_local_irq_enable();		
#endif


#if 1
	
		disable_global_int();
		init_global_int();
		fpga_interrupt_init();
		enable_global_int();

	
#endif


		set_mutex_semaphore_flag();


		boot_bm_on_cpu1();


		//
		// enable SCU
		// --------
		__asm __volatile__("dsb\n"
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
		__asm __volatile__("dsb\n"
		"isb\n"
		"mov	 r0, #0x41\n"
		"mcr	 p15, 0, r0, c1, c0, 1\n"
		"dsb\n"
		"isb\n"
		: : :"memory", "cc");		

		
		//
		// enable MMU cache
		// ---------
		__asm __volatile__("dsb\n"
		"isb\n"
		"mrc    p15, 0, r1, c1, c0, 0\n"		
		"ldr	r2, =0x1805\n"
		"orr	r1, r1, r2\n"
		"mcr    p15, 0, r1, c1, c0, 0\n"
		"dsb\n"
		"isb\n"
		: : :"memory", "cc");


		/*  test */
		alt_int_dist_priority_set(GIC_SGI0, 0x80);
		alt_int_isr_register(GIC_SGI0, sgi0_callback, NULL);
		alt_int_dist_enable(GIC_SGI0);


#if 1
	//---------------------------------------------------------------------------
	//	uart0初始化
	//---------------------------------------------------------------------------
		ALT_16550_HANDLE_t handle;

		ALT_16550_BUFFER_t buffer;

		ALT_STATUS_CODE status = ALT_E_SUCCESS;

		uint8_t RevBuffer[256];
		uint8_t TxBuffer[256];

		uint8_t myBuffer[20] = "altera1234";

		strcpy(TxBuffer,myBuffer);
		
		handle.device	  = ALT_16550_DEVICE_SOCFPGA_UART0;
		handle.location   = 0;
		handle.clock_freq = 0;
	
		// Construct the UART "friendly" name.
		char uart_name[64];
	
		switch (handle.device)
		{
			case ALT_16550_DEVICE_SOCFPGA_UART0:
				strncpy(uart_name, "SOCFPGA_UART0", sizeof(uart_name));
				break;
			case ALT_16550_DEVICE_SOCFPGA_UART1:
				strncpy(uart_name, "SOCFPGA_UART1", sizeof(uart_name));
				break;
			case ALT_16550_DEVICE_ALTERA_16550_UART:
				snprintf(uart_name, sizeof(uart_name), "ALTERA_16550_UART[%p]", handle.location);
				break;
			default:
				return ALT_E_BAD_ARG;
		}


	// Start the UART
    if (status == ALT_E_SUCCESS)
        status = socfpga_16550_start(&handle, handle.device, handle.location, handle.clock_freq, uart_name,
                                     &buffer, ALT_INT_INTERRUPT_UART0, 0);
	
	alt_16550_fifo_read(&handle,&RevBuffer[0],10); //读

	alt_16550_fifo_write_safe(&handle,&TxBuffer[0],10,true);	//发送

	while (1) ;

#if 1
	// 周期性查询串口缓存是否接收到数据
		Uart_Monitor();
	// 监控串口总线空闲时间 = 10*0.1ms
		UartRxMonitor(100);  //125us时为50



	// RS485通信接收数据帧解码
		if(ResolveFlag == 1)
		{
			ResolveFlag = 0;
			ResolveFrame(&RevBuffer[0],RxCnt);	//将这个换成简单的回送
			RxCnt = 0;
		}
#endif

		
#endif

#if 0
		/*
		* this part is for test without mutex and semaphore
		*/
		u32 size = 1024;
		u32 *p = 0x20000000;		
		u64 cnt = 0;
		u64 val_cnt = 0;
		u32 wrong_cnt = 0;

		s32 ret;
		while (1) {
			cnt++;
			val_cnt++;
			led17_blink();
			//yeshen_mdelay_nobreak(200);
			
			memset(p, val_cnt & 0xff, size);

			ret = verify((u8 *)p, (u8 *)&val_cnt, size);
			if (ret) {
				wrong_cnt++;
				//uartprintf("core0 wrong cnt %d\r\n",wrong_cnt);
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
			//led17_blink();
			//yeshen_mdelay_nobreak(100);

			/* 鍔犻攣 */
			lock_mutex(mutex);

			/* 寰�鍏变韩鍐呭瓨鍐�16涓猚nt鐨勭涓�瀛楄妭 */
			memset(p, cnt & 0xff, 16);

			/* 楠岃瘉杩�16涓暟鎹槸鍚︽纭� */
			ret = verify((u8 *)p, (u8 *)&cnt, 16);
			if (ret) {
				wrong_cnt++;
				uartprintf("core0 wrong cnt %d\r\n",wrong_cnt);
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
		u32 cnt = 0;
		u32 wrong_cnt = 0;
		s32 ret;		
		void *sem;					
		sem = init_semaphore(1);	//鍒濆鍖栦俊鍙烽噺涓�1
		while (1) {
			cnt++;
			led17_blink();
			yeshen_mdelay_nobreak(100); 

			/* 鑾峰彇淇″彿閲� */
			sem_dec(sem);

			/* 寰�鍏变韩鍐呭瓨鍐�16涓猚nt鐨勭涓�瀛楄妭 */
			memset(p, cnt & 0xff, 16);

			/* 楠岃瘉杩�16涓暟鎹槸鍚︽纭� */
			ret = verify((u8 *)p, (u8 *)&cnt, 16);
			if (ret) {
				wrong_cnt++;
				uartprintf("core0 wrong cnt %d\r\n",wrong_cnt);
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
		u32 cnt = 0;
		u32 wrong_cnt = 0;
		u32 lock_cnt = 0;
		s32 ret;		
		void *mutex;					
		mutex = init_mutex();	//鍒濆鍖栭攣
		while (1) {
			cnt++;

			/* 鍔犻攣 */
			ret = lock_mutex_noblock(mutex);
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
				uartprintf("core0 wrong cnt %d\r\n",wrong_cnt);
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
		u32 cnt = 0;
		u32 wrong_cnt = 0;
		u32 lock_cnt = 0;
		s32 ret;		
		void *sem;					
		sem = init_semaphore(1);	//鍒濆鍖栦俊鍙烽噺
		while (1) {
			cnt++;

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
				uartprintf("core0 wrong cnt %d\r\n",wrong_cnt);
			}
			/* 閲婃斁淇″彿閲� */
			sem_inc_noblock(sem);
			 
		}
						
#endif	




#if 0
		led17_on();
		yeshen_mdelay_nobreak(300);
		led17_off();
		yeshen_mdelay_nobreak(300);
		led17_on();

		uartprintf("going to test newlib c malloc and free\r\n");

		yeshen_mdelay_nobreak(2000);
		u32 *py,*px,*pz;
		u32 *pbig,*phug,*pshit;
		py = malloc(4);
		px = malloc(0x1000);
		pz = malloc(4);
		pbig = malloc(0x10000000);
		phug = malloc(0x0e000000);
//		pshit = malloc(0x100000);		
		memset(py, 0, 4);
		memset(py, 55, 1);
		memset(px, 0, 0x1000);
		memset(px, 66, 1);
		memset(pz, 0, 4);
		memset(pz, 77, 1);		
		memset(pbig, 0, 4);
		memset(pbig, 88, 1);
		memset(phug, 0, 4);
		memset(phug, 99, 1);
//		memset(pshit, 0, 0x100000);
//		memset(pshit, 100, 1);		
		uartprintf("py %p\r\n",py);
		uartprintf("the thing in py %d\r\n",*py);
		uartprintf("px %p\r\n",px);
		uartprintf("the thing in px %d\r\n",*px);
		uartprintf("pz %p\r\n",pz);
		uartprintf("the thing in pz %d\r\n",*pz);
		uartprintf("pbig %p\r\n",pbig);
		uartprintf("the thing in pbig %d\r\n",*pbig);
		uartprintf("phug %p\r\n",phug);
		uartprintf("the thing in phug %d\r\n",*phug);	
//		uartprintf("pshit %p\r\n",pshit);
//		uartprintf("the thing in pshit %d\r\n",*pshit);		
		free(py);
		free(px);
		free(pz);
		free(pbig);
		free(phug);
//		free(pshit);
		uartprintf("good\r\n");
		while (1) {
			led17_blink();
			yeshen_mdelay_nobreak(300);
		}
#endif
		
#if 0
		/*
		* this part is for heap test with uart
		*/
/*		u32 *pm[100];
		uartprintf("begin to test malloc and free\r\n");
		for (i = 0; i < 100; i++) {
			pm[i] = mm_malloc(4);
			uartprintf("mm_malloc return\r\n");
			memset(pm[i], i+1, 4);
			//memset(pm[i]+15, 0, 1);
		}

		for (i = 0; i<100; i++) {
			uartprintf("the content in pm[%d] is %x\r\n", i, *pm[i]);
			mm_free(pm[i]);
		}
		while (1) ;		//hang
*/

#define BLOCK_NUM 500
	static struct heap_block heap_blocks[BLOCK_NUM];

	for ( ; ; ) {

		u32 ii,jj;
		u32 randsize;
		int bitmap[BLOCK_NUM] = {0};
		uartprintf("one big circle test begin\n");
		led15_on();
		/* malloc and write value */
		for (ii = 0; ii < BLOCK_NUM; ii++) {
			randsize = (mrand() % MOD) + 1;
			heap_blocks[ii].ptr = (unsigned char *)mm_malloc(randsize);
			if (heap_blocks[ii].ptr == NULL) {
				led17_off();
				hang();
			}
			heap_blocks[ii].size = randsize;
			bitmap[ii] = 1;
			memset(heap_blocks[ii].ptr, ii, randsize);
			uartprintf("malloc and write one block\r\n");
			led17_on();
			
			if ((ii > 0) && (ii % 3 == 0)) {
				jj = (mrand() % ii) + 1;
				if (bitmap[jj] == 1) {
					if (verify(heap_blocks[jj].ptr, (unsigned char *)&jj, heap_blocks[jj].size)) {
						uartprintf("verify heap_blocks[%d] wrong\n",jj);
						led17_off();
						hang();
					}
					mm_free(heap_blocks[jj].ptr);
					bitmap[jj] = 0;
					uartprintf("random free one block\r\n");
					led17_off();
				}
			}
		}

		/* verify and free*/
		for (ii = 0; ii < BLOCK_NUM; ii++) {
			if (bitmap[ii] == 1) {
				if (verify(heap_blocks[ii].ptr, (unsigned char *)&ii, heap_blocks[ii].size)) {
					uartprintf("verify heap_blocks[%d] wrong\n",ii);
					led17_off();
					hang();
				}			
				mm_free(heap_blocks[ii].ptr);
				bitmap[ii] = 0;
				uartprintf("verify and free one block\r\n");
				led17_off();
			}
		}
		uartprintf("one big circle test done\n");	
		led15_off();
		yeshen_mdelay_nobreak(1000);
	}
#endif


#if 0
		/*
		* this part is for neon inter test with cache without verify
		*/
		s32 count = 0;
		count = 0;
		while (1) {
			if (cpu0task_pending == 1) {

				//neon operation
				neon_addd_noverify(456, 123, 0x4000); 			
				neon_subd_noverify(456, 123, 0x4000); 
				//uartprintf("neon operation counting %d\r\n", count++);
			
				//dessert flag
				cpu0task_pending = 0;
				
				//turn off led17
				led17_off();
				
				//rasie sgi to core1 to start verify
				gic_raise_interrupt(CPU1, GIC_SGI1);

			}
		}
#endif

#if 0
		/*
		* this part is for vfp test with cache without verify
		*/
		s32 count = 0;
		count = 0;
		while (1) {
			if (cpu0task_pending == 1) {

				//vfp operation
				vfp_mul_noverify(456.123, 123.456, 0x8000);
				vfp_div_noverify(456.123, 123.456, 0x8000); 
				//uartprintf("vfp operation counting %d\r\n", count++);
			
				//dessert flag 
				cpu0task_pending = 0;
				
				//turn off led17
				led17_off();
				
				//rasie sgi to core1 to start verify
				gic_raise_interrupt(CPU1, GIC_SGI1);

			}
		}
#endif





#if 0
		/*
		* this part is vfp float test with cache
		*/
	
		while (1) {
			if (cpu0task_pending == 1) {
				//verify data from shared buf written by core1
				if (normal_div_verify(SHARE_BUF_NEON_OPD1,SHARE_BUF_NEON_OPD2,NEON_RESULT,SHARE_BUF_NEON_SIZE))
					uartprintf("check data failed from core1\r\n");
	
				//neon operation
				normal_float_mul(SHARE_BUF_NEON_OPD1,SHARE_BUF_NEON_OPD2,NEON_RESULT,SHARE_BUF_NEON_SIZE);

				//dessert flag
				cpu0task_pending = 0;
				
				//turn off led17
				led17_off();

				//rasie sgi to core0 to start verify
				gic_raise_interrupt(CPU1, GIC_SGI1);

			}
		}

#endif			


#if 0
		/*
		* this part is for neon inter test with cache with verify
		*/
		u32 *opd1;
		u32 *opd2;
		u32 *result;

		while (1) {
			if (cpu0task_pending == 1) {
				//verify data from shared buf written by core1
				opd1 = (u32 *)SHARE_BUF_NEON_OPD1; 
				opd2 = (u32 *)SHARE_BUF_NEON_OPD2;
				result = (u32 *)NEON_RESULT;
				for (i = 0; i < SHARE_BUF_NEON_SIZE; i++) {
					if (*result != (*opd1 - *opd2))
						uartprintf("check sub from core1 neon count failed! i=0x%x, *opd1=0x%x, *opd2=0x%x, *result=0x%x\r\n", i, *opd1, *opd2, *result);
					opd1++;
					opd2++;
					result++;
				}

				//neon operation
				opd1 = (u32 *)SHARE_BUF_NEON_OPD1; 
				opd2 = (u32 *)SHARE_BUF_NEON_OPD2;
				result = (u32 *)NEON_RESULT;
				normal_addl(opd1,opd2,result,SHARE_BUF_NEON_SIZE);				
						
				//dessert flag
				cpu0task_pending = 0;
				
				//turn off led17
				led17_off();
				
				//rasie sgi to core1 to start verify
				gic_raise_interrupt(CPU1, GIC_SGI1);

			}
		}
#endif


		
#if 0
		/*
		* this part is for wbwa ddr virtual memory test
		*/
		u32 *ppp;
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
				uartprintf("core0 write data to buf finish\r\n");				
				//dessert flag
				cpu0task_pending = 0;
				
				//turn off led17
				led17_off();
				
				//rasie sgi to core1 to start verify
				gic_raise_interrupt(CPU1, GIC_SGI1);

			}
		}
#endif

#if 0
		/*
		* this part is for wbwa on chip virtual memory test
		*/
		u32 *ppp;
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


void fpga_interrupt_init(void)
{
	ALT_STATUS_CODE status = ALT_E_SUCCESS;

	if(status == ALT_E_SUCCESS)
		status = socfpga_int_config( ALT_INT_INTERRUPT_F2S_FPGA_IRQ0,
				fpga_int_callback, &data,0x1);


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

void sgi0_callback(uint32_t icciar, void * context)
{
	led17_blink();
}



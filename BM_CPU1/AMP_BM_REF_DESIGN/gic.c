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


#include <types.h>
#include <regs.h>
#include <fpga_regs.h>
#include <io.h>
#include <irq.h>
#include <dma.h>
#include <twd.h>
#include <bmlog.h>
#include <amp_config.h>


extern u32 gINTtestDone;
extern u32 gDMAtestDone;

extern struct amp_share_param *asp;
extern raw_spinlock_fn _raw_spinlock;
extern raw_spinunlock_fn _raw_spinunlock;


static  gic_irq_vect_t  gic_vect_tbl[MAX_IRQ_NR]; 
void gic_Int_cfg (u16 irq, u16 prio, u16 pol);

inline void gic_raise_interrupt(u32 target_cpu, u32 sgi)
{
	GIC_INT_REG_ICDSGIR = (target_cpu << 16) | sgi;
}

#ifdef NEED_SAVE_RESTORE_GIC_REGS_FROM_BM
void gic_dist_save(void)
{
	int i, j, gic_irqs;
	struct bm_gic_chip_data *gic_data = (struct bm_gic_chip_data *)(AMPPHY_START + AMP_GIC_DATA_OFFSET);
	void *base = (void *)GIC_INT_DIST_BASE;

	gic_irqs = gic_data->gic_irqs;
	for (i = 32, j = 0; i < gic_irqs; i += 16, j++)
		gic_data->saved_spi_conf[j] = readl(base + 0xc00 + i * 4 / 16);

	for (i = 32, j = 0; i < gic_irqs; i += 4, j++)
		gic_data->saved_spi_target[j] = readl(base + 0x800 + i * 4 / 4);

	for (i = 32, j = 0; i < gic_irqs; i += 4, j++)
		gic_data->saved_spi_prio[j] = readl(base + 0x400 + i * 4 / 4);

	for (i = 32, j = 0; i < gic_irqs; i += 32, j++)
		gic_data->saved_spi_enable[j] = readl(base + 0x100 + i * 4 / 32);

	//uartprintf("--gic_irqs = %d\r\n", gic_irqs);
}

void gic_dist_restore(void)
{
	int i, gic_irqs;
	void *base = (void *)GIC_INT_DIST_BASE;
	struct bm_gic_chip_data *gic_data = (struct bm_gic_chip_data *)(AMPPHY_START + AMP_GIC_DATA_OFFSET);

	gic_irqs = gic_data->gic_irqs;
	for (i = 32; i < gic_irqs; i += 16)
		 writel(gic_data->saved_spi_conf[i], base + GIC_INT_REG_ICDICFR + i * 4 / 16);

	for (i = 32; i < gic_irqs; i += 4)
		 writel(gic_data->saved_spi_target[i], base + GIC_INT_REG_ICDIPTR + i * 4 / 4);

	for (i = 32; i < gic_irqs; i += 4)
		 writel(gic_data->saved_spi_prio[i], base + GIC_INT_REG_ICDICPR + i * 4 / 4);

	for (i = 32; i < gic_irqs; i += 32)
		 writel(gic_data->saved_spi_enable[i], base + GIC_INT_REG_ICDISER + i * 4 / 32);
}
#endif

/* 初始化一个条目 */
void  gic_Int_vect_clr (gic_irq_vect_t        *pvect)
{
    pvect->irqFnPtr = (irq_fn_ptr_t)0;
    pvect->parg  = (void *)0;
}

void  gic_Int_vect_set (gic_irq_vect_t *pvect, irq_fn_ptr_t isr_fn, void *parg)
{
    pvect->irqFnPtr = isr_fn;
    pvect->parg  = parg;     
}

void  gic_Int_cb(gic_irq_vect_t  *pvect)
{
   if (pvect->irqFnPtr != (irq_fn_ptr_t)0)       
   		pvect->irqFnPtr(pvect->parg);
}

void  gic_Int_clr (u16       irq)
{
    GIC_INT_REG_ICCEOIR = irq;
}

void  gic_Int_dis (u16       irq)
{   
    u32  reg;  
    
    reg  =  (u32)&GIC_INT_REG_ICDICER;
	reg += ((irq / 32u) * 4u);

    (*(u32 *)reg) = (1u << (irq & 0x1F));
}

void  gic_Int_dis_all (void)
{
    BITCLR32(GIC_INT_REG_ICDDCR, BIT0);
}

void  gic_Int_en (u16       irq)
{
    u32  reg;
    
    reg  =  (u32)&GIC_INT_REG_ICDISER;
	reg += ((irq / 32u) * 4u);

    (*(u32 *)reg) = (1u << (irq & 0x1F));
}

/* 设置irq的目标是cpu1不是cpu0 */
void gic_Int_cfg_target(u32 irq)
{
	u32     reg, temp;

	reg = ((u32)&GIC_INT_REG_ICDIPTR) + irq;		//取得该中断号对应的字节地址
	temp = *(u32 *)reg;
	temp &= ~BIT0;		//清BIT0
	temp |= BIT1;		//开BIT1
	(*(u32 *)reg) = temp;		
}

/*
*  when linux is runing, gic dist is in a content environment, registers which not support atomic bit
*  operation would need lock mechanism to protect.
*
*
*  exclusive version API
*/
void gic_Int_cfg_target_ex(u32 irq)
{
	u32 	reg, temp;

	_raw_spinlock(asp->gic_dist_lock);
	reg = ((u32)&GIC_INT_REG_ICDIPTR) + irq;
	temp = *(u32 *)reg;
	temp &=~ BIT0;
	temp |= BIT1;
	(*(u32 *)reg) = temp;
	_raw_spinunlock(asp->gic_dist_lock);
}



void  gic_Int_init (void)
{
    u32     reg;
    u32     core_msk;
	u8     i;
    u16     irq;
    gic_irq_vect_t  *pvect;
	u32 flags;
	struct bm_gic_chip_data *gic_data = (struct bm_gic_chip_data *)(AMPPHY_START + AMP_GIC_DATA_OFFSET);
	void *base = (void *)GIC_INT_DIST_BASE;	//中断分发器寄存器组基地址
	u32 gic_irqs;
	
    BITCLR32(GIC_INT_REG_ICDDCR, BIT0);    //关闭GIC
	//uartprintf("********####gic_irqs\r\n");
	gic_irqs = readl(base + 4) & 0x1f;		//ICDICTR
	gic_irqs = (gic_irqs + 1) * 32;			//(N+1)*32 = maxnum,支持最大的中断数目256
	//uartprintf("++gic_irqs = %d\r\n", gic_irqs);
	if (gic_irqs > 1020)
		gic_irqs = 1020;
	gic_data->gic_irqs = gic_irqs;		//gic支持的最大中断数，最大中断号是gic_irqs - 1


	/* 可以单独控制禁止分发某个中断，这里禁止全部,i 代表组号，从第0组到第N组 */
	for (i = 0u; i < (gic_irqs / 32u); i++) {        /* Disable all the GIC irq sources.                     */
	    reg  = (u32)&GIC_INT_REG_ICDICER;
//		reg += (i * 4u);			
 	    reg += (4u + (i * 4u));			//多加一个4是因为？

        (*(u32 *)reg) = 0xFFFFFFFF;		//该组32个写1，代表全部禁止
	  
 	    reg  = (u32)&GIC_INT_REG_ICDICPR;
 	    reg +=  i * 4u;

        //(*(u32 *)reg) = 0xa0a0a0a0;
		(*(u32 *)reg) = 0xFFFFFFFF;		//清中断
	}

	/*设置中断是level-sensitive 还是 edge-triggered，sgi不能设置,i代表中断号*/
//	for (i = 32; i < gic_irqs ; i += 16)
	for (i = 32; i < (gic_irqs / 16); i += 16)		/* (gic_irqs / 16)? */
		writel(0, (void *)GIC_INT_DIST_BASE + 0xc00 + i * 4 / 16);	//ICDICFR

	
	core_msk = (BIT0 | BIT8 | BIT16 | BIT24); /* bit0~7 for cpu0~cpu8  */
	//core_msk = (BIT1 | BIT9 | BIT17 | BIT25); 

	/* 设置每个中断的目标cpu和优先级 */
    for (i = 0u; i < ((gic_irqs - 32u) / 4u); i++) {
		reg  = (u32)&GIC_INT_REG_ICDIPTR;    //target
 		reg += (((32u / 4u) + i) * 4u);		

        (*(u32 *)reg) = core_msk;	

	  	reg  = (u32)&GIC_INT_REG_ICDIPR;     //priority
 	    reg += (((32u / 4u) + i) * 4u);		

        (*(u32 *)reg) = 0xa0a0a0a0;	
	}

	gic_Int_cfg_target(GIC_DMA0);
	gic_Int_cfg_target(GIC_PFGA0);


	gic_Int_cfg(GIC_PFGA0, 0x80, GIC_INT_POL_EDGE_RISING);
                                                                /* Initialize the vector table. */
    for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
        pvect = &gic_vect_tbl[irq];

        flags = cpu_local_irq_save();
        gic_Int_vect_clr(pvect);                             /* Initialize main vector table entry. */
        cpu_local_irq_restore(flags);
    }
	
    BITCLR32(GIC_INT_REG_ICCPMR, 0xffff);	 
    BITSET32(GIC_INT_REG_ICCPMR, BIT4|BIT5|BIT6|BIT7);    //如果中断的优先级高于该值则中断可发送给cpu  
    BITSET32(GIC_INT_REG_ICCICR, BIT0);    /* Enable CPU interface.  */
	BITSET32(GIC_INT_REG_ICDDCR, BIT0);    //打开GIC
}


/****************************
my fix gic_Int_init
***************************/
void  my_gic_Int_init (void)
{
    u32     reg;
    u32     core_msk;
	u32     i;
    u16     irq;
    gic_irq_vect_t  *pvect;
	u32 flags;
	struct bm_gic_chip_data *gic_data = (struct bm_gic_chip_data *)(AMPPHY_START + AMP_GIC_DATA_OFFSET);
	void *base = (void *)GIC_INT_DIST_BASE;	//中断分发器寄存器组基地址
	u32 gic_irqs,gic_max_irq;

    BITCLR32(GIC_INT_REG_ICDDCR, BIT0);    //关闭GIC
	//uartprintf("********####gic_irqs\r\n");
	gic_irqs = readl(base + 4) & 0x1f;		//ICDICTR
	gic_irqs = (gic_irqs + 1) * 32;			//(N+1)*32 = maxnum,支持最大的中断数目256
	//uartprintf("++gic_irqs = %d\r\n", gic_irqs);
	if (gic_irqs > 1020)
		gic_irqs = 1020;
	gic_data->gic_irqs = gic_irqs;		//gic支持的最大中断数，最大中断号是gic_irqs - 1
	gic_max_irq = gic_irqs - 1;			//gic支持的最大中断号


	// 可以单独控制禁止分发某个中断，这里禁止全部,i 代表组号，从第1组开始到最后一组 
	for (i = 1u; i < (gic_irqs / 32u); i++) {        // Disable all the GIC irq sources.                    
	    reg  = (u32)&GIC_INT_REG_ICDICER;
		reg += i * 4u;			

        (*(u32 *)reg) = 0xFFFFFFFF;		//该组32个写1，代表全部禁止
	  
 	    reg  = (u32)&GIC_INT_REG_ICDICPR;
 	    reg +=  i * 4u;

        //(*(u32 *)reg) = 0xa0a0a0a0;
		(*(u32 *)reg) = 0xFFFFFFFF;		//清中断
	}

	// 设置中断level-sensitive,N-N,sgi和ppi不设置,i代表中断号,一个寄存器16个中断号,组号为i/16
//		for (i = 32; i < gic_irqs; i += 16)
//			writel(0x55555555, (void *)GIC_INT_DIST_BASE + 0xc00 + i * 4 / 16);	  //ICDICFR
//		for (i = 32; i < (gic_irqs / 16); i += 16)		/* (gic_irqs / 16)? */
//			writel(0, (void *)GIC_INT_DIST_BASE + 0xc00 + i * 4 / 16);	//ICDICFR

	
	core_msk = (BIT0 | BIT8 | BIT16 | BIT24); // bit0~7 for cpu0~cpu8  
	//core_msk = (BIT1 | BIT9 | BIT17 | BIT25); 

	// 设置每个中断的目标cpu和优先级,从中断0开始,i代表寄存器组号,每个寄存器4个中断号 
    for (i = 0u; i < ((gic_irqs - 32u) / 4u); i++) {
		reg  = (u32)&GIC_INT_REG_ICDIPTR;    //target
 		reg += (((32u / 4u) + i) * 4u);		

        (*(u32 *)reg) = core_msk;	

	  	reg  = (u32)&GIC_INT_REG_ICDIPR;     //priority
 	    reg += (((32u / 4u) + i) * 4u);		

        (*(u32 *)reg) = 0xa0a0a0a0;	
	}


	gic_Int_cfg_target(GIC_DMA0);			//设置中断GIC_DMA0由cpu1处理
	gic_Int_cfg_target(GIC_PFGA0);			//设置中断GIC_PFGA0由cpu1处理


	gic_Int_cfg(GIC_PFGA0, 0x80, GIC_INT_POL_EDGE_RISING);	//
	
    // Initialize the vector table. 
    for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
        pvect = &gic_vect_tbl[irq];			//一个条目地址，该条目包含该irq对应的函数和参数

        flags = cpu_local_irq_save();		//屏蔽cpu irq，并在之前保存cpsr
        gic_Int_vect_clr(pvect);             // Initialize main vector table entry.
        cpu_local_irq_restore(flags);		//使能cpu irq，并恢复屏蔽之前保存的cpsr
    }
	
    BITCLR32(GIC_INT_REG_ICCPMR, 0xffff);	 //设置本cpu的过滤器
    BITSET32(GIC_INT_REG_ICCPMR, BIT4|BIT5|BIT6|BIT7);    //如果中断的优先级高于该值则中断可发送给cpu  
    BITSET32(GIC_INT_REG_ICCICR, BIT0);    // Enable CPU interface.  
	BITSET32(GIC_INT_REG_ICDDCR, BIT0);    //Enable GIC Distributetor
}


/****************************
cpu0_gic_Int_init
***************************/
void  cpu0_gic_Int_init (void)
{
	u32 	reg;
	u32 	core_msk;
	u32	    i;
	u16 	irq;
	gic_irq_vect_t	*pvect;
	u32 flags;
	struct bm_gic_chip_data *gic_data = (struct bm_gic_chip_data *)(AMPPHY_START + AMP_GIC_DATA_OFFSET);
	void *base = (void *)GIC_INT_DIST_BASE; //中断分发器寄存器组基地址
	u32 gic_irqs,gic_max_irq;

	BITCLR32(GIC_INT_REG_ICDDCR, BIT0);    //关闭GIC Distributetor
	//uartprintf("********####gic_irqs\r\n");
	gic_irqs = readl(base + 4) & 0x1f;		//ICDICTR
	gic_irqs = (gic_irqs + 1) * 32; 		//(N+1)*32 = maxnum,支持最大的中断数目256
	//uartprintf("++gic_irqs = %d\r\n", gic_irqs);
	if (gic_irqs > 1020)
		gic_irqs = 1020;
	gic_data->gic_irqs = gic_irqs;		//gic支持的最大中断数，最大中断号是gic_irqs - 1
	gic_max_irq = gic_irqs - 1; 		//gic支持的最大中断号255


	// 可以单独控制禁止分发某个中断，这里禁止全部,i 代表组号，从第0组开始到最后一组 
	// 一个寄存器设置32个中断
	for (i = 0u; i <= (gic_max_irq / 32u); i++) {		 // Disable all the GIC irq sources.					
		reg  = (u32)&GIC_INT_REG_ICDICER;
		reg += i * 4u;				//

		(*(u32 *)reg) = 0xFFFFFFFF; 	//禁止分发中断到cpu接口
	  
		reg  = (u32)&GIC_INT_REG_ICDICPR;
		reg +=	i * 4u;

		//(*(u32 *)reg) = 0xa0a0a0a0;
		(*(u32 *)reg) = 0xFFFFFFFF; 	//清中断的pending
	}

	
	core_msk = (BIT0 | BIT8 | BIT16 | BIT24); // 该寄存器中的4个中断的目标cpu都是cpu0
	//core_msk = (BIT1 | BIT9 | BIT17 | BIT25); 

	// 设置每个中断的目标cpu和优先级,从中断32开始,i有多少寄存器要设置
	// 一个寄存器设置4个中断
	for (i = 0u; i <= ((gic_max_irq - 32u) / 4u); i++) {
		reg  = (u32)&GIC_INT_REG_ICDIPTR;	 //target
		reg += (((32u / 4u) + i) * 4u); 	

		(*(u32 *)reg) = core_msk;		// 该寄存器中的4个中断的目标cpu都是cpu0

		reg  = (u32)&GIC_INT_REG_ICDIPR;	 //priority
		reg += (((32u / 4u) + i) * 4u); 	

		(*(u32 *)reg) = 0xa0a0a0a0; 	// 该寄存器中的4个中断的权限值都是0xa0
	}


	gic_Int_cfg_target(GIC_DMA0);			//设置中断GIC_DMA0目标cpu是cpu1
	gic_Int_cfg_target(GIC_PFGA0);			//设置中断GIC_PFGA0目标cpu是cpu1


	gic_Int_cfg(GIC_PFGA0, 0x80, GIC_INT_POL_EDGE_RISING);	//设置中断GIC_PFGA0的权限值为0x80，触发方式为GIC_INT_POL_EDGE_RISING
	
	// Initialize the vector table. 
	for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
		pvect = &gic_vect_tbl[irq]; 		//一个条目地址，该条目包含该irq对应的函数和参数

		flags = cpu_local_irq_save();		//屏蔽cpu irq，并在之前保存cpsr
		gic_Int_vect_clr(pvect);			 // Initialize main vector table entry.
		cpu_local_irq_restore(flags);		//使能cpu irq，并恢复屏蔽之前保存的cpsr
	}
	
	BITCLR32(GIC_INT_REG_ICCPMR, 0xff);	 //将寄存器前8位清0
	BITSET32(GIC_INT_REG_ICCPMR, BIT4|BIT5|BIT6|BIT7);	  //设置权限掩码为0xf0,权限比它高，即值比它小cpu接口会接收 
	BITSET32(GIC_INT_REG_ICCICR, BIT0|BIT1);    // 使能 CPU interface. 
	BITCLR32(GIC_INT_REG_ICCICR, BIT3); 
	BITSET32(GIC_INT_REG_ICDDCR, BIT0);    //使能 GIC Distributetor

#if 0

	reg = (u32)&GIC_INT_REG_ICDIPTR;	 //target
	for (i = 0; i < 8; i++) {
		reg +=  i * 4u;
		uartprintf("the %d irq group target %x\n",i,(*(u32 *)reg));
	}
	reg = (u32)&GIC_INT_REG_ICDIPR;	//priority
	for (i = 0; i < 8; i++) {
		reg +=  i * 4u;
		uartprintf("the %d irq group priority %x\n",i,(*(u32 *)reg));
	}		
#endif	

}



/****************************
cpu1_gic_Int_init
***************************/
void  cpu1_gic_Int_init (void)
{
	u32 i;
	u32 reg;
    u16     irq;
    gic_irq_vect_t  *pvect;
	u32 flags;


    //初始化向量表(是一个数组，不是那个向量表)为初始值 
    for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
        pvect = &gic_vect_tbl[irq];			//一个条目地址，该条目包含该irq对应的函数和参数

        flags = cpu_local_irq_save();		//屏蔽cpu irq，并在之前保存cpsr
        gic_Int_vect_clr(pvect);             // Initialize main vector table entry.
        cpu_local_irq_restore(flags);		//使能cpu irq，并恢复屏蔽之前保存的cpsr
    }

    BITCLR32(GIC_INT_REG_ICCPMR, 0xff);	 //设置本cpu的过滤器
    BITSET32(GIC_INT_REG_ICCPMR, BIT4|BIT5|BIT6|BIT7);    //如果中断的优先级高于该值则中断可发送给cpu  
    BITSET32(GIC_INT_REG_ICCICR, BIT0|BIT1);    // Enable CPU interface.	
    BITCLR32(GIC_INT_REG_ICCICR, BIT3); 
	BITSET32(GIC_INT_REG_ICDDCR, BIT0);    //使能 GIC Distributetor

#if 0

	u32 core_msk;

	core_msk = (BIT0 | BIT8 | BIT16 | BIT24 | BIT1 | BIT9 | BIT17 | BIT25); // 该寄存器中的4个中断的目标cpu都是cpu0和cpu1
	

	// 设置每个中断的目标cpu和优先级,从中断0开始到32 
	// 一个寄存器设置4个中断
	for (i = 0u; i < 8; i++){
		reg  = (u32)&GIC_INT_REG_ICDIPTR;	 //target
		reg += (  i * 4u); 	

		(*(u32 *)reg) = core_msk;		// 该寄存器中的4个中断的目标cpu都是cpu0

		reg  = (u32)&GIC_INT_REG_ICDIPR;	 //priority
		reg += ( i  * 4u); 	

		(*(u32 *)reg) = 0xa0a0a0a0; 	// 该寄存器中的4个中断的权限值都是0xa0
	}


	reg = (u32)&GIC_INT_REG_ICDIPTR;	 //target
	for (i = 0; i < 8; i++) {
		reg +=  i * 4u;
		uartprintf("the %d irq group target %x\n",i,(*(u32 *)reg));
	}
	reg = (u32)&GIC_INT_REG_ICDIPR;	//priority
	for (i = 0; i < 8; i++) {
		reg +=  i * 4u;
		uartprintf("the %d irq group priority %x\n",i,(*(u32 *)reg));
	}		
#endif	
	
}

void cpu0_gic_init(void)
{
	int i;


	/*
	 * Deal with the banked PPI and SGI interrupts - disable all
	 * PPI interrupts, ensure all SGI interrupts are enabled.
	 */
	writel(0xffff0000, &GIC_INT_REG_ICDICER);
	writel(0x0000ffff, &GIC_INT_REG_ICDISER);

	/*
	 * Set priority on PPI and SGI interrupts
	 */
	for (i = 0; i < 32; i += 4)
		writel(0xa0a0a0a0, GIC_INT_DIST_BASE + 0x400 + i * 4 / 4);

	writel(0xf0, GIC_CPU_INTF_BASE + 0x04);
	writel(1, GIC_CPU_INTF_BASE + 0x00);
	writel(1, GIC_INT_DIST_BASE + 0x00);


}


void cpu1_gic_init(void)
{
	//gic_Int_init ();
	int i;


	/*
	 * Deal with the banked PPI and SGI interrupts - disable all
	 * PPI interrupts, ensure all SGI interrupts are enabled.
	 */
	writel(0xffff0000, &GIC_INT_REG_ICDICER);
	writel(0x0000ffff, &GIC_INT_REG_ICDISER);

	/*
	 * Set priority on PPI and SGI interrupts
	 */
	for (i = 0; i < 32; i += 4)
		writel(0xa0a0a0a0, GIC_INT_DIST_BASE + 0x400 + i * 4 / 4);

	writel(0xf0, GIC_CPU_INTF_BASE + 0x04);
	writel(1, GIC_CPU_INTF_BASE + 0x00);
	writel(1, GIC_INT_DIST_BASE + 0x00);


}



u32  get_vect_table_addr(void)
{
	
	return (u32)gic_vect_tbl;
}

u32  get_vect_entry_parg(u32 irqno)
{

	return (u32)gic_vect_tbl[irqno].parg;
}





void gic_Int_cfg(u16 irq, u16 prio, u16 pol)
{
    u32  reg;  

    reg  =  (u32)&GIC_INT_REG_ICDIPR;        /* Configure interrupt priority. */
	reg +=  (irq / 4u *4);			//中断号irq所在的ICDIPR寄存器

	*(u32 *) reg &= ~(0xFF<<((irq%4)*8));		//先清零中断号irq对应的字节
	*(u32 *) reg |= prio<<((irq%4)*8);			//再赋值权限prio
	 
    reg  =  (u32)&GIC_INT_REG_ICDICFR;          //配置中断为level-sensitive或edge-trigger   
    reg +=  (irq / 16u);		//中断号irq所在的ICDICFR寄存器
	
	if (pol == GIC_INT_POL_LEVEL_HIGH || pol == GIC_INT_POL_LEVEL_LOW) { 
	    BITCLR32((*(u32 *)reg), (1u << (((irq % 16u) * 2u) + 1u)));	
	} else {
	    BITSET32((*(u32 *)reg), (1u << (((irq % 16u) * 2u) + 1u))); 
	}
}

/*
*  when linux is runing, gic dist is in a content environment, registers which not support atomic bit
*  operation would need lock mechanism to protect.
*
*
*  exclusive version API
*/
void  gic_Int_cfg_ex(u16 irq, u16 prio, u16 pol)
{
    u32  reg;  

	_raw_spinlock(asp->gic_dist_lock);
    reg  =  (u32)&GIC_INT_REG_ICDIPR;        /* Configure interrupt priority. */
	reg +=  (irq / 4u *4);

	*(u32 *) reg &=~(0xFF<<((irq%4)*8));
	*(u32 *) reg |= prio<<((irq%4)*8);
	 
    reg  =  (u32)&GIC_INT_REG_ICDICFR;                   
    reg +=  (irq / 16u);
	
	if (pol == GIC_INT_POL_LEVEL_HIGH || pol == GIC_INT_POL_LEVEL_LOW) { 
	    BITCLR32((*(u32 *)reg), (1u << (((irq % 16u) * 2u) + 1u)));
	} else {
	    BITSET32((*(u32 *)reg), (1u << (((irq % 16u) * 2u) + 1u))); 
	}
	_raw_spinunlock(asp->gic_dist_lock);

}


/* 注册 */
void  gic_Int_vect_reg (u16 irq, irq_fn_ptr_t isr_fn, void *parg)
{
    gic_irq_vect_t  *pvect;
    u32 flags;
	
    pvect = (gic_irq_vect_t *)&gic_vect_tbl[irq];
	
    flags = cpu_local_irq_save();

    gic_Int_vect_set((gic_irq_vect_t *)pvect,
                   (irq_fn_ptr_t)isr_fn,
                   (void *)parg);

    cpu_local_irq_restore(flags);
    
}

void  gic_Int_vect_unreg (u16  irq)
{
    gic_irq_vect_t  *pvect;
    u32 flags;

    pvect = (gic_irq_vect_t  *)&gic_vect_tbl[irq];

    flags = cpu_local_irq_save();
    gic_Int_vect_clr(pvect);
    cpu_local_irq_restore(flags);

}

void except_handler  (u8  ex_mode)
{
	/* 除了irq和fiq都阻塞到这里，irq和fiq直接返回 */
    switch (ex_mode) {
        case CPU_ARM_EXCEPT_RST:
        case CPU_ARM_EXCEPT_UND:
        case CPU_ARM_EXCEPT_SWI:
        case CPU_ARM_EXCEPT_ABORT_DATA:	 
        case CPU_ARM_EXCEPT_ABORT_PREFETCH:
             while (DEF_TRUE) {
                 ;
             }
    }
}

extern u32 *p_pvt;
extern u32 *p_fpga_dt;
extern u32 gFPGA_IRQ_req;
extern u32 gARM_IRQ_ack;

u32  identify_and_clear_source  (void)
{
    u32    irq;
        
    irq = GIC_INT_REG_ICCIAR;
    irq = irq & 0x00001FFF;


	gic_Int_clr(irq);
   	//uartprintf("core1 clear done\r\n");
	return irq;
}

u32 identify_source(void)
{
    u32    irq;
 
    irq = GIC_INT_REG_ICCIAR;	//响应中断，清除pending
    irq = irq & 0x00001FFF;		//获取ACKINTID，即中断号

	return irq;

}


void C_irq_handler(u32 irq_nr)
{
	u32    irq;
	irq = irq_nr & 0x000003FF;
	//uartprintf("enter core1 c_irq_handler,and irq_nr is %d\r\n",irq);
	gic_Int_cb(&gic_vect_tbl[irq]);
	gic_Int_clr(irq_nr);		//清中断
}


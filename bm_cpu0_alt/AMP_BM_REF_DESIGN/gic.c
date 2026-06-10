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


#include "types.h"
#include "regs.h"

#include "io.h"
#include "irq.h"

#include "bmlog.h"
#include "amp_config.h"



extern struct amp_share_param *asp;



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

/* 鍒濆鍖栦竴涓潯鐩� */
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

/* call back */
void  gic_Int_cb(gic_irq_vect_t  *pvect)
{
   if (pvect->irqFnPtr != (irq_fn_ptr_t)0)       
   		pvect->irqFnPtr(pvect->parg);
}

/* 娓呬腑鏂紝澶勭悊瀹屼腑鏂缃� */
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

/* 浣胯兘irq鍙戦�佸埌cpu鎺ュ彛鐨勫紑鍏� */
void  gic_Int_en (u16       irq)
{
    u32  reg;
	u32  val;
    
    reg  =  (u32)&GIC_INT_REG_ICDISER;
	reg +=  ((irq / 32u) * 4u);
   (*(u32 *)reg) = (1u << (irq & 0x1F));  //鍥犱负鍐�0娌℃湁褰卞搷锛宨rq & 0x1F(mod 32闄ゆ硶)
    
}

/* 璁剧疆irq鐨勭洰鏍囨槸cpu1涓嶆槸cpu0 */
void gic_Int_cfg_target(u32 irq)
{
	u32     reg, temp;

	reg = ((u32)&GIC_INT_REG_ICDIPTR) + irq;		//鍙栧緱璇ヤ腑鏂彿瀵瑰簲鐨勫瓧鑺傚湴鍧�
	temp = *(u32 *)reg;
	temp &= ~BIT0;		//娓匓IT0
	temp |= BIT1;		//寮�BIT1
	(*(u32 *)reg) = temp;		
}





void cpu0_gic_init(void)
{
	int i;
	u16 	irq;
	gic_irq_vect_t	*pvect;
	u32 flags;


	/*
	 * Deal with the banked PPI and SGI interrupts - disable all
	 * PPI interrupts, ensure all SGI interrupts are enabled.
	 */
	writel(0xffff0000, &GIC_INT_REG_ICDICER);
	writel(0x0000ffff, &GIC_INT_REG_ICDISER);

	for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
        pvect = &gic_vect_tbl[irq];

        flags = cpu_local_irq_save();
        gic_Int_vect_clr(pvect);                             /* Initialize main vector table entry. */
        cpu_local_irq_restore(flags);
    }

	/*
	 * Set priority on PPI and SGI interrupts
	 */
	for (i = 0; i < 32; i += 4)
		writel(0xa0a0a0a0, GIC_INT_DIST_BASE + 0x400 + i * 4 / 4);

	writel(0xf0, GIC_CPU_INTF_BASE + 0x04);
	BITSET32(GIC_INT_REG_ICCICR, BIT0|BIT1);   	//enable cpu interface 
	BITCLR32(GIC_INT_REG_ICCICR, BIT3);
	BITSET32(GIC_INT_REG_ICDDCR, BIT0);   		//enable gic distubutor 

	BITSET32(GIC_INT_REG_ICCBPR, BIT0|BIT1); //enable preempt
//	BITSET32(GIC_INT_REG_ICCBPR, BIT0|BIT1|BIT2); //disable preempt


}


void cpu1_gic_init(void)
{
	//gic_Int_init ();
	int i;
	u16 	irq;
	gic_irq_vect_t	*pvect;
	u32 flags;


	/*
	 * Deal with the banked PPI and SGI interrupts - disable all
	 * PPI interrupts, ensure all SGI interrupts are enabled.
	 */
	writel(0xffff0000, &GIC_INT_REG_ICDICER);
	writel(0x0000ffff, &GIC_INT_REG_ICDISER);
	
	for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
        pvect = &gic_vect_tbl[irq];

        flags = cpu_local_irq_save();
        gic_Int_vect_clr(pvect);                             /* Initialize main vector table entry. */
        cpu_local_irq_restore(flags);
    }

	/*
	 * Set priority on PPI and SGI interrupts
	 */
	for (i = 0; i < 32; i += 4)
		writel(0xa0a0a0a0, GIC_INT_DIST_BASE + 0x400 + i * 4 / 4);

	writel(0xf0, GIC_CPU_INTF_BASE + 0x04);
    BITSET32(GIC_INT_REG_ICCICR, BIT0|BIT1);    // Enable CPU interface.
    BITCLR32(GIC_INT_REG_ICCICR, BIT3);

}



u32  get_vect_table_addr(void)
{
	
	return (u32)gic_vect_tbl;
}

u32  get_vect_entry_parg(u32 irqno)
{

	return (u32)gic_vect_tbl[irqno].parg;
}


/* 璁剧疆涓柇irq鐨勬潈闄愬�间负prio */
void gic_Int_pri(u16 irq, u16 prio)
{
    u32  reg;

    reg  =  (u32)&GIC_INT_REG_ICDIPR;       
	reg +=  (irq / 4u *4);			

	*(u32 *) reg &= ~(0xFF<<((irq%4)*8));		
	*(u32 *) reg |= prio<<((irq%4)*8);			
	
}



/* 璁剧疆涓柇irq鐨勬潈闄愬�间负prio锛岃Е鍙戞柟寮忎负pol */
void gic_Int_cfg(u16 irq, u16 prio, u16 pol)
{
    u32  reg;  

    reg  =  (u32)&GIC_INT_REG_ICDIPR;        /* Configure interrupt priority. */
	reg +=  (irq / 4u *4);			//涓柇鍙穒rq鎵�鍦ㄧ殑ICDIPR瀵勫瓨鍣�

	*(u32 *) reg &= ~(0xFF<<((irq%4)*8));		//鍏堟竻闆朵腑鏂彿irq瀵瑰簲鐨勫瓧鑺�
	*(u32 *) reg |= prio<<((irq%4)*8);			//鍐嶈祴鍊兼潈闄恜rio
	 
    reg  =  (u32)&GIC_INT_REG_ICDICFR;          //閰嶇疆涓柇涓簂evel-sensitive鎴杄dge-trigger   
    reg +=  (irq / 16u);		//涓柇鍙穒rq鎵�鍦ㄧ殑ICDICFR瀵勫瓨鍣�
	
	if (pol == GIC_INT_POL_LEVEL_HIGH || pol == GIC_INT_POL_LEVEL_LOW) { 
	    BITCLR32((*(u32 *)reg), (1u << (((irq % 16u) * 2u) + 1u)));	
	} else {
	    BITSET32((*(u32 *)reg), (1u << (((irq % 16u) * 2u) + 1u))); 
	}
}




/* 娉ㄥ唽涓柇澶勭悊鍑芥暟锛屽嵆鎶奿sr_fn鍜宲arg濉繘瀵瑰簲irq鐨刧ic_vect_tbl鏉＄洰涓� */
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
	/* 闄や簡irq鍜宖iq閮介樆濉炲埌杩欓噷锛宨rq鍜宖iq鐩存帴杩斿洖 */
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



/*  */
u32  identify_and_clear_source  (void)
{
    u32    irq;

        
    irq = GIC_INT_REG_ICCIAR;	//鍝嶅簲涓柇锛屾竻闄ending
    irq = irq & 0x00001FFF;		//鑾峰彇ACKINTID锛屽嵆涓柇鍙�

	uartprintf("identify %d\r\n",irq);

	gic_Int_clr(irq);		//娓呬腑鏂�
	
	return irq;
}

u32 identify_source(void)
{
    u32    irq;
 
    irq = GIC_INT_REG_ICCIAR;	//鍝嶅簲涓柇锛屾竻闄ending
    irq = irq & 0x00001FFF;		//鑾峰彇ACKINTID锛屽嵆涓柇鍙�

	return irq;

}


void C_irq_handler(u32 irq_nr)
{
	u32    irq;
	irq = irq_nr & 0x000003FF;
	
	gic_Int_cb(&gic_vect_tbl[irq]);	//璋冪敤irq涓柇澶勭悊鍑芥暟
	gic_Int_clr(irq_nr);		//娓呬腑鏂�
}


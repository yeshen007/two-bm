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




void  gic_Int_init (void)
{
    u32     reg;
    u32     core_msk;
	u8     i;
    u16     irq;
    gic_irq_vect_t  *pvect;
	u32 flags;
	struct bm_gic_chip_data *gic_data = (struct bm_gic_chip_data *)(AMPPHY_START + AMP_GIC_DATA_OFFSET);
	void *base = (void *)GIC_INT_DIST_BASE;	
	u32 gic_irqs;
	
    BITCLR32(GIC_INT_REG_ICDDCR, BIT0);    
	//uartprintf("********####gic_irqs\r\n");
	gic_irqs = readl(base + 4) & 0x1f;		
	gic_irqs = (gic_irqs + 1) * 32;			
	//uartprintf("++gic_irqs = %d\r\n", gic_irqs);
	if (gic_irqs > 1020)
		gic_irqs = 1020;
	gic_data->gic_irqs = gic_irqs;		



	for (i = 0u; i < (gic_irqs / 32u); i++) {        /* Disable all the GIC irq sources.                     */
	    reg  = (u32)&GIC_INT_REG_ICDICER;
//		reg += (i * 4u);			
 	    reg += (4u + (i * 4u));			

        (*(u32 *)reg) = 0xFFFFFFFF;		
	  
 	    reg  = (u32)&GIC_INT_REG_ICDICPR;
 	    reg +=  i * 4u;

        //(*(u32 *)reg) = 0xa0a0a0a0;
		(*(u32 *)reg) = 0xFFFFFFFF;		
	}


//	for (i = 32; i < gic_irqs ; i += 16)
	for (i = 32; i < (gic_irqs / 16); i += 16)		/* (gic_irqs / 16)? */
		writel(0, (void *)GIC_INT_DIST_BASE + 0xc00 + i * 4 / 16);	//ICDICFR

	
	core_msk = (BIT0 | BIT8 | BIT16 | BIT24); /* bit0~7 for cpu0~cpu8  */
	//core_msk = (BIT1 | BIT9 | BIT17 | BIT25); 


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
    BITSET32(GIC_INT_REG_ICCPMR, BIT4|BIT5|BIT6|BIT7);     
    BITSET32(GIC_INT_REG_ICCICR, BIT0);    
	BITSET32(GIC_INT_REG_ICDDCR, BIT0);   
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
	void *base = (void *)GIC_INT_DIST_BASE; 
	u32 gic_irqs,gic_max_irq;

	BITCLR32(GIC_INT_REG_ICDDCR, BIT0);   
	//uartprintf("********####gic_irqs\r\n");
	gic_irqs = readl(base + 4) & 0x1f;		
	gic_irqs = (gic_irqs + 1) * 32; 		
	//uartprintf("++gic_irqs = %d\r\n", gic_irqs);
	if (gic_irqs > 1020)
		gic_irqs = 1020;
	gic_data->gic_irqs = gic_irqs;		
	gic_max_irq = gic_irqs - 1; 		


	for (i = 0u; i <= (gic_max_irq / 32u); i++) {		 					
		reg  = (u32)&GIC_INT_REG_ICDICER;
		reg += i * 4u;				//

		(*(u32 *)reg) = 0xFFFFFFFF; 	
	  
		reg  = (u32)&GIC_INT_REG_ICDICPR;
		reg +=	i * 4u;

		//(*(u32 *)reg) = 0xa0a0a0a0;
		(*(u32 *)reg) = 0xFFFFFFFF; 	
	}

	
	core_msk = (BIT0 | BIT8 | BIT16 | BIT24); 
	//core_msk = (BIT1 | BIT9 | BIT17 | BIT25); 


	for (i = 0u; i <= ((gic_max_irq - 32u) / 4u); i++) {
		reg  = (u32)&GIC_INT_REG_ICDIPTR;	
		reg += (((32u / 4u) + i) * 4u); 	

		(*(u32 *)reg) = core_msk;		

		reg  = (u32)&GIC_INT_REG_ICDIPR;	 
		reg += (((32u / 4u) + i) * 4u); 	

		(*(u32 *)reg) = 0xa0a0a0a0; 	
	}


	gic_Int_cfg_target(GIC_DMA0);			
	gic_Int_cfg_target(GIC_PFGA0);			


	gic_Int_cfg(GIC_PFGA0, 0x80, GIC_INT_POL_EDGE_RISING);	
	
	// Initialize the vector table. 
	for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
		pvect = &gic_vect_tbl[irq]; 		

		flags = cpu_local_irq_save();		
		gic_Int_vect_clr(pvect);		
		cpu_local_irq_restore(flags);		
	}
	
	BITCLR32(GIC_INT_REG_ICCPMR, 0xff);	
	BITSET32(GIC_INT_REG_ICCPMR, BIT4|BIT5|BIT6|BIT7);	 
	BITSET32(GIC_INT_REG_ICCICR, BIT0|BIT1);   
	BITCLR32(GIC_INT_REG_ICCICR, BIT3); 
	BITSET32(GIC_INT_REG_ICDDCR, BIT0);    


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



    for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
        pvect = &gic_vect_tbl[irq];		

        flags = cpu_local_irq_save();		
        gic_Int_vect_clr(pvect);           
        cpu_local_irq_restore(flags);	
    }

    BITCLR32(GIC_INT_REG_ICCPMR, 0xff);	
    BITSET32(GIC_INT_REG_ICCPMR, BIT4|BIT5|BIT6|BIT7);    
    BITSET32(GIC_INT_REG_ICCICR, BIT0|BIT1);   
    BITCLR32(GIC_INT_REG_ICCICR, BIT3); 
	BITSET32(GIC_INT_REG_ICDDCR, BIT0);    

	
	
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
	BITSET32(GIC_INT_REG_ICCICR, BIT0|BIT1);   
	BITCLR32(GIC_INT_REG_ICCICR, BIT3); 
	BITSET32(GIC_INT_REG_ICDDCR, BIT0); 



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
	BITSET32(GIC_INT_REG_ICCICR, BIT0|BIT1);   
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





void gic_Int_cfg(u16 irq, u16 prio, u16 pol)
{
    u32  reg;  

    reg  =  (u32)&GIC_INT_REG_ICDIPR;      
	reg +=  (irq / 4u *4);			

	*(u32 *) reg &= ~(0xFF<<((irq%4)*8));		
	*(u32 *) reg |= prio<<((irq%4)*8);			
	 
    reg  =  (u32)&GIC_INT_REG_ICDICFR;         
    reg +=  (irq / 16u);		
	
	if (pol == GIC_INT_POL_LEVEL_HIGH || pol == GIC_INT_POL_LEVEL_LOW) { 
	    BITCLR32((*(u32 *)reg), (1u << (((irq % 16u) * 2u) + 1u)));	
	} else {
	    BITSET32((*(u32 *)reg), (1u << (((irq % 16u) * 2u) + 1u))); 
	}
}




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
 
    irq = GIC_INT_REG_ICCIAR;	
    irq = irq & 0x00001FFF;		

	return irq;

}


void C_irq_handler(u32 irq_nr)
{
	u32    irq;
	irq = irq_nr & 0x000003FF;
	//uartprintf("enter core1 c_irq_handler,and irq_nr is %d\r\n",irq);
	gic_Int_cb(&gic_vect_tbl[irq]);
	gic_Int_clr(irq_nr);		
}


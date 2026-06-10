
#include "vector_handler.h"



static  gic_irq_vect_t  irq_handler_tbl[MAX_IRQ_NR];



/* 中断函数注册 */
void  irq_register (u32 irq, irq_fn_ptr_t isr_fn, void *parg)
{
    gic_irq_vect_t  *pvect;
    u32 flags;
	
    pvect = (gic_irq_vect_t *)&irq_handler_tbl[irq];
	
    flags = cpu_local_irq_save();

    gic_Int_vect_set((gic_irq_vect_t *)pvect,
                   (irq_fn_ptr_t)isr_fn,
                   (void *)parg);

    cpu_local_irq_restore(flags);
    
}





/**/
void reinit_irq_handler_table(void)
{
	u32  irq;
	u32 flags;
	gic_irq_vect_t  *pvect;
	
	for (irq = 0u; irq < MAX_IRQ_NR; irq++) {
        pvect = &irq_handler_tbl[irq];
        flags = cpu_local_irq_save();
        gic_Int_vect_clr(pvect);                            
        cpu_local_irq_restore(flags);
    }


}


void prefetch_handler(void)
{
	uartprintf("has gone into prefetch abort handler\r\n");

	volatile u32 p_reg;
	p_reg = readl(GPIO0_BASE_ADDR + GPIO_DAT_OFFSET);
	p_reg &= ~(0x1<<15);	
	writel(p_reg, GPIO0_BASE_ADDR + GPIO_DAT_OFFSET);	
	
	volatile u32 reg;
	reg = 0x1;
	writel(reg, LWHPS2FPGA + 0x20); 

	while (1) ;
}


void data_handler(void)
{
	uartprintf("has gone into data abort handler\r\n");

/*
	volatile u32 reg;
	reg = readl(GPIO0_BASE_ADDR + GPIO_DAT_OFFSET);
	reg |= (0x1<<18);	
	writel(reg, GPIO0_BASE_ADDR + GPIO_DAT_OFFSET);	
*/
	volatile u32 reg;
	reg = 0x1;
	writel(reg, LWHPS2FPGA + 0x30); 

	while (1) ;
}



void irq_handler(u32 irq_nr)
{
	uartprintf("has gone into irq handler\r\n");
	u32    irq;
	irq = irq_nr & 0x000003FF;
	
	gic_Int_cb(&irq_handler_tbl[irq]);	
	gic_Int_clr(irq_nr);			
}


u32 acknowledge_source(void)
{
	uartprintf("has gone into irq acknowledge\r\n");

    u32    irq;

    irq = (*(volatile u32 *)(0xFFFEC100 + 0x0C));	
    irq = irq & 0x00001FFF;		

	return irq;
}



void irq_cfg_target(u32 irq, u32 cpu)
{
	u32     reg, temp;

	reg = 0xFFFED000 + irq;		
	temp = *(u32 *)reg;
	if (cpu == 0x1) {
		temp &= ~0x1;	
		temp |= 0x2;		
	} else if (cpu == 0x0) {
		temp &= ~0x2;
		temp |= 0x1;
	} 
	
	(*(u32 *)reg) = temp;	

}


void gpioinit(void)
{

	u32 reg;

	reg =  readl((const volatile void *)(GPIO0_BASE_ADDR + GPIO_DIR_OFFSET));		
	reg |= 0x1<<16;
	writel(reg, (void *)(GPIO0_BASE_ADDR + GPIO_DIR_OFFSET));			//gpio16配置为输出
	reg = readl((const volatile void *)(GPIO0_BASE_ADDR + GPIO_DAT_OFFSET));
	reg &= ~(0x1<<16);	
	writel(reg, (void *)(GPIO0_BASE_ADDR + GPIO_DAT_OFFSET));			//gpio16输出低电平

	reg =  readl((const volatile void *)(GPIO0_BASE_ADDR + GPIO_DIR_OFFSET));		
	reg |= 0x1<<18;
	writel(reg, (void *)(GPIO0_BASE_ADDR + GPIO_DIR_OFFSET));			//gpio18配置为输出
	reg = readl((const volatile void *)(GPIO0_BASE_ADDR + GPIO_DAT_OFFSET));
	reg &= ~(0x1<<18);	
	writel(reg, (void *)(GPIO0_BASE_ADDR + GPIO_DAT_OFFSET));			//gpio18输出低电平
}



u32 raise_data_abort_test(void)
{
	u32 ret;
	u32 *addr = 0x21000000;

	writel(0xbad, addr);

	return 0;

}


u32 raise_prefetch_abort_test(void)
{
	u32 ret;

	__asm volatile(
		"ldr pc, =0xfff00000\n"
		"mov %0, #0x0"
		: "=r" (ret) : : "memory", "cc");

	return ret;
}





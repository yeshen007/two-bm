#include <types.h>
#include <irq.h>
#include <io.h>
#include <bm.h>




#define GPIO0_BASE_ADDR 0xff708000
#define GPIO_DAT_OFFSET		0x0
#define GPIO_DIR_OFFSET		0x4

#define LWHPS2FPGA 		0xFF400000




void reinit_vector(void);
void reinit_irq_handler_table(void);
void prefetch_handler(void);
void data_handler(void);
void irq_handler(u32 irq_nr);
u32 identify_source(void);
void irq_register(u32 irq, irq_fn_ptr_t isr_fn, void *parg); 
void irq_cfg_target(u32 irq, u32 cpu);
void gpioinit(void);
u32 raise_prefetch_abort_test(void);
u32 raise_data_abort_test(void);







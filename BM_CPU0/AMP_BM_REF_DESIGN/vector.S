.global  start_redirect
.global  _ExceptUndefInstrHndlr
.global  _ExceptSwiHndlr
.global  _ExceptPrefetchAbortHndlr
.global  _ExceptDataAbortHndlr
.global  _ExceptIrqHndlr
.global  _ExceptFiqHndlr

.global  reinit_vector

.extern prefetch_handler
.extern data_handler
.extern irq_handler
.extern acknowledge_source

.align 5
start_redirect:
    b		reset
    ldr     pc, Undefined_Addr
    ldr     pc, SVC_Addr	
    ldr     pc, Prefetch_Addr
    ldr     pc, Abort_Addr
    nop     @ Reserved for secure montor calls
    ldr     pc, IRQ_Addr
    ldr     pc, FIQ_Addr


Undefined_Addr:	 .word     _ExceptUndefInstrHndlr
SVC_Addr:        .word     _ExceptSwiHndlr
Prefetch_Addr:   .word     _ExceptPrefetchAbortHndlr
Abort_Addr:      .word     _ExceptDataAbortHndlr
IRQ_Addr:        .word     _ExceptIrqHndlr
FIQ_Addr:        .word     _ExceptFiqHndlr


@@ the 3 situations do not need to be handled.
@@
reset:
	b .

_ExceptSwiHndlr:
	b .

_ExceptFiqHndlr:
	b .

_ExceptUndefInstrHndlr:
	b .



@@ the next 4 situations need to be handled.
@@
_ExceptPrefetchAbortHndlr:
	@@ save  
	sub     lr, lr, #4			@ adjust lr_prefetch to return 
	srsdb   sp!, #0x13			@ store reture state to svc stack
	cps 	#0x13				@ switch to svc mode to handle exception
	push 	{r0-r3, r12}		@ caller saved registers
	@@ need to send a interrupt 
	bl 		prefetch_handler	@ bl somewhere to handle exception  
	@@ restore,but actually will not return here
	pop 	{r0-r3, r12}		@ caller saved registers
	rfeia	sp!					@ Return from Exception from svc stack 

_ExceptDataAbortHndlr:
	@@ save
	sub     lr, lr, #8			@ adjust lr_data to return 
	srsdb   sp!, #0x13			@ store reture state to svc stack
	cps 	#0x13				@ switch to svc mode to handle exception
	push 	{r0-r3, r12}		@ caller saved registers	
	@@ need to send a interrupt
	bl 		data_handler		@ bl somewhere to handle exception 
	@@ restore,but actually will not return here
	pop 	{r0-r3, r12}		@ caller saved registers
	rfeia	sp!					@ Return from Exception from svc stack 
	
_ExceptIrqHndlr:
	@@ save
	sub     lr, lr, #4			@ adjust lr_irq to return 
	srsdb   sp!, #0x13			@ store reture state to svc stack
	cps 	#0x13				@ switch to svc mode to handle exception
	push 	{r0-r3, r12}		@ caller saved registers
	@@ identify source, handle irq, clear source
	bl 		acknowledge_source
	cpsie	i
	bl	  	irq_handler			@ bl somewhere to handle exception
	cpsid	i
	@@ restore 
	pop 	{r0-r3, r12}		@ caller saved registers
	rfeia	sp!					@ Return from Exception from svc stack 




@@ it is for the c caller to call
@@ to redirect the  vector table.
@@ need to be call after mmu enable.
reinit_vector:
	@@ save
	push 	{r4-r11, lr}		@ callee saved registers
	@@ map the vector table to 0x00000000, for after relocation 
	mrc		p15, 0, r0, c1, c0, 0
	bic		r0, #(0x1<<13)
	mcr		p15, 0, r0, c1, c0, 0
	@@ remap the vector table to start_redirect
	ldr		r0, =start_redirect
	mcr		p15, 0, r0, c12, c0, 0
	isb
	@@ restore
	pop		{r4-r11, pc}		@ 


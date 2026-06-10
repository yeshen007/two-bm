/******************************************************************************
 *
 * Copyright 2013 Altera Corporation. All Rights Reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice,
 * this list of conditions and the following disclaimer in the documentation
 * and/or other materials provided with the distribution.
 *
 * 3. The name of the author may not be used to endorse or promote products
 * derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER "AS IS" AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE, ARE DISCLAIMED. IN NO
 * EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT
 * OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING
 * IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY
 * OF SUCH DAMAGE.
 *
 ******************************************************************************/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "alt_16550_buffer.h"
#include "alt_16550_uart.h"
//#include "alt_interrupt.h"
#include "alt_address_space.h"
//  2018/03/05
#include "alt_bridge_manager.h"
#include "alt_clock_manager.h"
#include "alt_fpga_manager.h"

//#include "alt_dma.h"
#include "alt_timers.h"
#include "hwlib.h"
#include "socal.h"
#include "hps.h"
#include "alt_fpgamgr.h"
//#include "alt_cache.h"
//#include "alt_pt.h"


// FPGA mSGDMA
//#include "sgdma_dispatcher.h"
//#include "descriptor_regs.h"
//#include "csr_regs.h"



ALT_STATUS_CODE test_bridge_setup(ALT_BRIDGE_t bridge);

ALT_STATUS_CODE test_fpga_setup(void);


ALT_STATUS_CODE socfpga_16550_start(ALT_16550_HANDLE_t * handle,
                                    ALT_16550_DEVICE_t device,
                                    void * location, alt_freq_t frequency,
                                    const char * name,
                                    ALT_16550_BUFFER_t * buffer, ALT_INT_INTERRUPT_t int_id, uint32_t int_target);

//
// Disables and uninitializes the 16550 UART.
//
void socfpga_16550_stop(ALT_16550_HANDLE_t * handle,
                        const char * name,
                        ALT_16550_BUFFER_t * buffer, ALT_INT_INTERRUPT_t int_id);



#if 0


// HPS 16550 UART
extern ALT_16550_BUFFER_t buffer;
// HPS DMAC330 DMA
extern ALT_DMA_CHANNEL_t dma_channel;

// There are 5 DMAs in this reference design with the following 3 types
// 1. One HPS DMA330 DMA
// 2. Two FPGA mSGDMA for F2H bridge (read and write)
// 3. Two FPGA mSGDMA for F2S bridge (read and write)
typedef enum { HPS_DMA, FPGA_MSGDMA_F2H, FPGA_MSGDMA_F2S } DMA_TYPE;

// TODO: Missing SMP CP15 setup in HWLIB
extern void init_smp(void);
extern void init_neno(void);

// TODO: Missing SCU functions in HWLIB
#define  SOCFPGA5XS1_BSP_SCU_BASE						(unsigned int)(0xFFFEC000)
#define  SOCFPGA5XS1_BSP_SCU_CTLR						(*(volatile unsigned int *)(SOCFPGA5XS1_BSP_SCU_BASE + 0x0))
#define  SOCFPGA5XS1_BSP_SCU_INV_WAY       				(*(volatile unsigned int *)(SOCFPGA5XS1_BSP_SCU_BASE + 0xC))

/* Number of iterations to run each Bridge test */
#define NUM_ITER 10000

// Data size to be transfered through the bridges
#define SRC_DATA_SIZE						(0x8000)

// HPS address view
#define HPS_BUF1IN_OCRAM							0xFFFF0000
#define HPS_BUF1IN_SDRAM							0x10000000

// HPS DMA view
#define HDMA_HPS_BUF1IN_OCRAM							HPS_BUF1IN_OCRAM
#define HDMA_HPS_BUF1IN_SDRAM							HPS_BUF1IN_SDRAM
#define HDMA_FPGA_BUF1IN								0xC0010000

// FPGA mSGDMA address view
#define FDMA_FPGA_BUF1IN								0x0
#define FDMA_HPS_BUF1IN_OCRAM						HPS_BUF1IN_OCRAM
#define FDMA_HPS_BUF1IN_SDRAM						HPS_BUF1IN_SDRAM
#define FDMA_HPS_BUF1IN_SDRAM_ACP					(FDMA_HPS_BUF1IN_SDRAM + 0x80000000)

#define F2H_MODULAR_SGDMA_DISPATCHER_CSR_BASE				0xFF200840
#define F2H_MODULAR_SGDMA_DISPATCHER_DESCRIPTOR_SLAVE_BASE	0xFF200860
#define H2F_MODULAR_SGDMA_DISPATCHER_CSR_BASE				0xFF200880
#define H2F_MODULAR_SGDMA_DISPATCHER_DESCRIPTOR_SLAVE_BASE	0xFF2008A0
#define F2S_MODULAR_SGDMA_DISPATCHER_CSR_BASE				0xFF200900
#define F2S_MODULAR_SGDMA_DISPATCHER_DESCRIPTOR_SLAVE_BASE	0xFF200920
#define S2F_MODULAR_SGDMA_DISPATCHER_CSR_BASE				0xFF200940
#define S2F_MODULAR_SGDMA_DISPATCHER_DESCRIPTOR_SLAVE_BASE	0xFF200960






////////////////////////////////////////////
// A simple printf implementation
////////////////////////////////////////////
int alt_printf(const char * const format, ...);

////////////////////////////////////////////
// A simple usleep implementation
////////////////////////////////////////////
ALT_STATUS_CODE alt_usleep(unsigned int us);


#if 1
// Initializes and enables the interrupt controller.
ALT_STATUS_CODE socfpga_int_start(void);
void socfpga_int_stop(void);

#endif
//
// Initializes and enables the 16550 UART. It uses the following
// settings:
//  - 8-N-1
//  - 115200 baud
//
// Also initializes the UART buffer.
//
ALT_STATUS_CODE socfpga_16550_start(ALT_16550_HANDLE_t * handle,
                                    ALT_16550_DEVICE_t device,
                                    void * location, alt_freq_t frequency,
                                    const char * name,
                                    ALT_16550_BUFFER_t * buffer, ALT_INT_INTERRUPT_t int_id, uint32_t int_target);

//
// Disables and uninitializes the 16550 UART.
//
void socfpga_16550_stop(ALT_16550_HANDLE_t * handle,
                        const char * name,
                        ALT_16550_BUFFER_t * buffer, ALT_INT_INTERRUPT_t int_id);

////////////////////////
// HPS DMA Utilities
////////////////////////
void print_channel_state(ALT_DMA_CHANNEL_STATE_t state);

ALT_STATUS_CODE test_dma_setup(ALT_DMA_CHANNEL_t * allocated);
void test_dma_cleanup(ALT_DMA_CHANNEL_t channel);

/////////////////////////
// Verify the FPGA Setup
/////////////////////////
ALT_STATUS_CODE test_fpga_setup(ALT_DMA_CHANNEL_t dma_channel);
void test_fpga_cleanup(void);

/////////////////////////
// FPGA Bridge setup
/////////////////////////
ALT_STATUS_CODE test_bridge_setup(ALT_BRIDGE_t bridge);

void test_bridge_cleanup(ALT_BRIDGE_t bridge);

// TODO: Use HWLIB timer code
///////////////////////////////////////////////////////////////////
// Enable the HPS L4 Timer with Free-running and no interrupt modes
///////////////////////////////////////////////////////////////////
ALT_STATUS_CODE start_timer();

///////////////////////////////////////////////////////////////////
// Get the current time snapshot
///////////////////////////////////////////////////////////////////
unsigned get_timer();

///////////////////////////////////////////////////////////////////////////////////////////
// Transfer a chunk of data of size <len> from <src> to <dst>
// using the mSGDMA with CSR base address <csr_base> and Descriptor base address <desc_base>
///////////////////////////////////////////////////////////////////////////////////////////
int msgdma_transfer(unsigned int csr_base, unsigned int desc_base, unsigned int src, unsigned int dst, unsigned int len);

ALT_STATUS_CODE alt_dma_channel_wait_for_state(ALT_DMA_CHANNEL_t channel, ALT_DMA_CHANNEL_STATE_t state);


#endif


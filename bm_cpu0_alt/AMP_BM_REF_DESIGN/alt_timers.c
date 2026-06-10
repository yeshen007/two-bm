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
* 3. Neither the name of the copyright holder nor the names of its contributors
* may be used to endorse or promote products derived from this software without
* specific prior written permission.
*
* THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
* AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
* IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
* ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
* LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
* CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
* SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
* INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
* CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
* ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
* POSSIBILITY OF SUCH DAMAGE.
*
******************************************************************************/

/*
 * $Id: //acds/rel/18.0std/embedded/ip/hps/altera_hps/hwlib/src/hwmgr/alt_timers.c#1 $
 */

/******************************************************************************
*
* The SoC FPGA has nine general purpose timers. Seven timers are available
* to each CPU.
*
* There are four types of timers available:
* - Four general-purpose countdown timers available to CPU0, CPU1, or the FPGA
* - Each CPU has a private GP countdown timer available only to itself
* - Each CPU has a watchdog timer that can work in GP timer countdown mode
* - One continuous-countup global timer with compare capabilities available to
*   both CPUs and to the FPGA
*
* Each type has a somewhat different HW interface. This API presents the same
* external interface for each.
*
******************************************************************************/


#include    <stdint.h>
#include    <stdbool.h>
#include    "hps.h"
#include    "socal.h"
//#include    "alt_tmr.h"
#include    "alt_rstmgr.h"
#include    "hwlib.h"
#include    "alt_mpu_registers.h"
//#include    "alt_timers.h"
#include    "alt_clock_manager.h"                    /* for getting clock bus frequency */
//#include    "alt_watchdog.h"
//#include    "alt_globaltmr.h"




/****************************************************************************************/
/* alt_gpt_all_tmr_uninit() uninitializes the general-purpose timer modules             */
/****************************************************************************************/

ALT_STATUS_CODE alt_gpt_all_tmr_uninit(void)
{
        /* put the L4 general-purpose timer modules into system manager reset */
    alt_setbits_word(ALT_RSTMGR_PERMODRST_ADDR,
            ALT_RSTMGR_PERMODRST_OSC1TMR0_SET_MSK | ALT_RSTMGR_PERMODRST_OSC1TMR1_SET_MSK
            | ALT_RSTMGR_PERMODRST_SPTMR0_SET_MSK | ALT_RSTMGR_PERMODRST_SPTMR1_SET_MSK);

        /* put the local ARM private timer into reset manually */
    alt_clrbits_word(ALT_CPU_PRIVATE_TMR_BASE + ALT_CPU_PRIV_TMR_CTRL_REG_OFFSET,
            ALT_CPU_PRIV_TMR_ENABLE | ALT_CPU_PRIV_TMR_INT_EN);
        /* reset load and counter registers */
    alt_write_word(ALT_CPU_PRIVATE_TMR_BASE + ALT_CPU_PRIV_TMR_LOAD_REG_OFFSET, 0);
        /* clear any pending interrupts */
    alt_write_word(ALT_CPU_PRIVATE_TMR_BASE + ALT_CPU_PRIV_TMR_INT_STATUS_REG_OFFSET, ALT_CPU_PRIV_TMR_INT_STATUS);
        /* now write zeros to the control register significant bitfields */
    alt_clrbits_word(ALT_CPU_PRIVATE_TMR_BASE + ALT_CPU_PRIV_TMR_CTRL_REG_OFFSET,
            (ALT_CPU_PRIV_TMR_ENABLE | ALT_CPU_PRIV_TMR_AUTO_RELOAD | ALT_CPU_PRIV_TMR_INT_EN
            | ALT_CPU_PRIV_TMR_PS_MASK));

    return ALT_E_SUCCESS;
}


/****************************************************************************************/
/* alt_gpt_all_tmr_init() initializes the general-purpose timer modules                 */
/****************************************************************************************/

ALT_STATUS_CODE alt_gpt_all_tmr_init(void)
{
        /* put general-purpose timer modules into system manager reset if not already there */
    alt_gpt_all_tmr_uninit();
        /* release general-purpose timer modules from system reset (w/ two-instruction delay) */
    alt_clrbits_word(ALT_RSTMGR_PERMODRST_ADDR,
            ALT_RSTMGR_PERMODRST_OSC1TMR0_SET_MSK | ALT_RSTMGR_PERMODRST_OSC1TMR1_SET_MSK
            | ALT_RSTMGR_PERMODRST_SPTMR0_SET_MSK | ALT_RSTMGR_PERMODRST_SPTMR1_SET_MSK);

        /* nothing to do for the local ARM private timer */
    return ALT_E_SUCCESS;
}




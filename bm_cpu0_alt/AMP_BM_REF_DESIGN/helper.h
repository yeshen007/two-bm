#ifndef HLEPER_H__
#define HLEPER_H__

#include "types.h"

void neon_addd(u32 *opd1, u32 *opd2, u32 *result, s32 size);
void neon_subd(u32 *opd1, u32 *opd2, u32 *result, s32 size);
void neon_addq(u32 *opd1, u32 *opd2, u32 *result, s32 size);
void neon_subq(u32 *opd1, u32 *opd2, u32 *result, s32 size);

void normal_addl(u32 *opd1, u32 *opd2, u32 *result, s32 size);
void normal_subl(u32 *opd1, u32 *opd2, u32 *result, s32 size);
void normal_float_mul(float *opd1, float *opd2, float *result, s32 size);
void normal_float_div(float *opd1, float *opd2, float *result, s32 size);

void vfp_float_mul(float *opd1, float *opd2, float *result, s32 size);
void vfp_float_div(float *opd1, float *opd2, float *result, s32 size);

s32 normal_mul_verify(float *opd1, float *opd2, float *result, s32 size);
s32 normal_div_verify(float *opd1, float *opd2, float *result, s32 size);

s32 vfp_mul_verify(float *opd1, float *opd2, float *result, s32 size);
s32 vfp_div_verify(float *opd1, float *opd2, float *result, s32 size);


/* no verify operations */
void neon_addd_noverify(u32 opd1, u32 opd2, u32 loop); 
void neon_subd_noverify(u32 opd1, u32 opd2, u32 loop);
void neon_addq_noverify(u32 opd1, u32 opd2, u32 loop); 
void neon_subq_noverify(u32 opd1, u32 opd2, u32 loop);

void vfp_mul_noverify(float opd1, float opd2, u32 loop);
void vfp_div_noverify(float opd1, float opd2, u32 loop); 



/* mutex and semaphore */

void set_mutex_semaphore_flag(void);		//仅0核条用


/* 获得锁的地址，第一个调用它的线程获得的锁为1，即可用，后续的调用init_mutex只是单纯返回锁的地址，总是成功 */
void *init_mutex(void);		

/*
 * 获得信号量地址，第一个调用它的线程获得的信号量为init_value，后续的调用init_semaphore只是单纯返回信号量的地址
 * 如果传入的init_value为0且是第一次调用则失败返回NULL，因为这是一个无效的初始化信号量，其他时候都会成功
 */
void *init_semaphore(s32 init_value);

void lock_mutex(void *mutex);
void unlock_mutex(void *mutex);
void sem_dec(void *semaphore);
void sem_inc(void *semaphore);

s32 lock_mutex_noblock(void *mutex);
void unlock_mutex_noblock(void *mutex);
s32 sem_dec_noblock(void *semaphore);
void sem_inc_noblock(void *semaphore);



typedef int GREE_STATUS_CODE;


#define GREE_CAST(type, ptr)  					((type) (ptr))  /* 将ptr强制转换成type类型 */
#define gree_read_word(src)    					(*GREE_CAST(volatile u32*, (src)))		/* 读取src地址处的一个u32数据 */
#define gree_write_word(dest, src)      	 	(*GREE_CAST(volatile u32 *, (dest)) = (src))	/* 将src处的一个u32的数据写到dest处 */
#define gree_setbits_word(dest, bits)       	 (gree_write_word(dest, gree_read_word(dest) | (bits)))		/* 打开dest处的u32的数据的bits对应的位 */


#define GREE_E_SUCCESS         0
#define GREE_E_BAD_ARG         (-9)
#define GREE_E_TMO             (-12)

#define GREE_CACHE_L2_PURGE_ALL_TIMEOUT        65536
#define GREE_CACHE_L2_INVALIDATE_ALL_TIMEOUT   4096


#define GREE_HPS_ADDR          0x0
#define GREE_MPUL2_OFST        0xfffef000
#define GREE_MPUL2_ADDR        GREE_CAST(void *, (GREE_CAST(char *, GREE_HPS_ADDR) + GREE_MPUL2_OFST))

enum GREE_CACHE_L2_INTERRUPT_e {
	/*! Decode error received on the master ports from L3. */
	GREE_CACHE_L2_INTERRUPT_DECERR = 1 << 8,

	/*! Slave error received on the master ports from L3.  */
	GREE_CACHE_L2_INTERRUPT_SLVERR = 1 << 7,

	/*! Error on the L2 data RAM read.					   */
	GREE_CACHE_L2_INTERRUPT_ERRRD  = 1 << 6,

	/*! Error on the L2 tag RAM read.					   */
	GREE_CACHE_L2_INTERRUPT_ERRRT  = 1 << 5,

	/*! Error on the L2 data RAM write. 				   */
	GREE_CACHE_L2_INTERRUPT_ERRWD  = 1 << 4,

	/*! Error on the L2 tag RAM write.					   */
	GREE_CACHE_L2_INTERRUPT_ERRWT  = 1 << 3,

	/*! Parity error on the L2 data RAM read.			   */
	GREE_CACHE_L2_INTERRUPT_PARRD  = 1 << 2,

	/*! Parity error on the L2 tag RAM read.			   */
	GREE_CACHE_L2_INTERRUPT_PARRT  = 1 << 1,

	/*! Event counter overflow or increment.			   */
	GREE_CACHE_L2_INTERRUPT_ECNTR  = 1 << 0
};
	
typedef enum GREE_CACHE_L2_INTERRUPT_e GREE_CACHE_L2_INTERRUPT_t;



#define GREE_MPUL2_CACHE_ID_OFST             0x000
#define GREE_MPUL2_CACHE_TYPE_OFST           0x004
#define GREE_MPUL2_CONTROL_OFST              0x100
#define GREE_MPUL2_AUX_CONTROL_OFST          0x104
#define GREE_MPUL2_TAG_RAM_CONTROL_OFST      0x108
#define GREE_MPUL2_DATA_RAM_CONTROL_OFST     0x10c
#define GREE_MPUL2_EV_COUNTER_CTRL_OFST      0x200
#define GREE_MPUL2_EV_COUNTER1_CFG_OFST      0x204
#define GREE_MPUL2_EV_COUNTER0_CFG_OFST      0x208
#define GREE_MPUL2_EV_COUNTER1_OFST          0x20c
#define GREE_MPUL2_EV_COUNTER0_OFST          0x210
#define GREE_MPUL2_INT_MASK_OFST             0x214
#define GREE_MPUL2_INT_MASK_STATUS_OFST      0x218
#define GREE_MPUL2_INT_RAW_STATUS_OFST       0x21c
#define GREE_MPUL2_INT_CLEAR_OFST            0x220
#define GREE_MPUL2_CACHE_SYNC_OFST           0x730
#define GREE_MPUL2_INV_PA_OFST               0x770
#define GREE_MPUL2_INV_WAY_OFST              0x77c
#define GREE_MPUL2_CLEAN_PA_OFST             0x7b0
#define GREE_MPUL2_CLEAN_INDEX_OFST          0x7b8
#define GREE_MPUL2_CLEAN_WAY_OFST            0x7bc
#define GREE_MPUL2_CLEAN_INV_PA_OFST         0x7f0
#define GREE_MPUL2_CLEAN_INV_INDEX_OFST      0x7f8
#define GREE_MPUL2_CLEAN_INV_WAY_OFST        0x7fc
#define GREE_MPUL2_D_LOCKDOWN0_OFST          0x900
#define GREE_MPUL2_I_LOCKDOWN0_OFST          0x904
#define GREE_MPUL2_D_LOCKDOWN1_OFST          0x908
#define GREE_MPUL2_I_LOCKDOWN1_OFST          0x90c
#define GREE_MPUL2_D_LOCKDOWN2_OFST          0x910
#define GREE_MPUL2_I_LOCKDOWN2_OFST          0x914
#define GREE_MPUL2_D_LOCKDOWN3_OFST          0x918
#define GREE_MPUL2_I_LOCKDOWN3_OFST          0x91c
#define GREE_MPUL2_D_LOCKDOWN4_OFST          0x920
#define GREE_MPUL2_I_LOCKDOWN4_OFST          0x924
#define GREE_MPUL2_D_LOCKDOWN5_OFST          0x928
#define GREE_MPUL2_I_LOCKDOWN5_OFST          0x92c
#define GREE_MPUL2_D_LOCKDOWN6_OFST          0x930
#define GREE_MPUL2_I_LOCKDOWN6_OFST          0x934
#define GREE_MPUL2_D_LOCKDOWN7_OFST          0x938
#define GREE_MPUL2_I_LOCKDOWN7_OFST          0x93c
#define GREE_MPUL2_D_LOCKDOWNx_OFST(x)       (0x900 + ((x) * 0x8))
#define GREE_MPUL2_I_LOCKDOWNx_OFST(x)       (0x904 + ((x) * 0x8))
#define GREE_MPUL2_LOCK_LINE_EN_OFST         0x950
#define GREE_MPUL2_UNLOCK_WAY_OFST           0x954
#define GREE_MPUL2_ADDR_FILTERING_START_OFST 0xc00
#define GREE_MPUL2_ADDR_FILTERING_END_OFST   0xc04
#define GREE_MPUL2_DEBUG_CTRL_OFST           0xf40
#define GREE_MPUL2_PREFETCH_CTRL_OFST        0xf60
#define GREE_MPUL2_POWER_CTRL_OFST           0xf80

#define GREE_MPUL2_CACHE_ID_ADDR             GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CACHE_ID_OFST))
#define GREE_MPUL2_CACHE_TYPE_ADDR           GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CACHE_TYPE_OFST))
#define GREE_MPUL2_CONTROL_ADDR              GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CONTROL_OFST))
#define GREE_MPUL2_AUX_CONTROL_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_AUX_CONTROL_OFST))
#define GREE_MPUL2_TAG_RAM_CONTROL_ADDR      GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_TAG_RAM_CONTROL_OFST))
#define GREE_MPUL2_DATA_RAM_CONTROL_ADDR     GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_DATA_RAM_CONTROL_OFST))
#define GREE_MPUL2_EV_COUNTER_CTRL_ADDR      GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_EV_COUNTER_CTRL_OFST))
#define GREE_MPUL2_EV_COUNTER1_CFG_ADDR      GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_EV_COUNTER1_CFG_OFST))
#define GREE_MPUL2_EV_COUNTER0_CFG_ADDR      GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_EV_COUNTER0_CFG_OFST))
#define GREE_MPUL2_EV_COUNTER1_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_EV_COUNTER1_OFST))
#define GREE_MPUL2_EV_COUNTER0_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_EV_COUNTER0_OFST))
#define GREE_MPUL2_INT_MASK_ADDR             GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_INT_MASK_OFST))
#define GREE_MPUL2_INT_MASK_STATUS_ADDR      GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_INT_MASK_STATUS_OFST))
#define GREE_MPUL2_INT_RAW_STATUS_ADDR       GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_INT_RAW_STATUS_OFST))
#define GREE_MPUL2_INT_CLEAR_ADDR            GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_INT_CLEAR_OFST))
#define GREE_MPUL2_CACHE_SYNC_ADDR           GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CACHE_SYNC_OFST))
#define GREE_MPUL2_INV_PA_ADDR               GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_INV_PA_OFST))
#define GREE_MPUL2_INV_WAY_ADDR              GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_INV_WAY_OFST))
#define GREE_MPUL2_CLEAN_PA_ADDR             GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CLEAN_PA_OFST))
#define GREE_MPUL2_CLEAN_INDEX_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CLEAN_INDEX_OFST))
#define GREE_MPUL2_CLEAN_WAY_ADDR            GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CLEAN_WAY_OFST))
#define GREE_MPUL2_CLEAN_INV_PA_ADDR         GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CLEAN_INV_PA_OFST))
#define GREE_MPUL2_CLEAN_INV_INDEX_ADDR      GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CLEAN_INV_INDEX_OFST))
#define GREE_MPUL2_CLEAN_INV_WAY_ADDR        GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_CLEAN_INV_WAY_OFST))
#define GREE_MPUL2_D_LOCKDOWN0_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWN0_OFST))
#define GREE_MPUL2_I_LOCKDOWN0_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWN0_OFST))
#define GREE_MPUL2_D_LOCKDOWN1_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWN1_OFST))
#define GREE_MPUL2_I_LOCKDOWN1_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWN1_OFST))
#define GREE_MPUL2_D_LOCKDOWN2_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWN2_OFST))
#define GREE_MPUL2_I_LOCKDOWN2_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWN2_OFST))
#define GREE_MPUL2_D_LOCKDOWN3_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWN3_OFST))
#define GREE_MPUL2_I_LOCKDOWN3_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWN3_OFST))
#define GREE_MPUL2_D_LOCKDOWN4_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWN4_OFST))
#define GREE_MPUL2_I_LOCKDOWN4_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWN4_OFST))
#define GREE_MPUL2_D_LOCKDOWN5_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWN5_OFST))
#define GREE_MPUL2_I_LOCKDOWN5_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWN5_OFST))
#define GREE_MPUL2_D_LOCKDOWN6_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWN6_OFST))
#define GREE_MPUL2_I_LOCKDOWN6_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWN6_OFST))
#define GREE_MPUL2_D_LOCKDOWN7_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWN7_OFST))
#define GREE_MPUL2_I_LOCKDOWN7_ADDR          GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWN7_OFST))
#define GREE_MPUL2_D_LOCKDOWNx_ADDR(x)       GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_D_LOCKDOWNx_OFST(x)))
#define GREE_MPUL2_I_LOCKDOWNx_ADDR(x)       GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_I_LOCKDOWNx_OFST(x)))
#define GREE_MPUL2_LOCK_LINE_EN_ADDR         GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_LOCK_LINE_EN_OFST))
#define GREE_MPUL2_UNLOCK_WAY_ADDR           GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_UNLOCK_WAY_OFST))
#define GREE_MPUL2_ADDR_FILTERING_START_ADDR GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_ADDR_FILTERING_START_OFST))
#define GREE_MPUL2_ADDR_FILTERING_END_ADDR   GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_ADDR_FILTERING_END_OFST))
#define GREE_MPUL2_DEBUG_CTRL_ADDR           GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_DEBUG_CTRL_OFST))
#define GREE_MPUL2_PREFETCH_CTRL_ADDR        GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_PREFETCH_CTRL_OFST))
#define GREE_MPUL2_POWER_CTRL_ADDR           GREE_CAST(void *, (GREE_CAST(char *, GREE_MPUL2_ADDR) + GREE_MPUL2_POWER_CTRL_OFST))

#define GREE_MPUL2_CONTROL_EN_SET_MSK (1 << 0)

#define GREE_MPUL2_AUX_CONTROL_PARITY_EN_SET_MSK         (1 << 21)
#define GREE_MPUL2_AUX_CONTROL_WAYSIZE_SET_MSK           (7 << 17)
#define GREE_MPUL2_AUX_CONTROL_ASSOCIATIVITY_SET_MSK     (1 << 16)
#define GREE_MPUL2_AUX_CONTROL_WAYSIZE_VALUE_GET(value)  (((value) >> 17) & 0x7)
#define GREE_MPUL2_AUX_CONTROL_FULLLINEOFZERO_EN_SET_MSK (1 << 0)

#define GREE_MPUL2_TAG_RAM_CONTROL_WRITE_LATENCY_VALUE_GET(value) (((value) >> 8) & 0x7)
#define GREE_MPUL2_TAG_RAM_CONTROL_WRITE_LATENCY_VALUE_SET(value) (((value) & 0x7) << 8)
#define GREE_MPUL2_TAG_RAM_CONTROL_READ_LATENCY_VALUE_GET(value)  (((value) >> 4) & 0x7)
#define GREE_MPUL2_TAG_RAM_CONTROL_READ_LATENCY_VALUE_SET(value)  (((value) & 0x7) << 4)
#define GREE_MPUL2_TAG_RAM_CONTROL_SETUP_LATENCY_VALUE_GET(value) (((value) >> 0) & 0x7)
#define GREE_MPUL2_TAG_RAM_CONTROL_SETUP_LATENCY_VALUE_SET(value) (((value) & 0x7) << 0)

#define GREE_MPUL2_DATA_RAM_CONTROL_WRITE_LATENCY_VALUE_GET(value) (((value) >> 8) & 0x7)
#define GREE_MPUL2_DATA_RAM_CONTROL_WRITE_LATENCY_VALUE_SET(value) (((value) & 0x7) << 8)
#define GREE_MPUL2_DATA_RAM_CONTROL_READ_LATENCY_VALUE_GET(value)  (((value) >> 4) & 0x7)
#define GREE_MPUL2_DATA_RAM_CONTROL_READ_LATENCY_VALUE_SET(value)  (((value) & 0x7) << 4)
#define GREE_MPUL2_DATA_RAM_CONTROL_SETUP_LATENCY_VALUE_GET(value) (((value) >> 0) & 0x7)
#define GREE_MPUL2_DATA_RAM_CONTROL_SETUP_LATENCY_VALUE_SET(value) (((value) & 0x7) << 0)

#define GREE_MPUL2_PREFETCH_CTRL_I_PF_EN_SET_MSK (1 << 29)
#define GREE_MPUL2_PREFETCH_CTRL_D_PF_EN_SET_MSK (1 << 28)

#define GREE_MPUL2_PREFETCH_CTRL_PF_EN_SET_MSK \
										(GREE_MPUL2_PREFETCH_CTRL_I_PF_EN_SET_MSK | GREE_MPUL2_PREFETCH_CTRL_D_PF_EN_SET_MSK)


#define GREE_CACHE_L2_INTERRUPT_ALL (GREE_CACHE_L2_INTERRUPT_DECERR | \
                                    GREE_CACHE_L2_INTERRUPT_SLVERR | \
                                    GREE_CACHE_L2_INTERRUPT_ERRRD |  \
                                    GREE_CACHE_L2_INTERRUPT_ERRRT |  \
                                    GREE_CACHE_L2_INTERRUPT_ERRWD |  \
                                    GREE_CACHE_L2_INTERRUPT_ERRWT |  \
                                    GREE_CACHE_L2_INTERRUPT_PARRD |  \
                                    GREE_CACHE_L2_INTERRUPT_PARRT |  \
                                    GREE_CACHE_L2_INTERRUPT_ECNTR)



static u32 gree_cache_l2_waymask = 0x0000ffff;


/*********************************************************************************/
GREE_STATUS_CODE gree_cache_l2_invalidate_all(void)
{
    int i = 0;

    /* Invalidate by way, all ways.
     / For more information, see L2C-310, section 3.3.10. */

    gree_write_word(GREE_MPUL2_INV_WAY_ADDR, gree_cache_l2_waymask);

    while (gree_read_word(GREE_MPUL2_INV_WAY_ADDR))
    {
        /* Background operation still in progress. */

        if (i == GREE_CACHE_L2_INVALIDATE_ALL_TIMEOUT)
        {
            return GREE_E_TMO;
        }
        ++i;
    }


    return GREE_E_SUCCESS;
}

GREE_STATUS_CODE gree_cache_l2_purge_all(void)
{
    int i = 0;

    /*Clean and invalidate by way, all ways.
    /  For more information, see L2C-310, section 3.3.10. */

    gree_write_word(GREE_MPUL2_CLEAN_INV_WAY_ADDR, gree_cache_l2_waymask);

    while (gree_read_word(GREE_MPUL2_CLEAN_INV_WAY_ADDR))
    {
        /* Background operation still in progress. */

        if (i == GREE_CACHE_L2_PURGE_ALL_TIMEOUT)
        {
            return GREE_E_TMO;
        }
        ++i;
    }


    return GREE_E_SUCCESS;
}

bool gree_cache_l2_is_enabled(void)
{
    u32 ctrl = gree_read_word(GREE_MPUL2_CONTROL_ADDR);
    if ((ctrl & GREE_MPUL2_CONTROL_EN_SET_MSK) != 0)
    {
        return true;
    }
    else
    {
        return false;
    }
}

GREE_STATUS_CODE gree_cache_l2_disable(void)
{
    if (gree_cache_l2_is_enabled())
    {
        gree_cache_l2_purge_all();
        gree_write_word(GREE_MPUL2_CONTROL_ADDR, 0);
    }

    return GREE_E_SUCCESS;
}

GREE_STATUS_CODE gree_cache_l2_enable(void)
{
    if (!gree_cache_l2_is_enabled())
    {
        gree_cache_l2_invalidate_all();
        gree_write_word(GREE_MPUL2_CONTROL_ADDR, GREE_MPUL2_CONTROL_EN_SET_MSK);
    }

    return GREE_E_SUCCESS;
}




GREE_STATUS_CODE gree_cache_l2_int_status_clear(u32 interrupt)
{
    /* Validate the interrupt mask */
    if ((interrupt & GREE_CACHE_L2_INTERRUPT_ALL) == 0)
    {
        return GREE_E_BAD_ARG;
    }

    gree_write_word(GREE_MPUL2_INT_CLEAR_ADDR, interrupt);
    return GREE_E_SUCCESS;
}


GREE_STATUS_CODE gree_cache_l2_init(void)
{


    /* Query the cache characteristics */

    u32 auxctrl = gree_read_word(GREE_MPUL2_AUX_CONTROL_ADDR);

    if (auxctrl & GREE_MPUL2_AUX_CONTROL_ASSOCIATIVITY_SET_MSK)
    {
        gree_cache_l2_waymask = 0x0000ffff;		//16-way
    }
    else
    {
        gree_cache_l2_waymask = 0x000000ff;		//8-way
    }

    /* Initialize the L2CC using instructions from L2C-310, section 3.1.1. */

    /* Write global configuration:
     *  - Associativity, way size
     *  - Latencies for RAM accesses
     *  - Allocation policy
     *  - Prefetch and power capability
     * (Not needed as the associated lines are by default set to the instantiation parameters) */

    /* Invalidate by way all cache entries
     * (Not needed as it will be invalidated when L2 is enabled) */

    gree_write_word(GREE_MPUL2_TAG_RAM_CONTROL_ADDR,
                     GREE_MPUL2_TAG_RAM_CONTROL_WRITE_LATENCY_VALUE_SET(0)
                   | GREE_MPUL2_TAG_RAM_CONTROL_READ_LATENCY_VALUE_SET(0)
                   | GREE_MPUL2_TAG_RAM_CONTROL_SETUP_LATENCY_VALUE_SET(0));

    gree_write_word(GREE_MPUL2_DATA_RAM_CONTROL_ADDR,
                     GREE_MPUL2_DATA_RAM_CONTROL_WRITE_LATENCY_VALUE_SET(0)
                   | GREE_MPUL2_DATA_RAM_CONTROL_READ_LATENCY_VALUE_SET(1)
                   | GREE_MPUL2_DATA_RAM_CONTROL_SETUP_LATENCY_VALUE_SET(0));
    
    /* Clear interrupts just in case. */
    gree_cache_l2_int_status_clear(GREE_CACHE_L2_INTERRUPT_ALL);

    return GREE_E_SUCCESS;
}



GREE_STATUS_CODE gree_cache_l2_prefetch_enable(void)
{
    /* Use the Prefetch Control Register instead of Aux Control. This is
     / because the Prefetch Control can be changed while the L2 is enabled.
     / For more information, see L2C-310, section 3.3.14. */

    gree_setbits_word(GREE_MPUL2_PREFETCH_CTRL_ADDR, GREE_MPUL2_PREFETCH_CTRL_PF_EN_SET_MSK);

    return GREE_E_SUCCESS;
}


GREE_STATUS_CODE gree_cache_l2_parity_enable(void)
{
    bool l2_enabled = gree_cache_l2_is_enabled();

    if (l2_enabled)
    {
        gree_cache_l2_disable();
    }

    gree_setbits_word(GREE_MPUL2_AUX_CONTROL_ADDR, GREE_MPUL2_AUX_CONTROL_PARITY_EN_SET_MSK);

    if (l2_enabled)
    {
        gree_cache_l2_enable();
    }

    return GREE_E_SUCCESS;
}



/* 使能整个l2 cache系统 */
GREE_STATUS_CODE gree_cache_system_enable(void)
{

    gree_cache_l2_init();
    gree_cache_l2_prefetch_enable();
    gree_cache_l2_parity_enable();
    gree_cache_l2_enable();

    return GREE_E_SUCCESS;
}


/*********************************************************************************/

#define YESHEN_GPIO_15_17

static volatile int cpu0task_pending = 0;
static volatile int cpu1task_pending = 0;
static unsigned long cpu1start_addr_reg = 0xffd080c4;		
static unsigned long sys_manager_base_addr = 0xffd08000;
static unsigned long rst_manager_base_addr = 0xffd05000;



/* 定时器寄存器组结构体 */
struct yeshen_timer {
	u32	load_val;		//加载计数值
	u32	curr_val;		//读取当前计数值
	u32	ctrl;			//控制寄存器，使能禁止计时器，选择用户模式或自由模式，中断屏蔽
	u32	eoi;			//清除中断
	u32	int_stat;		//中断状态
};

/* OSC1TIMER0 */
static const struct yeshen_timer *yeshen_timer_base = (void *)0xFFD00000;

/* 初始化计时器OSC1TIMER0, 23.Timer ,Timer Programming Model*/
static void yeshen_timer_init(void)
{
    u32 reg;
    
    /* 禁止计时器 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg &= ~(0x1<<0);
    writel(reg, &yeshen_timer_base->ctrl);
    
    /* 选择用户自定义计数模式 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg |= 0x1<<1;
    writel(reg, &yeshen_timer_base->ctrl);
        
    /* 屏蔽计时器中断 */
     reg = readl(&yeshen_timer_base->ctrl);
     reg |= 0x1<<2;
    writel(reg, &yeshen_timer_base->ctrl);
    
    /* 加载计数值 */
	writel(0x77777777, &yeshen_timer_base->load_val);	
    
    /* 使能计时器 */
    reg = readl(&yeshen_timer_base->ctrl);
    reg |= 0x1<<0;
    writel(reg, &yeshen_timer_base->ctrl);    


}


/* 读取计时器的当前计数值 */
static u32 yeshen_read_timer(void)
{
	return readl(&yeshen_timer_base->curr_val);
}


/* 延时msec毫秒 */
static void yeshen_mdelay_nobreak(unsigned int msec)
{
	unsigned int now, last;
	int tmo;
	
	tmo = msec * 25000;	//msec毫秒对应的定时器时钟周期计数
	last = yeshen_read_timer();				//读取当前周期计数值
    
    /* tmo减少到小于或等于0说明延时到了 */
	while (tmo > 0) {
		now = yeshen_read_timer();	//读取当前周期计数值
		if (last >= now)	// 一般情况，计数寄存器没有益出
			tmo -= last - now;
		else				// 计数寄存器益出 
			tmo -= 0x77777777 - now + last;
		last = now;
	}
}

static inline void hang(void)
{
	for (;;) ;
}

void led17_on(void)
{
	
	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg &= ~(0x1<<17);	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

void led17_off(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<17;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

void led17_blink(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg ^= 0x1<<17;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}


void led15_on(void)
{
	
	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg &= ~(0x1<<15);	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

void led15_off(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<15;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

void led15_blink(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg ^= 0x1<<15;	
	writel(reg, HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

void led53_off(void)
{
	
	volatile u32 reg;
	reg = readl(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg &= ~(0x1<<24);	
	writel(reg, HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

void led53_on(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg |= 0x1<<24;	
	writel(reg, HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}

void led53_blink(void)
{

	volatile u32 reg;
	reg = readl(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);
	reg ^= 0x1<<24;	
	writel(reg, HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET);	

}




void delayN(void)
{
	volatile u32 i = 0xFFF000;
	while(i>0) i--;
}

void delayN1(void)
{
	volatile u32 i = 5;
	while(i>0) {
		delayN();
		i--;
	}
}

void delayN2(void)
{
	volatile u32 i = 10;
	while(i>0) {
		delayN();
		i--;
	}
}


void gic_sgi0_handler (void *p_arg)
{
	led17_on();
	//yeshen_mdelay_nobreak(2000);
	//uartprintf("gic sgi0 handler done\r\n");
	cpu0task_pending = 1;
	
}

void gic_sgi1_handler (void *p_arg)
{
	led17_on();
	uartprintf("gic sgi1 handler done\r\n");
	cpu1task_pending = 1;
	
}



void gic_sgi2_handler (void *p_arg)
{
	led17_on();
	uartprintf("gic sgi2 handler done\r\n");
	cpu0task_pending = 1;
	
}

void gic_sgi3_handler (void *p_arg)
{
	led17_on();
	uartprintf("gic sgi3 handler done\r\n");	
	cpu1task_pending = 1;
}







void  gic_sgi0_init (void)
{

	gic_Int_vect_reg((u16)GIC_SGI0,
                     (irq_fn_ptr_t)gic_sgi0_handler,
                     (void *)0);		

    gic_Int_en(GIC_SGI0);		


}

void  gic_sgi1_init (void)
{

	gic_Int_vect_reg((u16)GIC_SGI1,
                     (irq_fn_ptr_t)gic_sgi1_handler,
                     (void *)0);		

    gic_Int_en(GIC_SGI1);		


}



void  gic_sgi2_init (void)
{

	gic_Int_vect_reg((u16)GIC_SGI2,
                     (irq_fn_ptr_t)gic_sgi2_handler,
                     (void *)0x0);		

    gic_Int_en(GIC_SGI2);		


}

void  gic_sgi3_init (void)
{

	gic_Int_vect_reg((u16)GIC_SGI3,
                     (irq_fn_ptr_t)gic_sgi3_handler,
                     (void *)0x0);		

    gic_Int_en(GIC_SGI3);		


}





void InitPeripheral(void)
{
	u32 reg;

#ifdef YESHEN_GPIO53
	reg =  readl((const volatile void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DIR_OFFSET));		
	reg |= 0x1<<24;
	writel(reg, (void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DIR_OFFSET));			//gpio53配置为输出
//	reg = readl((const volatile void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
//	reg |= 0x1<<24;
//	writel(reg, (void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio53输出高电平
	reg = readl((const volatile void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
	reg &= ~(0x1<<24);	
	writel(reg, (void *)(HPS_GPIO1_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio53输出低电平
#endif
	

#ifdef YESHEN_GPIO_15_17
	reg =  readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET));		
	reg |= 0x1<<17;
	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET));			//gpio17配置为输出
	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
	reg |= 0x1<<17;
	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio17输出高电平,灭
//	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
//	reg &= ~(0x1<<17);	
//	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio17输出低电平,亮

	reg =  readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET));		
	reg |= 0x1<<15;
	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DIR_OFFSET));			//gpio15配置为输出
	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
	reg |= 0x1<<15;
	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio15输出高电平,灭
//	reg = readl((const volatile void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));
//	reg &= ~(0x1<<15);	
//	writel(reg, (void *)(HPS_GPIO0_BASE_ADDR + HPS_GPIO_DAT_OFFSET));			//gpio15输出低电平,亮
#endif


}

extern char secondary_trampoline, secondary_trampoline_end;

void boot_bm_on_cpu1(void)
{
	int trampoline_size;

	/* 开桥 */
	writel(0, 0xffd0501c);
	
	/* 映射复位异常向量，将secondary_trampoline和secondary_trampoline_end之间的代码搬运到0x0地址处*/
	trampoline_size = &secondary_trampoline_end - &secondary_trampoline;	//
	memcpy(0, &secondary_trampoline, trampoline_size);

	
	/* 将0x1F000000作为CPU1启动运行的地址 */
	writel(CPU1_START, cpu1start_addr_reg);
//	writel(0x3d000000, cpu1start_addr_reg);
	
	asm __volatile__("dsb");

	/* 将CPU1从复位状态释放,然后cpu1从0x0地址开始执行 */
	writel(0x0, rst_manager_base_addr + 0x10);		

}


void debug_handler(void)
{
	uartprintf("enter core0 dubug handler\r\n");
}

void * byte_memset(void * s, u8 c, u32 count)
{
	u8 *xs = (u8 *)s;

	while (count--)
		*xs++ = c;

	return s;
}

void * word_memset(void * s, u32 c, u32 count)
{

	u32 *xs = (u32 *)s;

	/*
	 *如果地址4字节对齐则每次拷贝4个字节
	 *如果地址不是4字节对齐则打印错误信息，然后返回
	 */
	if ( ((u32)s & (sizeof(*xs) - 1)) != 0) {	
		uartprintf("the addr should be word aliagn\r\n");
		return s;
	} else {
		while (count--)
			*xs++ = c;
		return s;
	}


}


void * float_memset(void * s, float c, u32 count)
{

	float *xs = (u32 *)s;

	/*
	 *如果地址4字节对齐则每次拷贝4个字节
	 *如果地址不是4字节对齐则打印错误信息，然后返回
	 */
	if ( ((u32)s & (sizeof(*xs) - 1)) != 0) {	
		uartprintf("the addr should be word aliagn\r\n");
		return s;
	} else {
		while (count--)
			*xs++ = c;
		return s;
	}

}


s32 raw_memcmp(void* p1, void* p2, s32 word)
{
	int i;
	u32 *pp = (u32 *)p1;
	u32 *ppp = (u32 *)p2;
	for (i = 0; i < word; i++) {
		//uartprintf("i=0x%x, *pp=0x%x, *ppp=0x%x\r\n", i, *pp, *ppp);
		if (*pp != *ppp)
			return -1;
		pp++;
		ppp++;
	}

	return 0;
}


/*  */
s32 normal_mul_verify(float *opd1, float *opd2, float *result, s32 size)
{
	int i;
	float tmp;
	for (i = 0; i < size; i++) {
		tmp = *opd1 * *opd2;
		if (raw_memcmp(&tmp,result,1)) {
			uartprintf("check mul falied! i=%d, tmp=%.5f, *result=%.5f\r\n", i, tmp, *result);
			//uartprintf("i=0x%x, tmp=0x%x, *result=0x%x\r\n", i, tmp, *result);
			return -1;
		}
		opd1++;
		opd2++;
		result++;
	}		

	return 0;
}


s32 normal_div_verify(float *opd1, float *opd2, float *result, s32 size)
{
	int i;
	float tmp;
	for (i = 0; i < size; i++) {
		tmp = *opd1 / *opd2;

		if (raw_memcmp(&tmp,result,1)) {
			uartprintf("check div falied! i=%d, tmp=%.5f, *result=%.5f\r\n", i, tmp, *result);
			//uartprintf("i=0x%x, tmp=0x%x, *result=0x%x\r\n", i, tmp, *result);
			return -1;
		}
		opd1++;
		opd2++;
		result++;
	}	

	return 0;
}

void normal_float_mul(float *opd1, float *opd2, float *result, s32 size)
{
	int i;
	for (i = 0; i < size; i++) {
		*result = *opd1 * *opd2;
		opd1++;
		opd2++;
		result++;
	}
		
}
void normal_float_div(float *opd1, float *opd2, float *result, s32 size)
{
	int i;
	for (i = 0; i < size; i++) {
		*result = *opd1 / *opd2;
		opd1++;
		opd2++;
		result++;
	}

}


/*
float vfp_mul_noverify(float opd1, float opd2, u32 loop)
{
	float op1,op2,r;
	op1 = opd1;
	op2 = opd2;
	r = op1 * op2;
	return r;
}


float vfp_div_noverify(float opd1, float opd2, u32 loop)
{
	float op1,op2,r;
	op1 = opd1;
	op2 = opd2;
	r = op1 / op2;
	return r;
}
*/



void set_mutex_semaphore_flag(void)
{
	u32 *mutex_flag_addr = 0xfffff004;
	u32 *sem_flag_addr = 0xfffff0f4;

	*mutex_flag_addr = 0x1;
	*sem_flag_addr = 0x1;
	
	__asm __volatile__ ("dsb");
}



#if 0

ALT_STATUS_CODE alt_gpio_init(void)
{
    /* put GPIO modules into system manager reset if not already there */
    alt_gpio_uninit();
    /* release GPIO modules from system reset (w/ two-instruction delay) */

    alt_replbits_word(ALT_RSTMGR_PERMODRST_ADDR, ALT_RSTMGR_PERMODRST_GPIO0_SET_MSK |
                      ALT_RSTMGR_PERMODRST_GPIO1_SET_MSK |
                      ALT_RSTMGR_PERMODRST_GPIO2_SET_MSK, 0);

    return ALT_E_SUCCESS;
}

#endif


#endif
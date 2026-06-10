/*
 * servo_position.h
 *
 *  Created on: 2018年9月28日
 *      Author: 350605
 */

#ifndef SERVO_DRIVER_SIX_AXIS_RS485_MODBUS_0930_SERVO_HEADER_SERVO_POSITION_H_
#define SERVO_DRIVER_SIX_AXIS_RS485_MODBUS_0930_SERVO_HEADER_SERVO_POSITION_H_


typedef struct
{
	int32_t PosCntDelt;      // 输入
	int32_t PosCntDeltOld;
	int32_t PulseCntDelt;   //  输出
	int32_t PulseCntDeltOld;
	int32_t PosTempReside;
	int32_t PosTemp;
	int32_t PosTempInt;
	int32_t PosKf;

}POS_LOWPASS;



typedef struct
{
	int32_t mov_avg_buf[2001];      // 输入
	uint16_t mov_avg_index;
	int32_t mov_avg_sum;
	int32_t mov_avg_in;   //  输出
	int32_t mov_avg_tmp;
	int32_t mov_avg_reside;
	uint16_t mov_avg_len;
	int32_t mov_avg_out;
	uint8_t mov_avg_flag;


}POS_MOVAVGFLT;




extern void LowPassFilter (void*  ptMotor_index);
extern void PosAvgFilter (void*  ptMotor_index);
extern void PosAvgClear(void*  ptMotor_index);
extern void LpfClear(void*  ptMotor_index);

#endif /* SERVO_DRIVER_SIX_AXIS_RS485_MODBUS_0930_SERVO_HEADER_SERVO_POSITION_H_ */

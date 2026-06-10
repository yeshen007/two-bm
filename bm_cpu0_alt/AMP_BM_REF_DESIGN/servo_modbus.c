/*
 * servo_modbus.c
 *
 *  Created on: 2018年5月17日
 *      Author: 350605
 */

//#include "alt_16550_buffer.h"
#include "socal/socal.h"
#include "socal/alt_uart.h"
#include "alt_16550_uart.h"
#include "servo_global.h"
#include "servo_modbus.h"
#include<math.h>
#include<string.h>

uint8_t TriggerOverFlag = 1;
//uint16_t ShiftNumber=0;

ALT_16550_HANDLE_t handle;

uint8_t   ResolveFlag;
uint16_t  RxCnt;
uint8_t  AlmStop;

uint16_t ParaMonitorFlag;
//extern ALT_16550_HANDLE_t handle;
extern uint16_t Updata_Addr,Updata_Data;
extern uint32_t  Updata_Flag;

extern uint16_t Fpga_Addr,Fpga_Data;
//uint32_t  UART_UART_RFNE;
//uint32_t  UART_USR_STATUS;

uint8_t RevBuffer[256];
uint8_t TxBuffer[256];
uint16_t TxBytes;

uint8_t SampleChannelVar[6];
uint8_t SampleMode,SamplePeriod,SampleStart,SamplePattern,Channell=0,TriggerPattern,TriggerPos,TriggerStart,WhetherStop;
uint8_t SampleStop;
uint8_t MotorIndex;
uint16_t SampleSize;
int32_t  Threshold;

uint8_t ChannelNum;
uint16_t TxCnt = 0;
uint16_t RestCnt = 0;

int32_t* ptMemChannel[6];
int32_t SampleBuffer[8192];

extern Uint16 PosDistLength;

ALT_STATUS_CODE  uart_chars_avilable(ALT_16550_HANDLE_t * handle)
{

	uint32_t  UART_UART_RFNE;
	uint32_t  UART_USR_STATUS;

	ALT_STATUS_CODE status;
	status = alt_16550_uart_status_get(handle,&UART_USR_STATUS);

	if(status == ALT_E_SUCCESS)
	{
		UART_UART_RFNE = (UART_USR_STATUS & 0x00000008)>>3;
	}

	if(UART_UART_RFNE == 0x1)// data ready
	{
        return  1;
	}
	else
	{
		return  0;
	}


}


void Uart_Monitor(void)
{

	 uint32_t   level;
	 int16_t    status;

	if(uart_chars_avilable(&handle) == 1)
	{
		status = alt_16550_fifo_level_get_rx(&handle,&level);
		if(status == ALT_E_SUCCESS)
		{
			alt_16550_fifo_read(&handle,&RevBuffer[RxCnt],level);
			RxCnt += level;
		}
	}

}


void UartRxMonitor(unsigned char  frame_delay_time)
{
    static unsigned int cntbkp = 0;
    static unsigned int idletmr = 0;
    if (RxCnt > 0)  //接收计数器大于零时，监控总线空闲时间
    {
        if (cntbkp != RxCnt)  //RxCnt 不等于cntbkp时，说明接收到新的数据
        {
            cntbkp = RxCnt;
            idletmr = 0;
        }
        else
        {
            if (idletmr < frame_delay_time)  //接收计数器未改变，即总线空闲时，累积空闲时间(注意是连续空闲时间)
            {
                idletmr += 1;
                if (idletmr >= frame_delay_time)  //空闲时间超过4个字节传输时间即认为一帧命令接收完毕
                {
                	ResolveFlag = 1; //设置命令到达标志
                }
            }
        }
    }
    else
    {
        cntbkp = 0;
    }
}

void modbus_slave_init(void)
{

}
void WaveDisplayHandle(uint8_t* ptRevbuffer)
{

	uint32_t* ptemp = SampleBuffer;//ptemp为指针，指向SampleBuffer的初始位置

	MotorIndex = *(ptRevbuffer + 2);  // 电机节点（确定采集哪个轴）

	uint8_t i;
	for(i=0;i< 6;i++)
	{
		SampleChannelVar[i] = *(ptRevbuffer + (3+i));  // 确定该通道输出哪个变量

	}

    SampleMode = *(ptRevbuffer + 9);  // 采样方式
    SamplePeriod = *(ptRevbuffer + 10);// 采样周期
    SampleSize =  ((uint16_t)*(ptRevbuffer + 11) << 8) +  *(ptRevbuffer + 12); // 采样点数

    SamplePattern = *(ptRevbuffer + 13); //采样机制:自动/触发
    if(SamplePattern == 0x00)   // 自动模式
    {
    	WhetherStop = *(ptRevbuffer + 21);//是否停止位,触发：0x01，停止：0x00
		for(i=0;i< 6;i++)
		{

			if(SampleChannelVar[i] != 0)
			{
				ptMemChannel[i]= ptemp;//六个通道的6个指针
				ptemp += SampleSize;
			}
			else
			{
				ptMemChannel[i]= NULL;
			}

		}

		SampleStart = 1;

    }
    else if(SamplePattern == 0x01)  //触发模式
    {
    	Channell = *(ptRevbuffer + 14); //触发通道，0x01—0x06

    	Threshold = ((int32_t)*(ptRevbuffer + 15)<<24)+((int32_t)*(ptRevbuffer + 16)<<16)+((int32_t)*(ptRevbuffer + 17)<<8)
    			+*(ptRevbuffer + 18);//阈值

    	TriggerPattern= *(ptRevbuffer + 19);//触发方式，上：0x00，下：0x01，双边：0x02

    	TriggerPos = *(ptRevbuffer + 20);//触发位置（0——99）

    	WhetherStop = *(ptRevbuffer + 21);//是否停止位,触发：0x01，停止：0x00

    	for(i=0;i< 6;i++)
    		{

    		if(SampleChannelVar[i] != 0)
    			{
    				ptMemChannel[i]= ptemp;
    				ptemp += SampleSize;
    			}
    		else
    			{
    				ptMemChannel[i]= NULL;
    			}
    		}

    	TriggerStart = 1;
    }
    else
    {

    }

}

void CrcHandle(uint8_t* ptTxbuffer,	uint16_t* TxBytes)
{
	uint16_t CRC16;

	  *(ptTxbuffer) = 0x0F;
	  *(ptTxbuffer + 1) = 0x05;
	  *(ptTxbuffer + 2) = 0x01;

	  CRC16 = Crc16((ptTxbuffer + 1),2);
	  *(ptTxbuffer + 3) = (CRC16 & 0xff00)>>8;
	  *(ptTxbuffer + 4) = CRC16 & 0xff;
	  *(ptTxbuffer + 5) = 0x0D;
	  *TxBytes = 6;


}


void ParaMonitorCommon(uint8_t* ptTxbuffer,uint16_t FaultCoder,uint16_t VdcBus)
{
	uint16_t CRC16;


	*(ptTxbuffer) = 0x0F;
	*(ptTxbuffer + 1) = 0x06;
	*(ptTxbuffer + 2) = (FaultCoder &0xff00) >> 8;
	*(ptTxbuffer + 3) = FaultCoder& 0xff;

	*(ptTxbuffer + 4) = (VdcBus&0xff00) >> 8;
	*(ptTxbuffer + 5) = VdcBus& 0xff;

	CRC16 = Crc16((ptTxbuffer + 1),5);
	*(ptTxbuffer + 6) = (CRC16 & 0xff00)>>8;
	*(ptTxbuffer + 7) = CRC16 & 0xff;
	*(ptTxbuffer + 8) = 0x0D;


	alt_16550_fifo_write_safe(&handle,&TxBuffer[0],9,true);

}
void ParaMonitorHandle(uint8_t* ptTxbuffer,void* AxisIndex,uint16_t FaultCoder,
		uint16_t VdcBus,uint16_t EnableFlag,uint16_t EcatState)
//void ParaMonitorHandle(uint8_t* ptTxbuffer,void* AxisIndex,uint16_t FaultCoder,
//		uint16_t VdcBus)
{
	MOTOR_PARAMETER* ptMotor = (MOTOR_PARAMETER*)AxisIndex;

	uint16_t CRC16;

    int32_t  Temp;
	*(ptTxbuffer) = 0x0F;
	*(ptTxbuffer + 1) = 0x06;

	// 故障代码
	*(ptTxbuffer + 2) = (FaultCoder &0xff00) >> 8;
	*(ptTxbuffer + 3) = FaultCoder& 0xff;
	// 母线电压
	*(ptTxbuffer + 4) = (VdcBus&0xff00) >> 8;
	*(ptTxbuffer + 5) = VdcBus& 0xff;

	// 编码器单圈
	*(ptTxbuffer + 6) = (ptMotor->ENCCntNew&0xff00) >> 8;
	*(ptTxbuffer + 7) = (ptMotor->ENCCntNew&0xff);

	// 编码器多圈
	*(ptTxbuffer + 8) = (ptMotor->Encoder_Cyl&0xff00) >> 8;
	*(ptTxbuffer + 9) = (ptMotor->Encoder_Cyl&0xff);

  // 速度指令
	Temp = (int32_t)(ptMotor->pid_spd.Ref *32768.0);
	*(ptTxbuffer + 10) = (Temp &0xff000000) >> 24;
	*(ptTxbuffer + 11) = (Temp &0xff0000) >> 16;

	*(ptTxbuffer + 12) = (Temp &0xff00) >> 8;
	*(ptTxbuffer + 13) = (Temp &0xff);

	// 速度反馈
	Temp = (int32_t)(ptMotor->pid_spd.Fdb *32768.0);

	*(ptTxbuffer + 14) = (Temp &0xff000000) >> 24;
	*(ptTxbuffer + 15) = (Temp &0xff0000) >> 16;

	*(ptTxbuffer + 16) = (Temp &0xff00) >> 8;
	*(ptTxbuffer + 17) = (Temp &0xff);
	// U相电流
	Temp = (int32_t)(ptMotor->current_U *32768.0);
	*(ptTxbuffer + 18) = (Temp&0xff00) >> 8;
	*(ptTxbuffer + 19) = (Temp&0xff);
	// V相电流
	Temp = (int32_t)(ptMotor->current_V *32768.0);
	*(ptTxbuffer + 20) = (Temp&0xff00) >> 8;
	*(ptTxbuffer + 21) = (Temp&0xff);
	// W相电流
	Temp = (int32_t)(ptMotor->current_W *32768.0);
	*(ptTxbuffer + 22) = (Temp&0xff00) >> 8;
	*(ptTxbuffer + 23) = (Temp&0xff);

	Temp = ptMotor->PosCmdNew;


	*(ptTxbuffer + 24) = (Temp &0xff000000) >> 24;
	*(ptTxbuffer + 25) = (Temp &0xff0000) >> 16;

	*(ptTxbuffer + 26) = (Temp &0xff00) >> 8;
	*(ptTxbuffer + 27) = (Temp &0xff);

	Temp = ptMotor->PosFdbNew;

	*(ptTxbuffer + 28) = (Temp &0xff000000) >> 24;
	*(ptTxbuffer + 29) = (Temp &0xff0000) >> 16;

	*(ptTxbuffer + 30) = (Temp &0xff00) >> 8;
	*(ptTxbuffer + 31) = (Temp &0xff);


	*(ptTxbuffer + 32) = (ptMotor->ENCCntNew&0xff0000) >> 16;//编码器单圈高8位

#if 1
	// 伺服使能状态
	*(ptTxbuffer + 33) = (EnableFlag &0xff00) >> 8;
	*(ptTxbuffer + 34) = EnableFlag& 0xff;
	// Ethercat总线状态
	*(ptTxbuffer + 35) = (EcatState&0xff00) >> 8;
	*(ptTxbuffer + 36) = EcatState& 0xff;


	CRC16 = Crc16((ptTxbuffer + 1),36);
	*(ptTxbuffer + 37) = (CRC16 & 0xff00)>>8;
	*(ptTxbuffer + 38) = CRC16 & 0xff;
	*(ptTxbuffer + 39) = 0x0D;


	alt_16550_fifo_write_safe(&handle,&TxBuffer[0],40,true);

#else



		CRC16 = Crc16((ptTxbuffer + 1),31);
		*(ptTxbuffer + 32) = (CRC16 & 0xff00)>>8;
		*(ptTxbuffer + 33) = CRC16 & 0xff;
		*(ptTxbuffer + 34) = 0x0D;


		alt_16550_fifo_write_safe(&handle,&TxBuffer[0],35,true);
#endif
}

// 变量监控
uint16_t  MonitorTransmit(uint16_t SendFlag)
{

	static uint16_t SendCnt;
	uint16_t SendOVerFlag;  //发送结束标志
     if(SendFlag)
     {


		switch(++SendCnt)
		{

		    case 1:
				ParaMonitorHandle(&TxBuffer[0],&Motor_Axis1,FaultState,(uint16_t)VdcBusFilter,EnableFlag,EcatBusStatus);
			break;
			case 2:
				ParaMonitorHandle(&TxBuffer[0],&Motor_Axis2,FaultState,(uint16_t)VdcBusFilter,EnableFlag,EcatBusStatus);
			break;
			case 3:
				ParaMonitorHandle(&TxBuffer[0],&Motor_Axis3,FaultState,(uint16_t)VdcBusFilter,EnableFlag,EcatBusStatus);
			break;
			case 4:
				ParaMonitorHandle(&TxBuffer[0],&Motor_Axis4,FaultState,(uint16_t)VdcBusFilter,EnableFlag,EcatBusStatus);
			break;
			case 5:
				ParaMonitorHandle(&TxBuffer[0],&Motor_Axis5,FaultState,(uint16_t)VdcBusFilter,EnableFlag,EcatBusStatus);
			break;
			case 6:
				ParaMonitorHandle(&TxBuffer[0],&Motor_Axis6,FaultState,(uint16_t)VdcBusFilter,EnableFlag,EcatBusStatus);
			break;
			default:
			break;
		}

		if(SendCnt >= 6)
		{
			SendOVerFlag =1;
			SendCnt = 0;
		}
		else
			SendOVerFlag = 0;

     }
     else
     {
    	 SendCnt = 0;
    	 SendOVerFlag =1;
     }

     return  SendOVerFlag;
}

void ReadFaultHandle(uint16_t* Ptr,uint8_t* ptTxbuffer,uint16_t* size)
{

	uint16_t temp = 0;

	*(ptTxbuffer) = 0x0F;
	*(ptTxbuffer + 1) = 0x07;

	temp = *(Ptr + 150);
	*(ptTxbuffer + 2) = (temp &0xff00) >> 8;
	*(ptTxbuffer + 3) = temp& 0xff;

	temp = *(Ptr + 149);
	*(ptTxbuffer + 4) = (temp &0xff00) >> 8;
	*(ptTxbuffer + 5) = temp& 0xff;

	temp = *(Ptr + 148);
	*(ptTxbuffer + 6) = (temp &0xff00) >> 8;
	*(ptTxbuffer + 7) = temp& 0xff;

	temp = *(Ptr + 147);
	*(ptTxbuffer + 8) = (temp &0xff00) >> 8;
	*(ptTxbuffer + 9) = temp& 0xff;

	temp = *(Ptr + 146);
	*(ptTxbuffer + 10) = (temp &0xff00) >> 8;
	*(ptTxbuffer + 11) = temp& 0xff;

	temp = Crc16((ptTxbuffer + 1),11);
	*(ptTxbuffer + 12) = (temp & 0xff00)>>8;
	*(ptTxbuffer + 13) = temp & 0xff;
	*(ptTxbuffer + 14) = 0x0D;

	*size = 15;




}
void  ResolveFrame(uint8_t* buffer,uint16_t count)
{

	uint8_t FrameStart;
	uint8_t FrameStop;
	uint16_t RevData_num;
	uint8_t FrameCheckFlag;
	uint16_t CRC16_Cal;
	uint16_t CRC16_RevData;


	RevData_num = count;
	FrameStart = buffer[0];  //帧头
	FrameStop = buffer[RevData_num-1];  //帧尾
	if(FrameStart == 0x0F && FrameStop == 0x0D)
	{
		//CRC检验
		CRC16_Cal = Crc16(&buffer[1],RevData_num-4);
		CRC16_RevData = ((uint16_t)buffer[RevData_num-3]<<8) + (uint16_t)buffer[RevData_num-2];

		if(CRC16_Cal == CRC16_RevData)
		{
			FrameCheckFlag= 1;
		}
		else
		{
			FrameCheckFlag= 0;
		}
	}
	else
	{
		FrameCheckFlag= 0;
	}

	if(FrameCheckFlag == 1)
	{
		// 开始解码
		switch(buffer[1])  //buffer[1]中存放的是“功能码”
		{
		//连接
		case 0x0:
			ConnectHandle(&TxBuffer[0],&TxBytes);

//			UartSendHandle(&handle,6);
			alt_16550_fifo_write_safe(&handle,&TxBuffer[0],TxBytes,true);
			//	while(!ALT_UART_LSR_TEMT_GET(alt_read_word(ALT_UART_LSR_ADDR(handle->location))));

			break;
		//写单个驱动器参数
		case 0x1:

			WriteParameterHandle(&RevBuffer[0],&TxBuffer[0],&TxBytes);
			alt_16550_fifo_write_safe(&handle,&TxBuffer[0],TxBytes,true);
		    break;
		 //批量读驱动器参数
		case 0x2:

			ReadParameterHandle(&RevBuffer[0],&TxBuffer[0],&TxBytes);
			alt_16550_fifo_write_safe(&handle,&TxBuffer[0],TxBytes,true);
			break;

		case 0x3:

			break;
			// 数据追踪
		case 0x04:
			WaveDisplayHandle(&RevBuffer[0]);
			break;
			//变量实时监控
		case 0x06:
			ParaMonitorFlag = 1;
			break;
			//历史故障
		case 0x07:
			ReadFaultHandle((uint16_t*)H2F_FPGA_OCRAM,&TxBuffer[0],&TxBytes);
			alt_16550_fifo_write_safe(&handle,&TxBuffer[0],TxBytes,true);
			break;
		default:
			break;
		}
	}
	else
	{
		// crc错误
		CrcHandle(&TxBuffer[0],&TxBytes);
	}


}



void DisplayChannelHandle(uint8_t Channel)
{

	uint8_t i;
	uint16_t CRC16;
	if(SampleChannelVar[Channel] != 0)
	{

		int32_t Tmp_data;
		if(TxCnt < SampleSize)
		{
			TxBuffer[0] = 0x0F;
			TxBuffer[1] = 0x04;
			TxBuffer[2] = Channel;

			RestCnt = SampleSize - TxCnt;
			if(RestCnt >= 10)
			{
				for(i= 0;i<10;i++)
				{

					Tmp_data = *(ptMemChannel[Channel]++);
					TxBuffer[3+i*4] = (Tmp_data& 0xff000000)>> 24;
					TxBuffer[4+i*4] = (Tmp_data & 0x00ff0000)>> 16;
					TxBuffer[5+i*4] = (Tmp_data & 0x0000ff00)>> 8;
					TxBuffer[6+i*4] = Tmp_data & 0x000000ff;
				}
				TxCnt += 10;
				CRC16 = Crc16((&TxBuffer[1]),42);
				TxBuffer[43] = (CRC16 & 0xff00)>>8;
				TxBuffer[44] = CRC16 & 0xff;
				TxBuffer[45] = 0x0D;
				TxBytes = 46;
//				alt_16550_fifo_write_safe(&handle,&TxBuffer[0],46,true);

			}
			else
			{
				for(i= 0;i<RestCnt;i++)
				{

					Tmp_data = *(ptMemChannel[Channel]++);
					TxBuffer[3+i*4] = (Tmp_data& 0xff000000)>> 24;
					TxBuffer[4+i*4] = (Tmp_data & 0x00ff0000)>> 16;
					TxBuffer[5+i*4] = (Tmp_data & 0x0000ff00)>> 8;
					TxBuffer[6+i*4] = Tmp_data & 0x000000ff;
				}

				TxCnt += RestCnt;
				CRC16 = Crc16((&TxBuffer[1]),RestCnt*4+ 2);
				TxBuffer[RestCnt*4 + 3] = (CRC16 & 0xff00)>>8;
				TxBuffer[RestCnt*4 + 4] = CRC16 & 0xff;
				TxBuffer[RestCnt*4 + 5] = 0x0D;
				TxBytes = RestCnt*4 + 6;
//				alt_16550_fifo_write_safe(&handle,&TxBuffer[0],RestCnt*4 + 6,true);
			}

			alt_16550_fifo_write_safe(&handle,&TxBuffer[0],TxBytes,true);

		}
		else
		{
//			ptMemChannel[Channel] -= SampleSize;
//			free(ptMemChannel[Channel]);
			ptMemChannel[Channel] = NULL;
			TxCnt = 0;
			RestCnt = 0;
			ChannelNum++;
		}

	}
	else
	{
		ChannelNum++;
	}

}


void DisplayTransmit(void)
{

	 switch(ChannelNum)
	 {
	 case 0: DisplayChannelHandle(0);
	   break;
	 case 1: DisplayChannelHandle(1);
	   break;
	 case 2: DisplayChannelHandle(2);
	   break;
	 case 3: DisplayChannelHandle(3);
	   break;
	 case 4: DisplayChannelHandle(4);
	   break;
	 case 5: DisplayChannelHandle(5);
	   break;
	 }

	 if(ChannelNum >= 6)
	 {
		 SampleStop = 0;
		 ChannelNum = 0;
	 }


}

uint16_t SampleTmp1,SampleTmp2;
extern int32_t Test_U;
//todo
void MotorSample(int32_t* ptDest,MOTOR_PARAMETER* ptMotorAxis,uint8_t ChannelVar)
{

	switch(ChannelVar)
	{
	        case 0x01: // 位置目标值
	        	*(ptDest + SampleTmp2) = (int32_t)(  ptMotorAxis->PosCmdNew);    //test   ptMotorAxis->PosCmdNew
			break;
			case 0x02: // 位置实际值
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->PosFdbNew_Temp);  //test_2   ptMotorAxis->PosFdbNew_Temp
			break;
			case 0x0F: // 插补前位置指令
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->PosInc);  //test_3  ptMotorAxis->PosInc
			break;
			case 0x07: // 位置偏差计数值
			    *(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->PosDeltSum);   //EcatBusStatus  ptMotorAxis->PosDeltSum
			break;
			case 0x08: // 插补后位置指令
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->PosCntDeltFinal);  //ptMotorAxis->PosCntDeltFinal
			break;
			case 0x09: // 插补后位置反馈
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->ENCCntDeltFinal);   //ptMotorAxis->ENCCntDeltFinal
			break;
			case 0x0C: // 位置调节器输出
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->SpeedPosRef*32768.0);   //ptMotorAxis->SpeedPosRef
			break;
			case 0x0D: // 位置调节器反馈输出
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->PosKpOut*32768.0);     //ptMotorAxis->PosKpOut
			break;
			case 0x0E: // 位置调节器前馈输出
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->Spd_PreCtl.SpdOut*32768.0);  //ptMotorAxis->Spd_PreCtl.SpdOut
			break;
			case 0x03: // 速度指令值
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->pid_spd.Ref*32768.0);  //ptMotorAxis->pid_spd.Ref
			break;
			case 0x04: // 速度反馈值
			*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->pid_spd.Fdb*32768.0);  //ptMotorAxis->pid_spd.Fdb
			break;
			case 0x15: // 速度反馈观测值
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->speed_M.Speed*32768.0);
			break;
			case 0x10: // 速度调节器比例输出
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->pid_spd.Up*32768.0);
			break;
			case 0x11: // 速度调节器积分输出
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->pid_spd.Ui*32768.0);
			break;
			case 0x12: // 速度调节器反馈输出
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->pid_spd.Out*32768.0);
			break;
			case 0x13: // 速度调节器前馈输出
			*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->Trq_PreCtl.TrqOut*32768.0);
			break;
			case 0x14: // 速度调节器输出
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->lpf_torque.In*32768.0);
			break;
			case 0x05: // 转矩指令
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->TorqueCommand*32768.0);
			break;
			case 0x06: // 转矩反馈
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->IqFdb*32768.0);
				//*(ptDest + SampleTmp2) = (int32_t)(ShiftNumber*32768.0);  //滑动次数
			break;
			case 0x0A: // D轴参考电压
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->UdRef*32768.0);
			break;
			case 0x0B: // Q轴参考电压
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->UqRef*32768.0);
			break;
			case 0x16: // 母线电压
				*(ptDest + SampleTmp2) = (int32_t)(VdcBus);//VdcBus
			break;
			case 0x17: // U相电流
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->current_U*32768.0);   //ptMotorAxis->current_U
			break;
			case 0x18: // V相电流
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->current_V*32768.0);   //ptMotorAxis->current_V
			break;
			case 0x19: // W相电流
				*(ptDest + SampleTmp2) = (int32_t)(ptMotorAxis->current_W*32768.0);
			break;
			case 0x1A: // 伺服使能状态标志位
				*(ptDest + SampleTmp2) = (int32_t)(EnableFlag*32768.0);
			break;
			case 0x1B: // 伺服故障标志位
				*(ptDest + SampleTmp2) = (int32_t)(FaultState_Flag*32768.0);  //  FaultState_Flag
			break;
			case 0x1C: // 电机抱闸状态标志位
				*(ptDest + SampleTmp2) = (int32_t)( ptMotorAxis->MtBrakeState*32768.0);   //ptMotorAxis->MtBrakeState
			break;
			case 0x1D: // PWM状态标志位
				*(ptDest + SampleTmp2) = (int32_t)( ptMotorAxis->MtEnableFpgaState*32768.0);
			break;
			case 0x1E: // d轴反馈电流
				*(ptDest + SampleTmp2) = (int32_t)( ptMotorAxis->IdFdb*32768.0);
			break;
			case 0x1F: //PWM调制比
				*(ptDest + SampleTmp2) = (int32_t)( ptMotorAxis->Modpwm*32768.0);
			break;
			default:
			break;

	}

}


void DisplayTxHandle(void)
{
	//uint8_t TriggerOverFlag = 1;


	//uint8_t x=0;
	//uint8_t i;
	if(SampleStart && WhetherStop)
	{
		SampleTmp1++;
		if(SampleTmp1 >= SamplePeriod)
		{
			SampleTmp1 = 0;
			 switch(MotorIndex)
			 {
				case MOTOR_AXIS1:
				if(ptMemChannel[0] != NULL)
				MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
				if(ptMemChannel[1] != NULL)
				MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
				if(ptMemChannel[2] != NULL)
				MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
				if(ptMemChannel[3] != NULL)
				MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
				if(ptMemChannel[4] != NULL)
				MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
				if(ptMemChannel[5] != NULL)
				MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);
				break;
				case MOTOR_AXIS2:
				if(ptMemChannel[0] != NULL)
				MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
				if(ptMemChannel[1] != NULL)
				MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
				if(ptMemChannel[2] != NULL)
				MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
				if(ptMemChannel[3] != NULL)
				MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
				if(ptMemChannel[4] != NULL)
				MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
				if(ptMemChannel[5] != NULL)
				MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);
				break;
				case MOTOR_AXIS3:
				if(ptMemChannel[0] != NULL)
				MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
				if(ptMemChannel[1] != NULL)
				MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
				if(ptMemChannel[2] != NULL)
				MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
				if(ptMemChannel[3] != NULL)
				MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
				if(ptMemChannel[4] != NULL)
				MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
				if(ptMemChannel[5] != NULL)
				MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);
				break;
				case MOTOR_AXIS4:
				if(ptMemChannel[0] != NULL)
				MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
				if(ptMemChannel[1] != NULL)
				MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
				if(ptMemChannel[2] != NULL)
				MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
				if(ptMemChannel[3] != NULL)
				MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
				if(ptMemChannel[4] != NULL)
				MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
				if(ptMemChannel[5] != NULL)
				MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);
				break;

				case MOTOR_AXIS5:
				if(ptMemChannel[0] != NULL)
				MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
				if(ptMemChannel[1] != NULL)
				MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
				if(ptMemChannel[2] != NULL)
				MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
				if(ptMemChannel[3] != NULL)
				MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
				if(ptMemChannel[4] != NULL)
				MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
				if(ptMemChannel[5] != NULL)
				MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);

				break;
				case MOTOR_AXIS6:
				if(ptMemChannel[0] != NULL)
				MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
				if(ptMemChannel[1] != NULL)
				MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
				if(ptMemChannel[2] != NULL)
				MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
				if(ptMemChannel[3] != NULL)
				MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
				if(ptMemChannel[4] != NULL)
				MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
				if(ptMemChannel[5] != NULL)
				MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);
				break;

			 }

			 SampleTmp2++;
			if(SampleTmp2 >= SampleSize)
			{
				SampleTmp2 = 0;
				SampleStart = 0;
				SampleStop = 1; // 采样结束
			}
			else
			{

			}


		}

		else
		{

		}
	}


//	else if((!WhetherStop)&&SampleStart)
//		{
//			SampleTmp2 = 0;
//			SampleStart = 0;
//			SampleStop = 0; // 采样结束
//			//ShiftNumber = 1;
//		}

	else if(TriggerStart && (TriggerPattern==0) && WhetherStop)//上升沿触发且未收到停止指令
		{
			SampleTmp1++;
			if(SampleTmp1 >= SamplePeriod)
			{
				SampleTmp1 = 0;

				 switch(MotorIndex)
				 {
					case MOTOR_AXIS1:
					if(ptMemChannel[0] != NULL)
					MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
					if(ptMemChannel[1] != NULL)
					MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
					if(ptMemChannel[2] != NULL)
					MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
					if(ptMemChannel[3] != NULL)
					MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
					if(ptMemChannel[4] != NULL)
					MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
					if(ptMemChannel[5] != NULL)
					MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);
					break;
					case MOTOR_AXIS2:
					if(ptMemChannel[0] != NULL)
					MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
					if(ptMemChannel[1] != NULL)
					MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
					if(ptMemChannel[2] != NULL)
					MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
					if(ptMemChannel[3] != NULL)
					MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
					if(ptMemChannel[4] != NULL)
					MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
					if(ptMemChannel[5] != NULL)
					MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);
					break;
					case MOTOR_AXIS3:
					if(ptMemChannel[0] != NULL)
					MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
					if(ptMemChannel[1] != NULL)
					MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
					if(ptMemChannel[2] != NULL)
					MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
					if(ptMemChannel[3] != NULL)
					MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
					if(ptMemChannel[4] != NULL)
					MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
					if(ptMemChannel[5] != NULL)
					MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);
					break;
					case MOTOR_AXIS4:
					if(ptMemChannel[0] != NULL)
					MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
					if(ptMemChannel[1] != NULL)
					MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
					if(ptMemChannel[2] != NULL)
					MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
					if(ptMemChannel[3] != NULL)
					MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
					if(ptMemChannel[4] != NULL)
					MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
					if(ptMemChannel[5] != NULL)
					MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);
					break;

					case MOTOR_AXIS5:
					if(ptMemChannel[0] != NULL)
					MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
					if(ptMemChannel[1] != NULL)
					MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
					if(ptMemChannel[2] != NULL)
					MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
					if(ptMemChannel[3] != NULL)
					MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
					if(ptMemChannel[4] != NULL)
					MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
					if(ptMemChannel[5] != NULL)
					MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);

					break;
					case MOTOR_AXIS6:
					if(ptMemChannel[0] != NULL)
					MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
					if(ptMemChannel[1] != NULL)
					MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
					if(ptMemChannel[2] != NULL)
					MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
					if(ptMemChannel[3] != NULL)
					MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
					if(ptMemChannel[4] != NULL)
					MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
					if(ptMemChannel[5] != NULL)
					MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);
					break;

				 }


		 SampleTmp2++;
		 if((SampleTmp2>(SampleSize*TriggerPos*0.01-1))&&(Threshold>=0)&&TriggerOverFlag)   //采样点到了触发位置且阈值为正且触发未停止
			// MotorIndex = *(ptRevbuffer + 2);  // 电机节点（确定采集哪个轴）
		 {
			switch(MotorIndex)
			{
			case MOTOR_AXIS1://采集1轴波形，Channell为1轴的触发通道
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis1,SampleChannelVar[Channell-1]);
			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);

			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) < Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;

			}
		break;
		case MOTOR_AXIS2:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis2,SampleChannelVar[Channell-1]);

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));

			SampleTmp2--;
			}

		break;
		case MOTOR_AXIS3:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis3,SampleChannelVar[Channell-1]);



		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));

			SampleTmp2--;
			}
		break;
		case MOTOR_AXIS4:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis4,SampleChannelVar[Channell-1]);

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));

			SampleTmp2--;
			}

		break;
		case MOTOR_AXIS5:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis5,SampleChannelVar[Channell-1]);

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));

			SampleTmp2--;
			}
		break;
		case MOTOR_AXIS6:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis6,SampleChannelVar[Channell-1]);

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
			SampleTmp2--;
			}

		break;
		}



	 }


	 else if((SampleTmp2>(SampleSize*TriggerPos*0.01-1))&&(Threshold<0)&&TriggerOverFlag)

	 {
		 switch(MotorIndex)
		{
		case MOTOR_AXIS1:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis1,SampleChannelVar[Channell-1]);//此处不能赋值

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) < Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
			SampleTmp2--;
			}
		break;
		case MOTOR_AXIS2:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis2,SampleChannelVar[Channell-1]);

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);

		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) < Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
			SampleTmp2--;
			}
		break;
		case MOTOR_AXIS3:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis3,SampleChannelVar[Channell-1]);

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) < Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
			SampleTmp2--;
			}

		break;
		case MOTOR_AXIS4:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis4,SampleChannelVar[Channell-1]);

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) < Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
			SampleTmp2--;
			}

		break;
		case MOTOR_AXIS5:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis5,SampleChannelVar[Channell-1]);



		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);


		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) < Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
			SampleTmp2--;
			}

		break;
		case MOTOR_AXIS6:
		MotorSample(ptMemChannel[Channell-1],&Motor_Axis6,SampleChannelVar[Channell-1]);

		if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
		if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
		if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
		if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
		if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
		if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
			MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);

		if((*(ptMemChannel[Channell-1]+SampleTmp2-5) < Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold))
		TriggerOverFlag = 0;
		else
		TriggerOverFlag = 1;

		if(TriggerOverFlag)
			{
			memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
				memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
				memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
				memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
				memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
			if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
			SampleTmp2--;
			}

			break;
			}

		 }

		 else
		 {
			//和阈值的正负判断语句并列
		 }

		if(SampleTmp2 >= SampleSize)
		{
			SampleTmp2 = 0;
			TriggerStart = 0;
			SampleStop = 1; // 采样结束
			TriggerOverFlag = 1;

		}
		else
		{

		}


			}//if(SampleTmp1>=SamplePeriod)判断结束


		}

//		else if((!WhetherStop)&&TriggerStart)
//		{
//			SampleTmp2 = 0;
//			TriggerStart = 0;
//			//SampleStop = 1; // 采样结束
//			TriggerOverFlag = 1;
//			ShiftNumber = 1;
//		}




	else if(TriggerStart && (TriggerPattern==1) && WhetherStop)//下降沿触发
	{
				SampleTmp1++;
				if(SampleTmp1 >= SamplePeriod)
				{
					SampleTmp1 = 0;

					 switch(MotorIndex)
					 {
						case MOTOR_AXIS1:
						if(ptMemChannel[0] != NULL)
						MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
						if(ptMemChannel[1] != NULL)
						MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
						if(ptMemChannel[2] != NULL)
						MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
						if(ptMemChannel[3] != NULL)
						MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
						if(ptMemChannel[4] != NULL)
						MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
						if(ptMemChannel[5] != NULL)
						MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);
						break;
						case MOTOR_AXIS2:
						if(ptMemChannel[0] != NULL)
						MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
						if(ptMemChannel[1] != NULL)
						MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
						if(ptMemChannel[2] != NULL)
						MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
						if(ptMemChannel[3] != NULL)
						MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
						if(ptMemChannel[4] != NULL)
						MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
						if(ptMemChannel[5] != NULL)
						MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);
						break;
						case MOTOR_AXIS3:
						if(ptMemChannel[0] != NULL)
						MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
						if(ptMemChannel[1] != NULL)
						MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
						if(ptMemChannel[2] != NULL)
						MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
						if(ptMemChannel[3] != NULL)
						MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
						if(ptMemChannel[4] != NULL)
						MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
						if(ptMemChannel[5] != NULL)
						MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);
						break;
						case MOTOR_AXIS4:
						if(ptMemChannel[0] != NULL)
						MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
						if(ptMemChannel[1] != NULL)
						MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
						if(ptMemChannel[2] != NULL)
						MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
						if(ptMemChannel[3] != NULL)
						MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
						if(ptMemChannel[4] != NULL)
						MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
						if(ptMemChannel[5] != NULL)
						MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);
						break;

						case MOTOR_AXIS5:
						if(ptMemChannel[0] != NULL)
						MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
						if(ptMemChannel[1] != NULL)
						MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
						if(ptMemChannel[2] != NULL)
						MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
						if(ptMemChannel[3] != NULL)
						MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
						if(ptMemChannel[4] != NULL)
						MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
						if(ptMemChannel[5] != NULL)
						MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);

						break;
						case MOTOR_AXIS6:
						if(ptMemChannel[0] != NULL)
						MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
						if(ptMemChannel[1] != NULL)
						MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
						if(ptMemChannel[2] != NULL)
						MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
						if(ptMemChannel[3] != NULL)
						MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
						if(ptMemChannel[4] != NULL)
						MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
						if(ptMemChannel[5] != NULL)
						MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);
						break;

					 }


			 SampleTmp2++;
			 if((SampleTmp2>(SampleSize*TriggerPos*0.01-1))&&(Threshold>=0)&&TriggerOverFlag)   //采样点到了触发位置且阈值为正
				// MotorIndex = *(ptRevbuffer + 2);  // 电机节点（确定采集哪个轴）
			 {
				switch(MotorIndex)
				{
				case MOTOR_AXIS1://采集1轴波形，Channell为1轴的触发通道
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis1,SampleChannelVar[Channell-1]);


				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);

				if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
				{
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				}
					SampleTmp2--;
				}
			break;
			case MOTOR_AXIS2:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis2,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);


			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}

			break;
			case MOTOR_AXIS3:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis3,SampleChannelVar[Channell-1]);



			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);


			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}
			break;
			case MOTOR_AXIS4:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis4,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);


			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}

			break;
			case MOTOR_AXIS5:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis5,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);

			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}
			break;
			case MOTOR_AXIS6:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis6,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);


			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}

			break;
			}

		 }


		 else if((SampleTmp2>(SampleSize*TriggerPos*0.01-1))&&(Threshold<0)&&TriggerOverFlag)

		 {
			 switch(MotorIndex)
			{
			case MOTOR_AXIS1:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis1,SampleChannelVar[Channell-1]);//此处不能赋值

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);


			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}
			break;
			case MOTOR_AXIS2:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis2,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);


			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}
			break;
			case MOTOR_AXIS3:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis3,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);

			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}

			break;
			case MOTOR_AXIS4:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis4,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);


			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}

			break;
			case MOTOR_AXIS5:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis5,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);


			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}

			break;
			case MOTOR_AXIS6:
			MotorSample(ptMemChannel[Channell-1],&Motor_Axis6,SampleChannelVar[Channell-1]);

			if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
			if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
			if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
			if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
			if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
			if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
				MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);

			if((*(ptMemChannel[Channell-1]+SampleTmp2-5) > Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))
			TriggerOverFlag = 0;
			else
			TriggerOverFlag = 1;

			if(TriggerOverFlag)
				{
				memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
					memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
					memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
					memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
					memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
				if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
				SampleTmp2--;
				}

				break;
				}
			 }

			 else
			 {

			 }

			if(SampleTmp2 >= SampleSize)
			{
				SampleTmp2 = 0;
				TriggerStart = 0;
				SampleStop = 1; // 采样结束
				TriggerOverFlag = 1;

			}
			else
			{

			}

			}

	}

//	else if((!WhetherStop)&&TriggerStart)
//			{
//				SampleTmp2 = 0;
//				TriggerStart = 0;
//				//SampleStop = 1; // 采样结束
//				TriggerOverFlag = 1;
//				ShiftNumber = 1;
//			}
//





	else if(TriggerStart && (TriggerPattern==2) && WhetherStop)//双边触发
		{
					SampleTmp1++;
					if(SampleTmp1 >= SamplePeriod)
					{
						SampleTmp1 = 0;

						 switch(MotorIndex)
						 {
							case MOTOR_AXIS1:
							if(ptMemChannel[0] != NULL)
							MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
							if(ptMemChannel[1] != NULL)
							MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
							if(ptMemChannel[2] != NULL)
							MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
							if(ptMemChannel[3] != NULL)
							MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
							if(ptMemChannel[4] != NULL)
							MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
							if(ptMemChannel[5] != NULL)
							MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);
							break;
							case MOTOR_AXIS2:
							if(ptMemChannel[0] != NULL)
							MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
							if(ptMemChannel[1] != NULL)
							MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
							if(ptMemChannel[2] != NULL)
							MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
							if(ptMemChannel[3] != NULL)
							MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
							if(ptMemChannel[4] != NULL)
							MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
							if(ptMemChannel[5] != NULL)
							MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);
							break;
							case MOTOR_AXIS3:
							if(ptMemChannel[0] != NULL)
							MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
							if(ptMemChannel[1] != NULL)
							MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
							if(ptMemChannel[2] != NULL)
							MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
							if(ptMemChannel[3] != NULL)
							MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
							if(ptMemChannel[4] != NULL)
							MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
							if(ptMemChannel[5] != NULL)
							MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);
							break;
							case MOTOR_AXIS4:
							if(ptMemChannel[0] != NULL)
							MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
							if(ptMemChannel[1] != NULL)
							MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
							if(ptMemChannel[2] != NULL)
							MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
							if(ptMemChannel[3] != NULL)
							MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
							if(ptMemChannel[4] != NULL)
							MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
							if(ptMemChannel[5] != NULL)
							MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);
							break;

							case MOTOR_AXIS5:
							if(ptMemChannel[0] != NULL)
							MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
							if(ptMemChannel[1] != NULL)
							MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
							if(ptMemChannel[2] != NULL)
							MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
							if(ptMemChannel[3] != NULL)
							MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
							if(ptMemChannel[4] != NULL)
							MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
							if(ptMemChannel[5] != NULL)
							MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);

							break;
							case MOTOR_AXIS6:
							if(ptMemChannel[0] != NULL)
							MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
							if(ptMemChannel[1] != NULL)
							MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
							if(ptMemChannel[2] != NULL)
							MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
							if(ptMemChannel[3] != NULL)
							MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
							if(ptMemChannel[4] != NULL)
							MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
							if(ptMemChannel[5] != NULL)
							MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);
							break;

						 }


				 SampleTmp2++;
				 if((SampleTmp2>(SampleSize*TriggerPos*0.01-1))&&(Threshold>=0)&&TriggerOverFlag)   //采样点到了触发位置且阈值为正
					// MotorIndex = *(ptRevbuffer + 2);  // 电机节点（确定采集哪个轴）
				 {
					switch(MotorIndex)
					{
					case MOTOR_AXIS1://采集1轴波形，Channell为1轴的触发通道
					MotorSample(ptMemChannel[Channell-1],&Motor_Axis1,SampleChannelVar[Channell-1]);


					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
					if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
						MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
					if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
						MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
					if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
						MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
					if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
						MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
					if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
						MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);

					if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
					TriggerOverFlag = 0;
					else
					TriggerOverFlag = 1;

					if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
					{
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					}
						SampleTmp2--;
					}
				break;
				case MOTOR_AXIS2:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis2,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);


				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}

				break;
				case MOTOR_AXIS3:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis3,SampleChannelVar[Channell-1]);



				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);


				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}
				break;
				case MOTOR_AXIS4:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis4,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);


				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}

				break;
				case MOTOR_AXIS5:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis5,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);

				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}
				break;
				case MOTOR_AXIS6:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis6,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);


				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}

				break;
				}

			 }


			 else if((SampleTmp2>(SampleSize*TriggerPos*0.01-1))&&(Threshold<0)&&TriggerOverFlag)

			 {
				 switch(MotorIndex)
				{
				case MOTOR_AXIS1:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis1,SampleChannelVar[Channell-1]);//此处不能赋值

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis1,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis1,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis1,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis1,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis1,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis1,SampleChannelVar[5]);


				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));


					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}
				break;
				case MOTOR_AXIS2:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis2,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis2,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis2,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis2,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis2,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis2,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis2,SampleChannelVar[5]);


				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}
				break;
				case MOTOR_AXIS3:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis3,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis3,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis3,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis3,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis3,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis3,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis3,SampleChannelVar[5]);

				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}

				break;
				case MOTOR_AXIS4:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis4,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis4,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis4,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis4,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis4,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis4,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis4,SampleChannelVar[5]);


				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}

				break;
				case MOTOR_AXIS5:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis5,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis5,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis5,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis5,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis5,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis5,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis5,SampleChannelVar[5]);


				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}

				break;
				case MOTOR_AXIS6:
				MotorSample(ptMemChannel[Channell-1],&Motor_Axis6,SampleChannelVar[Channell-1]);

				if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[0],&Motor_Axis6,SampleChannelVar[0]);
				if(((Channell-1)!=1)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[1],&Motor_Axis6,SampleChannelVar[1]);
				if(((Channell-1)!=2)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[2],&Motor_Axis6,SampleChannelVar[2]);
				if(((Channell-1)!=3)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[3],&Motor_Axis6,SampleChannelVar[3]);
				if(((Channell-1)!=4)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[4],&Motor_Axis6,SampleChannelVar[4]);
				if(((Channell-1)!=5)&&(ptMemChannel[0] != NULL))
					MotorSample(ptMemChannel[5],&Motor_Axis6,SampleChannelVar[5]);

				if(((*(ptMemChannel[Channell-1]+SampleTmp2-5) >= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)<=Threshold))||((*(ptMemChannel[Channell-1]+SampleTmp2-5) <= Threshold)&&(*(ptMemChannel[Channell-1]+SampleTmp2)>=Threshold)))
				TriggerOverFlag = 0;
				else
				TriggerOverFlag = 1;

				if(TriggerOverFlag)
					{
					memmove((ptMemChannel[Channell-1]),(ptMemChannel[Channell-1]+1),(SampleTmp2-1)*sizeof(int));

					if(((Channell-1)!=0)&&(ptMemChannel[0] != NULL))
						memmove((ptMemChannel[0]),(ptMemChannel[0]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=1)&&(ptMemChannel[1] != NULL))
						memmove((ptMemChannel[1]),(ptMemChannel[1]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=2)&&(ptMemChannel[2] != NULL))
						memmove((ptMemChannel[2]),(ptMemChannel[2]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=3)&&(ptMemChannel[3] != NULL))
						memmove((ptMemChannel[3]),(ptMemChannel[3]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=4)&&(ptMemChannel[4] != NULL))
						memmove((ptMemChannel[4]),(ptMemChannel[4]+1),(SampleTmp2-1)*sizeof(int));
					if(((Channell-1)!=5)&&(ptMemChannel[5] != NULL))
						memmove((ptMemChannel[5]),(ptMemChannel[5]+1),(SampleTmp2-1)*sizeof(int));
					SampleTmp2--;
					}

					break;
					}
				 }

				 else
				 {

				 }

				if(SampleTmp2 >= SampleSize)
				{
					SampleTmp2 = 0;
					TriggerStart = 0;
					SampleStop = 1; // 采样结束
					TriggerOverFlag = 1;

				}
				else
				{

				}

				}
		}
				else if(!WhetherStop)//&&TriggerStart)
				{
					SampleTmp2 = 0;
					SampleStart = 0;
					TriggerStart = 0;

					SampleStop = 0; // 采样结束

					TriggerOverFlag = 1;

				}

}



void  ReadParameterHandle(uint8_t* ptRevbuffer,uint8_t* ptTxbuffer,uint16_t* size)
{
	uint16_t CRC16;
	uint16_t i;
	uint16_t ReadNumber;
	uint16_t temp_addr;
	uint32_t temp_data;


	ReadNumber = ptRevbuffer[2];
	for(i = 0;i< ReadNumber;i++)
	{
		temp_addr = ((uint16_t)ptRevbuffer[i*2+3] << 8) + ptRevbuffer[i*2+4];
		GetRegisterVal(temp_addr,&temp_data);
		*(ptTxbuffer + (i*4 + 3)) = (temp_data & 0xff000000)>> 24;
		*(ptTxbuffer + (i*4 + 4)) = (temp_data & 0x00ff0000)>> 16;
		*(ptTxbuffer + (i*4 + 5)) = (temp_data & 0x0000ff00)>> 8;
		*(ptTxbuffer + (i*4 + 6)) = temp_data & 0x000000ff;
	}


	*(ptTxbuffer + 0) = 0x0F;
	*(ptTxbuffer + 1) = 0x02;
	*(ptTxbuffer + 2) = ReadNumber;
	CRC16 = Crc16((ptTxbuffer + 1),ReadNumber*4+ 2);
	*(ptTxbuffer + ReadNumber*4 + 3) = (CRC16 & 0xff00)>>8;
	*(ptTxbuffer + ReadNumber*4 + 4) = CRC16 & 0xff;
	*(ptTxbuffer + ReadNumber*4 + 5) = 0x0D;

	*size = (ReadNumber<<2) + 6;  // 帧1  6byte + 帧2 6byte + ReadNumer* 4


}

void GetRegisterVal(uint16_t temp_addr,int32_t* temp_data)
{
	uint16_t index;


	if(temp_addr >= 0 && temp_addr <= 127)
		{
		  index = temp_addr;
		  *temp_data = (int32_t)cpu1_rw_p00[index];


		}

	else if(temp_addr >= 128 && temp_addr <= 255)
		{
			index = temp_addr - 128;
			*temp_data = (int32_t)cpu1_rw_p01[index];


		}

	else if(temp_addr >= 256 && temp_addr <= 383)
		{
			index = temp_addr - 256;
			*temp_data = (int32_t)cpu1_rw_p02[index];

		}
	else if(temp_addr >= 384 && temp_addr <= 511)
		{
			index = temp_addr - 384;
			*temp_data = (int32_t)cpu1_rw_p03[index];


		}
	else if(temp_addr >= 512 && temp_addr <= 639)
		{
			index = temp_addr - 512;
			*temp_data = (int32_t)cpu1_rw_p04[index];

		}
	else if(temp_addr >= 640 && temp_addr <= 767)
		{
			index = temp_addr - 640;
			*temp_data = (int32_t)cpu1_rw_p05[index];


		}
	else if(temp_addr >= 768 && temp_addr <= 895)
		{
			index = temp_addr - 768;
			*temp_data = (int32_t)cpu1_rw_p06[index];
		}

	else{}

}
void ConnectHandle(uint8_t* ptTxbuffer,	uint16_t* size)
{
	uint16_t CRC16;

      *(ptTxbuffer) = 0x0F;
	   *(ptTxbuffer + 1) = 0x05;
	   *(ptTxbuffer + 2) = 0x00;

	   *(ptTxbuffer + 3) = (EnableFlag_Choose & 0xFF);

	   CRC16 = Crc16((ptTxbuffer + 1),3);
	   *(ptTxbuffer + 4) = (CRC16 & 0xff00)>>8;
	   *(ptTxbuffer + 5) = CRC16 & 0xff;
	   *(ptTxbuffer + 6) = 0x0D;
	   *size = 7;


}
uint16_t Param_Addr_Check(uint16_t AddrStart)
{
	if( (0 == AddrStart)                         ||
		   ((1   <= AddrStart)&&(AddrStart <= 99))   ||    //P00
		   ((128 <= AddrStart)&&(AddrStart <= 227))  ||    //P01
		   ((256 <= AddrStart)&&(AddrStart <= 355))  ||    //P02
		   ((384 <= AddrStart)&&(AddrStart <= 483))  ||    //P03
		   ((512 <= AddrStart)&&(AddrStart <= 611))  ||    //P04
		   ((640 <= AddrStart)&&(AddrStart <= 739))  ||    //P05
		   ((768 <= AddrStart)&&(AddrStart <= 867))  ||    //P06
		   ((896 <= AddrStart)&&(AddrStart <= 995)))      //P07
	{
		return  0;
	}
	else
	{
		return  1;
	}

}
void  WriteParameterHandle(uint8_t* ptRevbuffer,uint8_t* ptTxbuffer,uint16_t* size)
{
	uint16_t Param_Addr = 0;
	int32_t Param_Val = 0;
	int32_t Param_Val_High = 0;
	int32_t Param_Val_Low = 0;
	uint16_t CRC16;


	//step1:写控制参数
	Param_Addr = ((uint16_t)*(ptRevbuffer + 2)<<8) + *(ptRevbuffer + 3);

	Param_Val_High = ((uint16_t)*(ptRevbuffer + 4)<<8) + *(ptRevbuffer + 5);
	Param_Val_Low = ((uint16_t)*(ptRevbuffer + 6)<<8) + *(ptRevbuffer + 7);
	Param_Val = ((uint32_t)Param_Val_High <<16) + Param_Val_Low;


//	Param_Val_High = ((int32_t)*(ptRevbuffer + 4)<<8) + ((int32_t)*(ptRevbuffer + 5));
//	Param_Val_Low = ((int32_t)*(ptRevbuffer + 6)<<8) + ((int32_t)*(ptRevbuffer + 7));
//	Param_Val = (Param_Val_High <<16) + Param_Val_Low;


//	if(Param_Addr_Check(Param_Addr) == 1)// 地址错误
//	{
//
//		// 发送地址错误信息
//		return;
//	}
//	else
//	{
//		// 写参数操作
//		Updata_Flag = 1;
//		Fpga_Addr =  Param_Addr;
//		Fpga_Data = (uint16_t)Param_Val;
//	}

	// P06.03、P06.04只读
	if((Param_Addr != 771) || (Param_Addr != 772))
	{
		// 写参数操作
		Updata_Flag = 1;
		Fpga_Addr =  Param_Addr;
		Fpga_Data = (uint16_t)Param_Val;
	}
	else
	{   // 参数只读
		Updata_Flag = 0;
	}

//	// 写参数操作
//	Updata_Flag = 1;
//	Fpga_Addr =  Param_Addr;
//	Fpga_Data = (uint16_t)Param_Val;
	//step2: 准备发送数据



	*(ptTxbuffer) = 0x0F;
	*(ptTxbuffer + 1) = 0x05;
	*(ptTxbuffer + 2) = 0x00;

	CRC16 = Crc16((ptTxbuffer + 1),2);
	*(ptTxbuffer + 3) = (CRC16 & 0xff00)>>8;
	*(ptTxbuffer + 4) = CRC16 & 0xff;
	*(ptTxbuffer + 5) = 0x0D;
	*size = 6;




}


void UartSendHandle(ALT_16550_HANDLE_t* handle, uint16_t count)
{

	*( (volatile uint32_t*)0xff200010) = BIT_SET_MARK;
	alt_16550_fifo_write_safe(handle,&TxBuffer[0],count,true);
	while(!ALT_UART_LSR_TEMT_GET(alt_read_word(ALT_UART_LSR_ADDR(handle->location))));
	*((volatile uint32_t*)0xff200010) =  BIT_CLR_MARK;

}

//======================CRC 校验计算===================
uint16_t Crc16(uint8_t *puchMsg, uint16_t usDataLen)
{
	// high CRC byte init
	uint16_t uchCRCHi = 0xFF ;
	// low CRC byte init
	uint16_t uchCRCLo = 0xFF ;
	// CRC cycle index
	uint32_t  uIndex ;
	// transmit data buffer
	while (usDataLen--)
	{
		uIndex = uchCRCHi ^ *puchMsg++ ;   //^:按位异或
		// calc CRC
		uchCRCHi = uchCRCLo ^ auchCRCHi[uIndex] ;
		uchCRCLo = auchCRCLo[uIndex] ;
	}
//	return (uchCRCHi << 8 | uchCRCLo) ;
	return (uchCRCLo << 8 | uchCRCHi);
}

//CRC  高字节
const unsigned int auchCRCHi[] = {
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40, 0x00, 0xC1, 0x81, 0x40,
0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0, 0x80, 0x41, 0x00, 0xC1,
0x81, 0x40, 0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41,
0x00, 0xC1, 0x81, 0x40, 0x01, 0xC0, 0x80, 0x41, 0x01, 0xC0,
0x80, 0x41, 0x00, 0xC1, 0x81, 0x40
} ;

//CRC 低字节
const unsigned int auchCRCLo[] = {
0x00, 0xC0, 0xC1, 0x01, 0xC3, 0x03, 0x02, 0xC2, 0xC6, 0x06,
0x07, 0xC7, 0x05, 0xC5, 0xC4, 0x04, 0xCC, 0x0C, 0x0D, 0xCD,
0x0F, 0xCF, 0xCE, 0x0E, 0x0A, 0xCA, 0xCB, 0x0B, 0xC9, 0x09,
0x08, 0xC8, 0xD8, 0x18, 0x19, 0xD9, 0x1B, 0xDB, 0xDA, 0x1A,
0x1E, 0xDE, 0xDF, 0x1F, 0xDD, 0x1D, 0x1C, 0xDC, 0x14, 0xD4,
0xD5, 0x15, 0xD7, 0x17, 0x16, 0xD6, 0xD2, 0x12, 0x13, 0xD3,
0x11, 0xD1, 0xD0, 0x10, 0xF0, 0x30, 0x31, 0xF1, 0x33, 0xF3,
0xF2, 0x32, 0x36, 0xF6, 0xF7, 0x37, 0xF5, 0x35, 0x34, 0xF4,
0x3C, 0xFC, 0xFD, 0x3D, 0xFF, 0x3F, 0x3E, 0xFE, 0xFA, 0x3A,
0x3B, 0xFB, 0x39, 0xF9, 0xF8, 0x38, 0x28, 0xE8, 0xE9, 0x29,
0xEB, 0x2B, 0x2A, 0xEA, 0xEE, 0x2E, 0x2F, 0xEF, 0x2D, 0xED,
0xEC, 0x2C, 0xE4, 0x24, 0x25, 0xE5, 0x27, 0xE7, 0xE6, 0x26,
0x22, 0xE2, 0xE3, 0x23, 0xE1, 0x21, 0x20, 0xE0, 0xA0, 0x60,
0x61, 0xA1, 0x63, 0xA3, 0xA2, 0x62, 0x66, 0xA6, 0xA7, 0x67,
0xA5, 0x65, 0x64, 0xA4, 0x6C, 0xAC, 0xAD, 0x6D, 0xAF, 0x6F,
0x6E, 0xAE, 0xAA, 0x6A, 0x6B, 0xAB, 0x69, 0xA9, 0xA8, 0x68,
0x78, 0xB8, 0xB9, 0x79, 0xBB, 0x7B, 0x7A, 0xBA, 0xBE, 0x7E,
0x7F, 0xBF, 0x7D, 0xBD, 0xBC, 0x7C, 0xB4, 0x74, 0x75, 0xB5,
0x77, 0xB7, 0xB6, 0x76, 0x72, 0xB2, 0xB3, 0x73, 0xB1, 0x71,
0x70, 0xB0, 0x50, 0x90, 0x91, 0x51, 0x93, 0x53, 0x52, 0x92,
0x96, 0x56, 0x57, 0x97, 0x55, 0x95, 0x94, 0x54, 0x9C, 0x5C,
0x5D, 0x9D, 0x5F, 0x9F, 0x9E, 0x5E, 0x5A, 0x9A, 0x9B, 0x5B,
0x99, 0x59, 0x58, 0x98, 0x88, 0x48, 0x49, 0x89, 0x4B, 0x8B,
0x8A, 0x4A, 0x4E, 0x8E, 0x8F, 0x4F, 0x8D, 0x4D, 0x4C, 0x8C,
0x44, 0x84, 0x85, 0x45, 0x87, 0x47, 0x46, 0x86, 0x82, 0x42,
0x43, 0x83, 0x41, 0x81, 0x80, 0x40
};

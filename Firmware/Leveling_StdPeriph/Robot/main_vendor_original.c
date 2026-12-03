/**			                                                    
		   ____                    _____ _______ _____       XTARK@塔克创新
		  / __ \                  / ____|__   __|  __ \ 
		 | |  | |_ __   ___ _ __ | |       | |  | |__) |
		 | |  | | '_ \ / _ \ '_ \| |       | |  |  _  / 
		 | |__| | |_) |  __/ | | | |____   | |  | | \ \ 
		  \____/| .__/ \___|_| |_|\_____|  |_|  |_|  \_\
				| |                                     
				|_|                OpenCTR   机器人控制器
									 
  ****************************************************************************** 
  *           
  * 版权所有： XTARK@塔克创新  版权所有，盗版必究
  * 公司网站： www.xtark.cn   www.tarkbot.com
  * 淘宝店铺： https://xtark.taobao.com  
  * 塔克微信： 塔克创新（关注公众号，获取最新更新资讯）
  *           
  ******************************************************************************
  * @作  者  塔克创新团队
  * @内  容  OpenCTR H60控制器板载资源例程代码
  * 
  ******************************************************************************
  * @说  明
  *
  * 1.取消掉例程清单中的宏定义注释，即可编译对应例程，注意每次只能定义一个例程。
  * 2.每个例程都经过测试，编译下载即可查看效果。
  * 2.每个例程具有功能说明。
  * 3.引导用户使用OpenCTR控制器，一步步进行机器人编程。
  *  
  ******************************************************************************
  */

#include "stm32f4xx.h"
#include <stdio.h>
#include <math.h>   

#include "ax_sys.h"    //系统设置
#include "ax_delay.h"  //软件延时
#include "ax_led.h"    //LED灯控制
#include "ax_beep.h"   //蜂鸣器控制
#include "ax_uart1.h"  //USB调试串口
#include "ax_vin.h"    //输入电压检测
#include "ax_key.h"    //按键检测 

#include "ax_uart2.h"   //USB通信串口
#include "ax_uart3.h"   //TTL串口
#include "ax_uart4.h"   //TTL串口
#include "ax_uart5.h"   //TTL串口
#include "ax_uart6.h"   //TTL串口


#include "ax_motor.h"   //直流电机调速控制
#include "ax_encoder.h" //编码器控制
#include "ax_servo.h"   //舵机控制
#include "ax_adc.h"     //ADC电压采样
#include "ax_imu.h"     //IMU加速度陀螺仪测量
#include "ax_eeprom.h"  //EEPROM存储
#include "ax_can.h"     //EEPROM存储


//******************************************************************************
//  基础例程清单（板载资源使用）  
//  注意每次只能定义一个例程，取消掉对应宏定义注释即可
  
#define DEMO_BASE    0x01   //LED闪烁，蜂鸣器，调试串口Printf输出例程
//#define DEMO_KEY     0x02   //KEY按键检测测例程
//#define DEMO_UART    0x03   //UART功能串口通信例程
//#define DEMO_VIN     0x04   //VIN输入电压检测例程
//#define DEMO_ADC     0x05   //ADC采样检测例程
//#define DEMO_MOTOR   0x06   //电机PWM速度控制例程
//#define DEMO_ENCODER 0x07   //电机AB正交编码器例程
//#define DEMO_SERVO   0x08   //PWM舵机控制例程
//#define DEMO_IMU     0x09   //IMU加速度陀螺仪采集例程
//#define DEMO_EERPOM  0x0A   //EEPROM存储读写例程
//#define DEMO_CAN     0x0B   //CAN通信例程
			
//*******************************************************************************



/******************************************************************************
例程名称：LED闪烁，蜂鸣器鸣叫，调试串口Printf输出
例程说明：本例程演示LED控制和调试串口Printf功能
*******************************************************************************/
#ifdef DEMO_BASE
int main(void)
{
	uint8_t i=0;
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);    

	
	//软件延时初始化
	AX_DELAY_Init(); 	
	AX_LED_Init();  //LED初始化
	AX_BEEP_Init();  //蜂鸣器初始化

	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n"); //输出空格，CPUBUG
	
	//绿LED点亮0.5S
	AX_LED_Green_On();
	AX_Delayms(500);
	AX_LED_Green_Off();
	AX_Delayms(500);
	
	//红LED点亮0.5S
	AX_LED_Red_On();
	AX_Delayms(500);
	AX_LED_Red_Off();
	AX_Delayms(500);
	
	//蜂鸣器长鸣0.5S
	AX_BEEP_On();
	AX_Delayms(500);
	AX_BEEP_Off();
	AX_Delayms(1000);
	
	AX_LED_Red_On();
	
	while (1)
	{	
       //调试串口输出信息		
		printf("Printf输出测试：%d \r\n",i);
		i++;
		AX_Delayms(100);
		
		//LED反转
	    AX_LED_Green_Toggle();
	    AX_LED_Red_Toggle();
	}
}

#endif



/******************************************************************************
例程名称：KEY按键检测检测
例程说明：按键按下后，LED灯闪烁一次
*******************************************************************************/
#ifdef DEMO_KEY
int main(void)
{
	uint8_t temp;
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);    

	//软件延时初始化
	AX_DELAY_Init(); 	
	AX_LED_Init();  
	
	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n"); //输出空格，CPUBUG
	
	//初始化
	AX_KEY_Init();
	
	while (1) 
	{	
		temp = AX_KEY_Scan();
		
		if(temp == 1)
		{
			AX_LED_Red_On();  
			AX_Delayms(100);
			AX_LED_Red_Off();
		}
		AX_Delayms(10);
	}
}
#endif


/******************************************************************************
例程名称：UART功能串口通信例程
例程说明：包括UART2、UART3、UART4、UART5、UART6,多组串口测试
         通过各串口使用塔克X-Protocol协议发送数据，并开启串口中断接收数据
		 接收到的数据通过USB调试串口打印显示
		 UART3、UART4、UART5、UART6 TTL串口，可以将发送接收引脚短接，实现自发自收操作，快速测试
         UART2需要使用塔克串口调试助手调试，支持塔克X-Protocol协议
*******************************************************************************/
#ifdef DEMO_UART
int main(void)
{	
	int16_t tmp1,tmp2;
	uint8_t comdata[32];
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);    
	
	//软件延时初始化
	AX_DELAY_Init(); 	
	AX_LED_Init();  

	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n"); //输出空格，CPUBUG
	
	//串口初始化
    AX_UART2_Init(115200);
	AX_UART3_Init(115200);
	AX_UART4_Init(115200);
	AX_UART5_Init(115200);
	AX_UART6_Init(115200);
	
	while (1)
	{			
		//组织数据，通过串口发送数据
        tmp1 += 1;
		comdata[0] = (u8)( tmp1 >> 8 );  
		comdata[1] = (u8)( tmp1 );
		
		tmp2 = 1000;
		comdata[2] = (u8)( tmp2 >> 8 );
		comdata[3] = (u8)( tmp2 );
	 
		//串口发送数据
		AX_UART2_SendPacket(comdata, 4, 0x12);
		AX_UART3_SendPacket(comdata, 4, 0x13);
		AX_UART4_SendPacket(comdata, 4, 0x14);
		AX_UART5_SendPacket(comdata, 4, 0x15);
		AX_UART6_SendPacket(comdata, 4, 0x15);
		
		//检测是否接收到数据，并通过调试串口输出前4个数据
		if(AX_UART2_GetData(comdata))
		{
			printf("UART2 ID:%d  Data:%d %d %d %d \r\n",comdata[0],comdata[1],comdata[2],comdata[3],comdata[4]);		
		}
		
		if(AX_UART3_GetData(comdata))
		{
			printf("UART3 ID:%d  Data:%d %d %d %d \r\n",comdata[0],comdata[1],comdata[2],comdata[3],comdata[4]);		
		}
		
		if(AX_UART4_GetData(comdata))
		{
			printf("UART4 ID:%d  Data:%d %d %d %d \r\n",comdata[0],comdata[1],comdata[2],comdata[3],comdata[4]);		
		}
		
		if(AX_UART5_GetData(comdata))
		{
			printf("UART5 ID:%d  Data:%d %d %d %d \r\n",comdata[0],comdata[1],comdata[2],comdata[3],comdata[4]);		
		}
		
		if(AX_UART6_GetData(comdata))
		{
			printf("UART6 ID:%d  Data:%d %d %d %d \r\n",comdata[0],comdata[1],comdata[2],comdata[3],comdata[4]);		
		}
		
		AX_Delayms(200);	
	}
}
#endif


/******************************************************************************
例程名称：VIN输入电压检测
例程说明：串口循环输出采集到的电压值
*******************************************************************************/
#ifdef DEMO_VIN
int main(void)
{
	uint16_t vol;
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);    

	//软件延时初始化
	AX_DELAY_Init(); 	
	AX_LED_Init();  //LED初始化
	
	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n"); //输出空格，CPUBUG
	
	//VIN检测初始化
	AX_VIN_Init();
	
	//提示信息
	printf("*循环采集VIN输入口电压值\r\n");
	
	while (1) 
	{	
		//每100MS输出一次电池电压值
		vol = AX_VIN_GetVol_X100();
		printf("*VIN电压：%d(0.01V)\r\n",vol );	
		AX_Delayms(100);
		AX_LED_Green_Toggle();
	}
}
#endif


/******************************************************************************
例程名称：ADC电压检测，扩展接口PC2、3、4、5
例程说明：检测四个通道电压值和芯片内部温度传感器数值
*******************************************************************************/
#ifdef DEMO_ADC
int main(void)
{
	int16_t  temp;
	uint16_t vol[4];
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);    

	//软件延时初始化
	AX_DELAY_Init(); 	
	AX_LED_Init();  //LED初始化
	
	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n"); //输出空格，CPUBUG
	
	//ADC检测初始化
	AX_ADC_Init();
	
	//提示信息
	printf("*循环采集ADC电压值和温度值\r\n");
	
	while (1) 
	{	
		//ADC电压采样
		vol[0] = AX_ADC_GetVol_X1000(AX_ADC_C2);
		vol[1] = AX_ADC_GetVol_X1000(AX_ADC_C3);
		vol[2] = AX_ADC_GetVol_X1000(AX_ADC_C4);
		vol[3] = AX_ADC_GetVol_X1000(AX_ADC_C5);
		
		//芯片内部温度采样
		temp = AX_ADC_GetICTemp_X100();
		
		//打印输出
		printf("ADC C2:%4d C3:%4d C4:%4d C5:%4d TEMP:%4d \r\n",vol[0],vol[1],vol[2],vol[3],temp);	
		
		//延时
		AX_Delayms(200);
		AX_LED_Green_Toggle();
	}
}
#endif



/******************************************************************************
例程名称：直流电机PWM调速控制
例程说明：控制电机变速正转和变速反转交替运行
操作说明：电机可连接任意电机接口，可以看到电机做间隔的增速正转和反转
*******************************************************************************/
#ifdef DEMO_MOTOR
int main(void)
{
	uint16_t temp;
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);  
		
	//软件延时初始化
	AX_DELAY_Init(); 	
    AX_LED_Init();  
	
	//初始化
	AX_MOTOR_AB_Init();  //设置电机控制PWM频率为20K 
	AX_MOTOR_CD_Init();  //设置电机控制PWM频率为20K 

	while (1) 
	{	
		//控制电机转动
		for(temp=0; temp<=4200; temp++)
		{
			AX_MOTOR_A_SetSpeed(temp); 
			AX_MOTOR_B_SetSpeed(temp); 
			AX_MOTOR_C_SetSpeed(temp);
			AX_MOTOR_D_SetSpeed(temp); 			
			AX_Delayms(2);
		}
		AX_MOTOR_A_SetSpeed(0); 
		AX_MOTOR_B_SetSpeed(0);
		AX_MOTOR_C_SetSpeed(0); 	
		AX_MOTOR_D_SetSpeed(0); 					
		AX_Delayms(1000);
		
		//控制电机反向转动
		for(temp=0; temp<=4200; temp++)
		{
			AX_MOTOR_A_SetSpeed(-temp); 
			AX_MOTOR_B_SetSpeed(-temp); 
			AX_MOTOR_C_SetSpeed(-temp); 
			AX_MOTOR_D_SetSpeed(-temp); 			
			AX_Delayms(2);
		}
		AX_MOTOR_A_SetSpeed(0); 
		AX_MOTOR_B_SetSpeed(0);
		AX_MOTOR_C_SetSpeed(0); 	
		AX_MOTOR_D_SetSpeed(0); 					
		AX_Delayms(1000);
	}
}	
#endif


/******************************************************************************
例程名称：正交AB编码器例程
例程说明：300ms采样4路编码器数值并串口输出显示，
操作说明：4路编码器均可用，连接编码器后，即可手动转动电机观察串口输出值变化
*******************************************************************************/
#ifdef DEMO_ENCODER
int main(void)
{	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);  
	
	//软件延时初始化
	AX_DELAY_Init(); 	
    AX_LED_Init();  
	
	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n"); //输出空格，CPUBUG

	//正交编码器初始化
    AX_ENCODER_A_Init();  
	AX_ENCODER_B_Init();  
	AX_ENCODER_C_Init();  
	AX_ENCODER_D_Init();  

	//提示信息
	printf("正交编码器测试\r\n");

	while (1) 
	{		
		printf("*A:%5d B:%5d C:%5d D:%5d  \r\n",AX_ENCODER_A_GetCounter() , AX_ENCODER_B_GetCounter(),AX_ENCODER_C_GetCounter() , AX_ENCODER_D_GetCounter());  
		AX_Delayms(300);
	}
}	
#endif



/******************************************************************************
例程名称：舵机控制例程
例程说明：控制舵机-60度、0度、60度间隔运动
操作说明：可在舵机接口中任意一路插入舵机，舵机即可循环60°、90°、120°运动，
          如果插入多路舵机，或舵机负载扭矩大，请注意电源供电能力
*******************************************************************************/
#ifdef DEMO_SERVO
int main(void)
{
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);  
	
	//初始化
	AX_SERVO_S1234_Init();
	AX_SERVO_S5_Init();
	AX_SERVO_S6_Init();
	
	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n"); //输出空格，CPUBUG
			
	//软件延时初始化
	AX_DELAY_Init();
    AX_LED_Init();
	
	while (1) 
	{		
		printf("*-60度...... \r\n");		
		AX_SERVO_S1_SetAngle(-600);
		AX_SERVO_S2_SetAngle(-600);
		AX_SERVO_S3_SetAngle(-600);
		AX_SERVO_S4_SetAngle(-600);
		AX_SERVO_S5_SetAngle(-600);
		AX_SERVO_S6_SetAngle(-600);
		AX_Delayms(1000);
		
		printf("*0度...... \r\n");
		AX_SERVO_S1_SetAngle(0);
		AX_SERVO_S2_SetAngle(0); 
		AX_SERVO_S3_SetAngle(0);
		AX_SERVO_S4_SetAngle(0);
		AX_SERVO_S5_SetAngle(0);
		AX_SERVO_S6_SetAngle(0);
		AX_Delayms(1000);
		
		printf("*60度...... \r\n");
		AX_SERVO_S1_SetAngle(600);
		AX_SERVO_S2_SetAngle(600);
		AX_SERVO_S3_SetAngle(600);
		AX_SERVO_S4_SetAngle(600);
		AX_SERVO_S5_SetAngle(600);
		AX_SERVO_S6_SetAngle(600);
		AX_Delayms(1000);
	}
}	
#endif



/******************************************************************************
例程名称：读取IMU数据并输出
例程说明：读取IMU数据，通过串口Printf输出
操作说明：串口输出三轴加速度，三轴陀螺仪，温度数据，转动控制器，观察数据变化
         使用我们的X-PrintfScope软件，可以观察到波形数据
*******************************************************************************/
#ifdef DEMO_IMU
int main(void)
{
	int16_t ax_acc[3],ax_gyro[3],tmp; //IMU数据
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);    

	//软件延时初始化
	AX_DELAY_Init(); 	
	AX_LED_Init();  //LED初始化

	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n"); //输出空格，CPUBUG
	
	//IMU初始化  
	AX_IMU_Init();    

	while (1)
	{	
		//更新陀螺仪、加速度、温度数据
		AX_IMU_GetAccData(ax_acc);    //读取三轴加速度数据
		AX_IMU_GetGyroData(ax_gyro);  //读取三轴陀螺仪数据
        AX_IMU_GetTempData(&tmp);	  //读取温度传感器数据

		//调试串口输出信息
		printf("@%d %d %d %d %d %d %d\r\n",
		ax_acc[0],ax_acc[1],ax_acc[2],ax_gyro[0],ax_gyro[1],ax_gyro[2],tmp);		
		
		AX_Delayms(100);
		AX_LED_Green_Toggle();
	}
}
#endif


/******************************************************************************
例程名称：EEPROM存储例程
例程说明：实现EEPROM芯片EEPROM的数据写入和读取
*******************************************************************************/
#ifdef DEMO_EEPROM
int main(void)
{	
	uint8_t tmp[3];
	uint8_t str[]={"OpenCTR H60 EEPROM TEST"};
	uint8_t str1[sizeof(str)];
	
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);  
		
	//软件延时初始化
	AX_DELAY_Init(); 	
    AX_LED_Init();  
	
	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n");      //输出空格，CPUBUG	
	
	AX_EEPROM_Init();
	
	
	//单字节读写测试
	printf("*单字节读写测试\r\n");
    AX_EEPROM_WriteOneByte(10, 10);    //地址10 写入10
	AX_EEPROM_WriteOneByte(11, 20);    //地址11 写入20 
	AX_EEPROM_WriteOneByte(12, 30);    //地址12 写入30
    tmp[0] = AX_EEPROM_ReadOneByte(10); //从地址10读出数据
    tmp[1] = AX_EEPROM_ReadOneByte(11); //从地址11读出数据
    tmp[2] = AX_EEPROM_ReadOneByte(12); //从地址12读出数据
	
	printf("*地址10 11 12 写入数据：10 20 30\r\n");
	printf("*地址10 11 12 读出数据：%d %d %d\r\n\r\n", tmp[0], tmp[1], tmp[2]);	
	
	
	//X-API测试：连续读写测试
	printf("*连续读写测试\r\n");	
	AX_EEPROM_Write(20, str,  sizeof(str));  //地址0 写入 str
	AX_EEPROM_Read(20, str1,  sizeof(str)); 	 //地址0 读出数据到 str1
	
	printf("*地址20 写入数据：%s\r\n",str);		
	printf("*地址20 读出数据：%s\r\n",str1); 	
	
	
	while (1)
	{
		//发送数据
		AX_LED_Green_On();
		AX_Delayms(100);
		AX_LED_Green_Off();
		AX_Delayms(400);	
	}
	
}
#endif


/******************************************************************************
例程名称：CAN接口通信例程
例程说明：此串口为CAN通信例程，需要两块控制板和CAN分析仪进行测试
*******************************************************************************/
#ifdef DEMO_CAN
int main(void)
{	
	u8 i=0;
	u8 can_sendbuf[8],can_revbuf[8];
	
	//设置中断优先级分组
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);  
		
	//软件延时初始化
	AX_DELAY_Init(); 	
    AX_LED_Init();  
	
	//调试串口初始化
	AX_UART1_Init(115200); //调试串口
	printf("  \r\n");      //输出空格，CPUBUG	

	//CAN初始化，正常模式，波特率500Kbps 
	AX_CAN_Init(CAN_SJW_1tq,CAN_BS2_2tq,CAN_BS1_4tq,6,CAN_Mode_Normal);
	
	//初始化发送数据
	for(i=0;i<8;i++)
	{
		can_sendbuf[i] = 0; //填充发送缓冲区
	}
	
	while (1)
	{
		//发送数据
		can_sendbuf[0]++;		
		AX_CAN_SendMsg(can_sendbuf,8); //发送8个字节
		AX_LED_Green_Toggle();
		
		//接收数据
		if(AX_CAN_RecvMsg(can_revbuf) != 0)
		{
			printf("RX：");
			
			for(i=0;i<8;i++)
			printf("%d ",can_revbuf[i]);
			
			printf("\r\n");
			
			AX_LED_Red_Toggle();		
		}
		else
		{
			AX_LED_Red_Off();	
		}
		
		
		AX_Delayms(100);		
	}
}

#endif


/******************* (C) 版权 2026 XTARK *******************************/

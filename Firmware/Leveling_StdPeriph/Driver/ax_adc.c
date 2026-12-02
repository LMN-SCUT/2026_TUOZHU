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
  * @内  容  ADC电压检测（扩展接口PC2-PC5）
  *
  ******************************************************************************
  * @说  明
  *
  * 1.使用ADC1电压采样，ADC引脚为扩展接口PC2-PC5
  * 2.
  * 
  ******************************************************************************
  */

#include "ax_adc.h"

/**
  * @简  述  ADC电压检测初始化
  * @参  数  无
  * @返回值  无
  */
void AX_ADC_Init(void)
{
	
	GPIO_InitTypeDef GPIO_InitStructure;
	ADC_CommonInitTypeDef ADC_CommonInitStructure;
	ADC_InitTypeDef ADC_InitStructure;

    //使能ADC和GPIO时钟
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1, ENABLE); 

    //配置引脚
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2 | GPIO_Pin_3 | GPIO_Pin_4 | GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

	RCC_APB2PeriphResetCmd(RCC_APB2Periph_ADC1,ENABLE);	 
	RCC_APB2PeriphResetCmd(RCC_APB2Periph_ADC1,DISABLE);
	
	//使能内部温度传感器
	ADC_TempSensorVrefintCmd(ENABLE);
	
    ADC_CommonInitStructure.ADC_Mode = ADC_Mode_Independent;
    ADC_CommonInitStructure.ADC_TwoSamplingDelay = ADC_TwoSamplingDelay_5Cycles;
    ADC_CommonInitStructure.ADC_DMAAccessMode = ADC_DMAAccessMode_Disabled;
    ADC_CommonInitStructure.ADC_Prescaler = ADC_Prescaler_Div4;
    ADC_CommonInit(&ADC_CommonInitStructure);
	
    //配置ADC
    ADC_InitStructure.ADC_Resolution = ADC_Resolution_12b;
    ADC_InitStructure.ADC_ScanConvMode = DISABLE;	
    ADC_InitStructure.ADC_ContinuousConvMode = DISABLE;
    ADC_InitStructure.ADC_ExternalTrigConvEdge = ADC_ExternalTrigConvEdge_None;
    ADC_InitStructure.ADC_DataAlign = ADC_DataAlign_Right;	
    ADC_InitStructure.ADC_NbrOfConversion = 1; 
    ADC_Init(ADC1, &ADC_InitStructure);

    //使能ADC
    ADC_Cmd(ADC1, ENABLE);	
}

/**
  * @简  述  获得ADC转换电压值，结果为扩大1000倍的正整数
  * @参  数  ch 转换通道 
  *          AX_ADC_C2、AX_ADC_C3、AX_ADC_C4、AX_ADC_C5      
  * @返回值  电压值扩大1000倍，例如0~3300, 0~3.3V			
  */
uint16_t AX_ADC_GetVol_X1000(uint8_t ch)
{ 
	//设置指定ADC的规则组通道，设置它们的转化顺序和采样时间 
    ADC_RegularChannelConfig(ADC1, ch, 1, ADC_SampleTime_480Cycles); 
         
	//使能指定的ADC1的, 软件转换启动功能 
    ADC_SoftwareStartConv(ADC1);  
	
    //等待转换结束 
    while(!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC ));
	
    //返回最近一次ADC1规则组的转换结果 
    return (uint16_t)((ADC_GetConversionValue(ADC1)*3300)/4095);  
}

/**
  * @简  述  获得单次IC内部温度传感器温度值
  * @参  数  
  * @返回值  实际温度值扩大100倍		
  */
int16_t AX_ADC_GetICTemp_X100(void) 
{
 	int16_t result;
	double temperate;
	
    //设置指定ADC的规则组通道，设置它们的转化顺序和采样时间 
    ADC_RegularChannelConfig(ADC1, ADC_Channel_TempSensor, 1, ADC_SampleTime_480Cycles); 
         
	//使能指定的ADC1的, 软件转换启动功能 
    ADC_SoftwareStartConv(ADC1);  
    
	//等待转换结束 
    while(!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC ));

	//保存温度传感器的电压值
	temperate=((float)(ADC_GetConversionValue(ADC1)))*(3.3/4096);   
	
	//计算出当前温度值X100	
	result = 100*((temperate-0.76)/0.0025 + 25);		

	return result;

}



/******************* (C) 版权 2026 XTARK **************************************/

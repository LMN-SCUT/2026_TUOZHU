/**			                                                    
		   ____                    _____ _______ _____       XTARK@Ëş¿Ë´´ĞÂ
		  / __ \                  / ____|__   __|  __ \ 
		 | |  | |_ __   ___ _ __ | |       | |  | |__) |
		 | |  | | '_ \ / _ \ '_ \| |       | |  |  _  / 
		 | |__| | |_) |  __/ | | | |____   | |  | | \ \ 
		  \____/| .__/ \___|_| |_|\_____|  |_|  |_|  \_\
				| |                                     
				|_|                OpenCTR   »úÆ÷ÈË¿ØÖÆÆ÷
									 
  ****************************************************************************** 
  *           
  * °æÈ¨ËùÓĞ£º XTARK@Ëş¿Ë´´ĞÂ  °æÈ¨ËùÓĞ£¬µÁ°æ±Ø¾¿
  * ¹«Ë¾ÍøÕ¾£º www.xtark.cn   www.tarkbot.com
  * ÌÔ±¦µêÆÌ£º https://xtark.taobao.com  
  * Ëş¿ËÎ¢ĞÅ£º Ëş¿Ë´´ĞÂ£¨¹Ø×¢¹«ÖÚºÅ£¬»ñÈ¡×îĞÂ¸üĞÂ×ÊÑ¶£©
  *      
  ******************************************************************************
  * @×÷  Õß  Ëş¿Ë´´ĞÂÍÅ¶Ó
  * @ÄÚ  Èİ  USBÍ¨ĞÅ´®¿Ú2
  *
  ******************************************************************************
  * @Ëµ  Ã÷
  *
  * 1.¿ÉÒÔÊ¹ÓÃ¾ßÓĞX-ProtocolĞ­Òé½øĞĞÊı¾İ·¢ËÍ¡£
  * 2.¿ªÆôUARTµÄ´®¿ÚÊı¾İ½ÓÊÕ¹¦ÄÜ£¬Ê¹ÓÃÖĞ¶Ï·½Ê½£¬X-ProtocolĞ­ÒéÍ¨ĞÅ
  * 3.¿ÉÍ¨¹ıAX_UARTx_GetRxData()º¯ÊıÅĞ¶ÏÊÇ·ñÓĞÊı¾İ½ÓÊÕ
  *
  * X-ProtocolĞ­Òé½éÉÜ£¨±äÖ¡³¤£©
  * Ö¡¶¨Òå£ºAA 55 | 0B  | 01  | 03 E8 FC 18 00 0A | 14
  *        Ö¡Í·   Ö¡³¤   Ö¡Âë  Êı¾İ                Ğ£ÑéºÍ
  * Ö¡  Í·£ºË«Ö¡Í·£¬¿¹¸ÉÈÅÇ¿
  * Ö¡  ³¤£º¸ù¾İÊı¾İ³¤¶ÈÉè¶¨
  * Ö¡  Âë£ºÓÃ»§¸ù¾İ¹¦ÄÜÉè¶¨£¬±êÊ¶Ö¡µÄÎ¨Ò»ĞÔ
  * Êı  ¾İ£º¸ßÎ»ÔÚÇ°£¬³¤¶È¿É±ä£¬ÄÚÈİ×ÔÓÉ×éºÏ8Î»£¬16Î»£¬32Î»Êı¾İ
  * Ğ£ÑéºÍ£ºÇ°ÃæÊı¾İÀÛ¼ÓºÍµÄµÍ8Î»
  * Ö¡Ê¾Àı£º( AA 55 0B 01 03 E8 FC 18 00 0A 14 ) ÄÚÈİ£º1000£¬-1000,10,
  * 
  ******************************************************************************
  */

#include "ax_uart2.h"
#include <stdio.h>

static uint8_t uart2_flag_rx_ok = 0; //½ÓÊÕ³É¹¦±êÖ¾
static uint8_t uart2_rx_con=0;       //½ÓÊÕ¼ÆÊıÆ÷
static uint8_t uart2_rx_checksum;    //Ö¡Í·²¿·ÖĞ£ÑéºÍ
static uint8_t uart2_rx_buf[40];     //½ÓÊÕ»º³å£¬Êı¾İÄÚÈİĞ¡ÓÚµÈÓÚ32Byte
static uint8_t uart2_tx_buf[40];     //·¢ËÍ»º³å

/**
  * @¼ò  Êö  UART   ´®¿Ú³õÊ¼»¯
  * @²Î  Êı  baud£º ²¨ÌØÂÊÉèÖÃ
  * @·µ»ØÖµ	 ÎŞ
  */
void AX_UART2_Init(uint32_t baud)
{

	GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
	NVIC_InitTypeDef  NVIC_InitStructure;

	/* ´®¿ÚUSARTÅäÖÃ */
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOD,ENABLE);
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2,ENABLE);
	
	//USART¶ÔÓ¦Òı½Å¸´ÓÃÓ³Éä
	GPIO_PinAFConfig(GPIOD,GPIO_PinSource5,GPIO_AF_USART2);
	GPIO_PinAFConfig(GPIOD,GPIO_PinSource6,GPIO_AF_USART2); 

	//USART ¶Ë¿ÚÅäÖÃ
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5 | GPIO_Pin_6;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;	
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP; 
	GPIO_Init(GPIOD,&GPIO_InitStructure); 

	//USART²ÎÊıÅäÖÃ
	USART_InitStructure.USART_BaudRate = baud;    //²¨ÌØÂÊ
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
	USART_Init(USART2, &USART_InitStructure);

	//USARTÊ¹ÄÜ
	USART_Cmd(USART2, ENABLE); 
	
	//¿ªÆô´®¿Ú½ÓÊÕÖĞ¶Ï
	USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);//¿ªÆôÏà¹ØÖĞ¶Ï
	
    //USART NVIC ÅäÖÃ
    NVIC_InitStructure.NVIC_IRQChannel = USART2_IRQn;//´®¿Ú1ÖĞ¶ÏÍ¨µÀ
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=1;//ÇÀÕ¼ÓÅÏÈ¼¶
	NVIC_InitStructure.NVIC_IRQChannelSubPriority =1;		//×ÓÓÅÏÈ¼¶
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;			//IRQÍ¨µÀÊ¹ÄÜ
	NVIC_Init(&NVIC_InitStructure);	//¸ù¾İÖ¸¶¨µÄ²ÎÊı³õÊ¼»¯VIC¼Ä´æÆ÷	
	
}

/**
  * @¼ò  Êö  UART ´®¿ÚÖĞ¶Ï·şÎñº¯Êı
  * @²Î  Êı  ÎŞ 
  * @·µ»ØÖµ  ÎŞ
  */
/* åŸå§‹å­—èŠ‚ç¯å½¢ç¼“å†²ï¼ˆæ–‡æœ¬åè®®ç”¨ï¼Œä¸å½±å“ X-Protocolï¼‰ */
#define UART2_RAW_SIZE     512
static uint8_t  uart2_raw_buf[UART2_RAW_SIZE];
static volatile uint16_t uart2_raw_wr = 0;
static volatile uint16_t uart2_raw_rd = 0;

uint8_t AX_UART2_RawGet(uint8_t *pb)
{
    if (uart2_raw_rd == uart2_raw_wr) return 0;
    *pb = uart2_raw_buf[uart2_raw_rd];
    uart2_raw_rd = (uint16_t)((uart2_raw_rd + 1) % UART2_RAW_SIZE);
    return 1;
}

void AX_UART2_RawClear(void)
{
    uart2_raw_rd = uart2_raw_wr;
}

void USART2_IRQHandler(void)
{
	uint8_t Res;
	
	if(USART_GetITStatus(USART2, USART_IT_RXNE) != RESET)  //½ÓÊÕÖĞ¶Ï
	{
		Res =USART_ReceiveData(USART2);	
		{
			uint16_t nxt2 = (uint16_t)((uart2_raw_wr + 1) % UART2_RAW_SIZE);
			if (nxt2 != uart2_raw_rd)
			{
				uart2_raw_buf[uart2_raw_wr] = Res;
				uart2_raw_wr = nxt2;
			}
		}
		
		if(uart2_rx_con < 3)    //==½ÓÊÕÖ¡Í· + ³¤¶È
		{
			if(uart2_rx_con == 0)  //½ÓÊÕÖ¡Í·1 0xAA
			{
				if(Res == 0xAA)
				{
					uart2_rx_buf[0] = Res;
					uart2_rx_con = 1;					
				}
				else
				{
					
				}
			}else if(uart2_rx_con == 1) //½ÓÊÕÖ¡Í·2 0x55
			{
				if(Res == 0x55)
				{
					uart2_rx_buf[1] = Res;
					uart2_rx_con = 2;
				}
				else
				{
					uart2_rx_con = 0;						
				}				
			}
			else  //½ÓÊÕÊı¾İ³¤¶È
			{
				uart2_rx_buf[2] = Res;
				uart2_rx_con = 3;
				uart2_rx_checksum = (0xAA+0x55) + Res;	//¼ÆËãĞ£ÑéºÍ
			}
		}
		else    //==½ÓÊÕÊı¾İ
		{
			if(uart2_rx_con < (uart2_rx_buf[2]-1) )
			{
				uart2_rx_buf[uart2_rx_con] = Res;
				uart2_rx_con++;
				uart2_rx_checksum = uart2_rx_checksum + Res;					
			}
			else    //ÅĞ¶Ï×îºó1Î»
			{
				//½ÓÊÕÍê³É£¬»Ö¸´³õÊ¼×´Ì¬
				uart2_rx_con = 0;	
				
				//Êı¾İĞ£Ñé
				if( Res == uart2_rx_checksum )  //Ğ£ÑéÕıÈ·
				{	
					//´Ë´¦½øĞĞÊı¾İ½âÎö
					uart2_flag_rx_ok = 1;			
				}
			}
		}
		
    USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);
	} 
}

/**
  * @¼ò  Êö  »ñÈ¡½ÓÊÕµÄÊı¾İ
  * @²Î  Êı  *pbuf£º½ÓÊÕÊı¾İÖ¸Õë,µÚ1¸ö×Ö½ÚÎªÖ¡±àÂë£¬ºóÃæÎªÊı¾İ
  * @·µ»ØÖµ	 0-ÎŞÊı¾İ½ÓÊÕ£¬other-ĞèÒª¶ÁÈ¡µÄÊı¾İ×Ö½Ú¸öÊı
  */
uint8_t AX_UART2_GetData(uint8_t *pbuf)
{
	uint8_t cnt,i;
	
	if(uart2_flag_rx_ok != 0)
	{
		cnt = uart2_rx_buf[2]-4;
		
		for(i=0; i<cnt; i++)
		{
			*(pbuf+i) = uart2_rx_buf[3+i];
		}
		
		uart2_flag_rx_ok = 0;
		return cnt;
	}
	else
	{
		return 0;
	}	
}

/**
  * @¼ò  Êö  UART ·¢ËÍÊı¾İ£¨X-ProtocolĞ­Òé£©
  * @²Î  Êı  *pbuf£º·¢ËÍÊı¾İÖ¸Õë
  *          len£º·¢ËÍÊı¾İ³¤¶È¸öÊı£¬¡Ü27 (32-5)
  *          num£ºÖ¡ºÅ£¬Ö¡±àÂë
  * @·µ»ØÖµ	 ÎŞ
  */
void AX_UART2_SendPacket(uint8_t *pbuf, uint8_t len, uint8_t num)
{
	uint8_t i,cnt;	
  uint8_t tx_checksum = 0;//·¢ËÍĞ£ÑéºÍ
	
	if(len <= 32)
	{
		/******»ñÈ¡Êı¾İ******/
		uart2_tx_buf[0] = 0xAA;    //Ö¡Í·
		uart2_tx_buf[1] = 0x55;    //
		uart2_tx_buf[2] = len+5;  //¸ù¾İÊä³ö³¤¶È¼ÆËãÖ¡³¤¶È
		uart2_tx_buf[3] = num;    //Ö¡±àÂë
		
		for(i=0; i<len; i++)
		{
			uart2_tx_buf[4+i] = *(pbuf+i);
		}
		
		/******¼ÆËãĞ£ÑéºÍ******/	
		cnt = 4+len;
		for(i=0; i<cnt; i++)
		{
			tx_checksum = tx_checksum + uart2_tx_buf[i];
		}
		uart2_tx_buf[i] = tx_checksum;
		
		
		/******·¢ËÍÊı¾İ******/	
		cnt = 5+len;
		
		//²éÑ¯´«Êä·½Ê½
		for(i=0; i<cnt; i++)
		{
			USART_SendData(USART2, uart2_tx_buf[i]);
			while(USART_GetFlagStatus(USART2,USART_FLAG_TC) != SET);
		}
	}
}



/******************* (C) °æÈ¨ 2026 XTARK **************************************/

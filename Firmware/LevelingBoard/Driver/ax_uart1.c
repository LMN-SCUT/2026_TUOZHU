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
  * @ÄÚ  Èİ  USBµ÷ÊÔ´®¿Ú1
  *
  ******************************************************************************
  * @Ëµ  Ã÷
  *
  * 1.USB´®¿ÚÍ¨ĞÅ£¬printfº¯ÊıÒÑ¶¨Ïòµ½¸Ã´®¿Ú£¬¿ÉÒÔÊä³öµ÷ÊÔĞÅÏ¢
  * 2.¿ÉÒÔÊ¹ÓÃ¾ßÓĞX-ProtocolĞ­Òé½øĞĞÊı¾İ·¢ËÍ¡£
  * 3.¿ªÆôUARTµÄ´®¿ÚÊı¾İ½ÓÊÕ¹¦ÄÜ£¬Ê¹ÓÃÖĞ¶Ï·½Ê½£¬X-ProtocolĞ­ÒéÍ¨ĞÅ
  * 4.¿ÉÍ¨¹ıAX_UART1_GetRxData()º¯ÊıÅĞ¶ÏÊÇ·ñÓĞÊı¾İ½ÓÊÕ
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

#include "ax_uart1.h"
#include <stdio.h>

static uint8_t uart1_flag_rx_ok = 0; //½ÓÊÕ³É¹¦±êÖ¾
static uint8_t uart1_rx_con=0;       //½ÓÊÕ¼ÆÊıÆ÷
static uint8_t uart1_rx_checksum;    //Ö¡Í·²¿·ÖĞ£ÑéºÍ
static uint8_t uart1_rx_buf[40];     //½ÓÊÕ»º³å£¬Êı¾İÄÚÈİĞ¡ÓÚµÈÓÚ32Byte
static uint8_t uart1_tx_buf[40];     //·¢ËÍ»º³å

/**
  * @¼ò  Êö  UART ´®¿Ú³õÊ¼»¯
  * @²Î  Êı  baud£º ²¨ÌØÂÊÉèÖÃ
  * @·µ»ØÖµ	 ÎŞ
  */
void AX_UART1_Init(uint32_t baud)
{

	GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
	NVIC_InitTypeDef  NVIC_InitStructure;


	/* ´®¿Ú USART1ÅäÖÃ */
	//´ò¿ªGPIOºÍUSART²¿¼şµÄÊ±ÖÓ
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA,ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_USART1,ENABLE);
	
	//USART1¶ÔÓ¦Òı½Å¸´ÓÃÓ³Éä
	GPIO_PinAFConfig(GPIOA,GPIO_PinSource9,GPIO_AF_USART1);
	GPIO_PinAFConfig(GPIOA,GPIO_PinSource10,GPIO_AF_USART1); 

	//USART1 ¶Ë¿ÚÅäÖÃ
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9 | GPIO_Pin_10;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;	
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP; 
	GPIO_Init(GPIOA,&GPIO_InitStructure); 

	//USART1²ÎÊıÅäÖÃ
	USART_InitStructure.USART_BaudRate = baud;    //²¨ÌØÂÊ
	USART_InitStructure.USART_WordLength = USART_WordLength_8b;
	USART_InitStructure.USART_StopBits = USART_StopBits_1;
	USART_InitStructure.USART_Parity = USART_Parity_No;
	USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
	USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
	USART_Init(USART1, &USART_InitStructure);

	//Ê¹ÄÜ USART£¬ ÅäÖÃÍê±Ï
	USART_Cmd(USART1, ENABLE); 
	
	//¹æ±ÜµÚÒ»¸ö×Ö·û²»ÄÜÊä³öµÄBUG
	USART_ClearFlag(USART1, USART_FLAG_TC);
	
	//¿ªÆô´®¿Ú½ÓÊÕÖĞ¶Ï
	USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);//¿ªÆôÏà¹ØÖĞ¶Ï
	
    //USART NVIC ÅäÖÃ
    NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;//´®¿Ú1ÖĞ¶ÏÍ¨µÀ
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority=1;//ÇÀÕ¼ÓÅÏÈ¼¶
	NVIC_InitStructure.NVIC_IRQChannelSubPriority =1;		//×ÓÓÅÏÈ¼¶
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;			//IRQÍ¨µÀÊ¹ÄÜ
	NVIC_Init(&NVIC_InitStructure);	//¸ù¾İÖ¸¶¨µÄ²ÎÊı³õÊ¼»¯VIC¼Ä´æÆ÷	
	
}

/**
  * @¼ò  Êö  DBUART ´®¿ÚÖĞ¶Ï·şÎñº¯Êı
  * @²Î  Êı  ÎŞ 
  * @·µ»ØÖµ  ÎŞ
  */
/* ================================================================
 *  åŸå§‹å­—èŠ‚ç¯å½¢ç¼“å†²
 *  å‚å•†åŸæœ¬åªè§£æ 0xAA 0x55 ç§æœ‰å¸§ï¼Œæ™®é€šæ–‡æœ¬å­—èŠ‚ä¼šè¢«ä¸¢æ‰ã€‚
 *  è¿™é‡ŒæŠŠæ¯ä¸ªæ”¶åˆ°çš„å­—èŠ‚å¦å­˜ä¸€ä»½ï¼Œä¾›æ–‡æœ¬åè®®ï¼ˆå¦‚ CMD,...ï¼‰ä½¿ç”¨ã€‚
 *  ä¸å½±å“åŸæœ‰ X-Protocol è§£æã€‚
 * ================================================================ */
#define UART1_RAW_SIZE     512
static uint8_t  uart1_raw_buf[UART1_RAW_SIZE];
static volatile uint16_t uart1_raw_wr = 0;
static volatile uint16_t uart1_raw_rd = 0;

/* å–ä¸€ä¸ªåŸå§‹å­—èŠ‚ï¼Œæ²¡æœ‰åˆ™è¿”å› 0 */
uint8_t AX_UART1_RawGet(uint8_t *pb)
{
    if (uart1_raw_rd == uart1_raw_wr) return 0;
    *pb = uart1_raw_buf[uart1_raw_rd];
    uart1_raw_rd = (uint16_t)((uart1_raw_rd + 1) % UART1_RAW_SIZE);
    return 1;
}

/* æ¸…ç©ºåŸå§‹ç¼“å†² */
void AX_UART1_RawClear(void)
{
    uart1_raw_rd = uart1_raw_wr;
}

void USART1_IRQHandler(void)
{
	uint8_t Res;
	
	if(USART_GetITStatus(USART1, USART_IT_RXNE) != RESET)  //½ÓÊÕÖĞ¶Ï
	{
		Res =USART_ReceiveData(USART1);	
		/* åŸå§‹å­—èŠ‚å…¥ç¯å½¢ç¼“å†² */
		{
			uint16_t nxt = (uint16_t)((uart1_raw_wr + 1) % UART1_RAW_SIZE);
			if (nxt != uart1_raw_rd)
			{
				uart1_raw_buf[uart1_raw_wr] = Res;
				uart1_raw_wr = nxt;
			}
		}
		
		if(uart1_rx_con < 3)    //==½ÓÊÕÖ¡Í· + ³¤¶È
		{
			if(uart1_rx_con == 0)  //½ÓÊÕÖ¡Í·1 0xAA
			{
				if(Res == 0xAA)
				{
					uart1_rx_buf[0] = Res;
					uart1_rx_con = 1;					
				}
				else
				{
					
				}
			}else if(uart1_rx_con == 1) //½ÓÊÕÖ¡Í·2 0x55
			{
				if(Res == 0x55)
				{
					uart1_rx_buf[1] = Res;
					uart1_rx_con = 2;
				}
				else
				{
					uart1_rx_con = 0;						
				}				
			}
			else  //½ÓÊÕÊı¾İ³¤¶È
			{
				uart1_rx_buf[2] = Res;
				uart1_rx_con = 3;
				uart1_rx_checksum = (0xAA+0x55) + Res;	//¼ÆËãĞ£ÑéºÍ
			}
		}
		else    //==½ÓÊÕÊı¾İ
		{
			if(uart1_rx_con < (uart1_rx_buf[2]-1) )
			{
				uart1_rx_buf[uart1_rx_con] = Res;
				uart1_rx_con++;
				uart1_rx_checksum = uart1_rx_checksum + Res;					
			}
			else    //ÅĞ¶Ï×îºó1Î»
			{
				//½ÓÊÕÍê³É£¬»Ö¸´³õÊ¼×´Ì¬
				uart1_rx_con = 0;	
				
				//Êı¾İĞ£Ñé
				if( Res == uart1_rx_checksum )  //Ğ£ÑéÕıÈ·
				{	
					//´Ë´¦½øĞĞÊı¾İ½âÎö
					uart1_flag_rx_ok = 1;	
				}
			}
		}
		
    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
	} 
}

/**
  * @¼ò  Êö  »ñÈ¡½ÓÊÕµÄÊı¾İ
  * @²Î  Êı  *pbuf£º½ÓÊÕÊı¾İÖ¸Õë,µÚ1¸ö×Ö½ÚÎªÖ¡±àÂë£¬ºóÃæÎªÊı¾İ
  * @·µ»ØÖµ	 0-ÎŞÊı¾İ½ÓÊÕ£¬other-ĞèÒª¶ÁÈ¡µÄÊı¾İ×Ö½Ú¸öÊı
  */
uint8_t AX_UART1_GetData(uint8_t *pbuf)
{
	uint8_t cnt,i;
	
	if(uart1_flag_rx_ok != 0)
	{
		cnt = uart1_rx_buf[2]-4;
		
		for(i=0; i<cnt; i++)
		{
			*(pbuf+i) = uart1_rx_buf[3+i];
		}
		
		uart1_flag_rx_ok = 0;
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
void AX_UART1_SendPacket(uint8_t *pbuf, uint8_t len, uint8_t num)
{
	uint8_t i,cnt;	
  uint8_t tx_checksum = 0;//·¢ËÍĞ£ÑéºÍ
	
	if(len <= 32)
	{
		/******»ñÈ¡Êı¾İ******/
		uart1_tx_buf[0] = 0xAA;    //Ö¡Í·
		uart1_tx_buf[1] = 0x55;    //
		uart1_tx_buf[2] = len+5;  //¸ù¾İÊä³ö³¤¶È¼ÆËãÖ¡³¤¶È
		uart1_tx_buf[3] = num;    //Ö¡±àÂë
		
		for(i=0; i<len; i++)
		{
			uart1_tx_buf[4+i] = *(pbuf+i);
		}
		
		/******¼ÆËãĞ£ÑéºÍ******/	
		cnt = 4+len;
		for(i=0; i<cnt; i++)
		{
			tx_checksum = tx_checksum + uart1_tx_buf[i];
		}
		uart1_tx_buf[i] = tx_checksum;
		
		
		/******·¢ËÍÊı¾İ******/	
		cnt = 5+len;
		
		//²éÑ¯´«Êä·½Ê½
		for(i=0; i<cnt; i++)
		{
			USART_SendData(USART1, uart1_tx_buf[i]);
			while(USART_GetFlagStatus(USART1,USART_FLAG_TC) != SET);
		}
	}
}

/**************************´®¿Ú´òÓ¡Ïà¹Øº¯ÊıÖØ¶¨Òå********************************/
/**
  * @¼ò  Êö  ÖØ¶¨Òåputcº¯Êı£¨USART1£©	
  */
/* USART2(PD5/PD6) å‘é€ä½¿èƒ½ï¼Œç”±åº”ç”¨å±‚åœ¨åˆå§‹åŒ–åç½® 1 */
uint8_t g_uart2_tx_en = 0;

int fputc(int ch, FILE *f)
{
	USART_SendData(USART1, (uint8_t) ch);
	while (USART_GetFlagStatus(USART1, USART_FLAG_TC) == RESET) {}

	if (g_uart2_tx_en)
	{
		USART_SendData(USART2, (uint8_t) ch);
		while (USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET) {}
	}

	return ch;
}

/**
  * @¼ò  Êö  ÖØ¶¨Òågetcº¯Êı£¨USART1£©	
  */
int fgetc(FILE *f)
{
	/* µÈ´ı´®¿Ú1ÊäÈëÊı¾İ */
	while (USART_GetFlagStatus(USART1, USART_FLAG_RXNE) == RESET)
	{}

	return (int)USART_ReceiveData(USART1);
}

/******************* (C) °æÈ¨ 2026 XTARK **************************************/

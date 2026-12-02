#include "rx_board.h"
#include "main.h"
extern DMA_HandleTypeDef hdma_spi2_tx,hdma_sdio_rx,hdma_sdio_tx; /* CubeMX在对应.c中定义的DMA句柄。 */
#include "i2s.h"
#include "sdio.h"
#include <string.h>
static UART_HandleTypeDef radio_uart,debug_uart;
static volatile uint16_t head,tail,debug_head,debug_tail;
static volatile uint32_t losses;
static uint8_t ring[1024],console_ring[128],tx[55]; /* 有界接收环允许SD短时阻塞；丢字节显式统计。 */
static volatile unsigned tx_pos,tx_size;
static uint8_t candidate,stable;
static uint32_t key_at;
void rx_board_mode(void *ctx,bool config)
{
 (void)ctx;HAL_GPIO_WritePin(GPIOF,GPIO_PIN_3|GPIO_PIN_4,config?GPIO_PIN_SET:GPIO_PIN_RESET); /* PF3=M0、PF4=M1；均为输出。 */
}
bool rx_board_aux(void){return HAL_GPIO_ReadPin(GPIOF,GPIO_PIN_5)==GPIO_PIN_SET;} /* PF5只读AUX，不拉低模块输出。 */
static void uart_init(UART_HandleTypeDef *u,USART_TypeDef *instance,uint32_t baud)
{
 u->Instance=instance;u->Init.BaudRate=baud;u->Init.WordLength=UART_WORDLENGTH_8B;u->Init.StopBits=UART_STOPBITS_1;
 u->Init.Parity=UART_PARITY_NONE;u->Init.Mode=UART_MODE_TX_RX;u->Init.HwFlowCtl=UART_HWCONTROL_NONE;u->Init.OverSampling=UART_OVERSAMPLING_16;
 if(HAL_UART_Init(u)!=HAL_OK)Error_Handler(); /* 不在配置失败后假装可通信。 */
 SET_BIT(instance->CR1,USART_CR1_RXNEIE);
}
void rx_board_init(void)
{
 GPIO_InitTypeDef g={0};
 __HAL_RCC_GPIOA_CLK_ENABLE();__HAL_RCC_GPIOB_CLK_ENABLE();__HAL_RCC_GPIOE_CLK_ENABLE();__HAL_RCC_GPIOF_CLK_ENABLE();
 __HAL_RCC_USART3_CLK_ENABLE();__HAL_RCC_USART1_CLK_ENABLE();
 g.Pin=GPIO_PIN_3|GPIO_PIN_4;g.Mode=GPIO_MODE_OUTPUT_PP;g.Pull=GPIO_NOPULL;g.Speed=GPIO_SPEED_FREQ_LOW;
 HAL_GPIO_WritePin(GPIOF,g.Pin,GPIO_PIN_RESET);HAL_GPIO_Init(GPIOF,&g);
 g.Pin=GPIO_PIN_5;g.Mode=GPIO_MODE_INPUT;g.Pull=GPIO_PULLUP;HAL_GPIO_Init(GPIOF,&g); /* 轻上拉避免模块上电AUX被拉低进入升级。 */
 g.Pin=GPIO_PIN_10|GPIO_PIN_11;g.Mode=GPIO_MODE_AF_PP;g.Pull=GPIO_PULLUP;g.Alternate=GPIO_AF7_USART3;HAL_GPIO_Init(GPIOB,&g);
 g.Pin=GPIO_PIN_9|GPIO_PIN_10;g.Alternate=GPIO_AF7_USART1;HAL_GPIO_Init(GPIOA,&g);
 g.Pin=GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4;g.Mode=GPIO_MODE_INPUT;g.Pull=GPIO_PULLUP;HAL_GPIO_Init(GPIOE,&g);
 g.Pin=GPIO_PIN_0;g.Pull=GPIO_PULLDOWN;HAL_GPIO_Init(GPIOA,&g); /* WK_UP高有效，其他按键低有效。 */
 uart_init(&radio_uart,USART3,9600);uart_init(&debug_uart,USART1,115200);
 HAL_NVIC_SetPriority(USART3_IRQn,2,0);HAL_NVIC_EnableIRQ(USART3_IRQn);
 HAL_NVIC_SetPriority(USART1_IRQn,3,0);HAL_NVIC_EnableIRQ(USART1_IRQn);
}
bool rx_board_send(void *ctx,const uint8_t *p,unsigned n)
{
 (void)ctx;if(!p || !n || n>sizeof(tx) || tx_size || !(USART3->SR&USART_SR_TC) || !rx_board_aux())return false;
 HAL_NVIC_DisableIRQ(USART3_IRQn); /* 仅复制最多55字节，避免TXE同时消费未写完的数据。 */
 memcpy(tx,p,n);tx_pos=0;tx_size=n;SET_BIT(USART3->CR1,USART_CR1_TXEIE);HAL_NVIC_EnableIRQ(USART3_IRQn);return true;
}
void USART3_IRQHandler(void)
{
 uint32_t sr=USART3->SR;
 if(sr&(USART_SR_RXNE|USART_SR_ORE|USART_SR_FE|USART_SR_NE|USART_SR_PE)){
  uint8_t b=(uint8_t)USART3->DR; /* 读SR后读DR清错误/数据标志。 */
  if(sr&(USART_SR_ORE|USART_SR_FE|USART_SR_NE|USART_SR_PE))++losses;
  else if(sr&USART_SR_RXNE){uint16_t next=(uint16_t)((head+1U)&1023U);if(next==tail)++losses;else{ring[head]=b;__DMB();head=next;}}
 }
 if((sr&USART_SR_TXE) && (USART3->CR1&USART_CR1_TXEIE)){
  if(tx_pos<tx_size)USART3->DR=tx[tx_pos++];
  if(tx_pos>=tx_size){CLEAR_BIT(USART3->CR1,USART_CR1_TXEIE);tx_size=0;} /* 下一帧仍要等TC。 */
 }
}
int rx_board_byte(void){if(tail==head)return -1;__DMB();int b=ring[tail];tail=(uint16_t)((tail+1U)&1023U);return b;}
uint32_t rx_board_losses(void){return losses;}
void USART1_IRQHandler(void)
{
 uint32_t sr=USART1->SR;
 if(sr&(USART_SR_RXNE|USART_SR_ORE|USART_SR_FE|USART_SR_NE|USART_SR_PE)){
  uint8_t b=(uint8_t)USART1->DR;
  if(sr&USART_SR_RXNE){uint16_t next=(uint16_t)((debug_head+1U)&127U);if(next!=debug_tail){console_ring[debug_head]=b;__DMB();debug_head=next;}}
 }
}
int rx_board_console_byte(void){if(debug_head==debug_tail)return -1;__DMB();int b=console_ring[debug_tail];debug_tail=(uint16_t)((debug_tail+1U)&127U);return b;}
void rx_board_print(const char *s){if(s)(void)HAL_UART_Transmit(&debug_uart,(uint8_t *)s,(uint16_t)strlen(s),100);} /* 只在主循环发送短诊断行。 */
unsigned rx_board_keys(void)
{
 uint8_t now=HAL_GPIO_ReadPin(GPIOE,GPIO_PIN_4)==GPIO_PIN_RESET?1:HAL_GPIO_ReadPin(GPIOE,GPIO_PIN_3)==GPIO_PIN_RESET?2:HAL_GPIO_ReadPin(GPIOE,GPIO_PIN_2)==GPIO_PIN_RESET?3:HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_0)==GPIO_PIN_SET?4:0;
 uint32_t t=HAL_GetTick();
 if(now!=candidate){candidate=now;key_at=t;}
 if(stable!=candidate && (uint32_t)(t-key_at)>=30U){stable=candidate;return stable;}return 0; /* 按住不连发。 */
}
void DMA1_Stream4_IRQHandler(void){HAL_DMA_IRQHandler(&hdma_spi2_tx);}
void DMA2_Stream3_IRQHandler(void){HAL_DMA_IRQHandler(&hdma_sdio_rx);}
void DMA2_Stream6_IRQHandler(void){HAL_DMA_IRQHandler(&hdma_sdio_tx);}
void SDIO_IRQHandler(void){HAL_SD_IRQHandler(&hsd);}
void SysTick_Handler(void){HAL_IncTick();}
void NMI_Handler(void){}
void HardFault_Handler(void){CLEAR_BIT(SPI2->CR2,SPI_CR2_TXDMAEN);for(;;){}} /* 严重故障不再喂独立看门狗。 */
void MemManage_Handler(void){HardFault_Handler();}
void BusFault_Handler(void){HardFault_Handler();}
void UsageFault_Handler(void){HardFault_Handler();}
void SVC_Handler(void){}
void DebugMon_Handler(void){}
void PendSV_Handler(void){}

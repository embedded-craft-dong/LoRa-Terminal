/* Boot UI owns SPI1/TIM4 only until handoff. No SD, RTOS, DMA or heap. */
#include "stm32f4xx_hal.h"
#include "boot_board.h"
#include "update_format.h"
#include <stdio.h>
#include <string.h>
#include "boot_font.inc"
static volatile uint8_t high_load, usb_source;
static uint8_t lcd_ready, spi_failed;
static unsigned last_percent=101;
static uint16_t row[240];
static void output(GPIO_TypeDef *p,uint16_t pins,int high) {
    GPIO_InitTypeDef g={0};HAL_GPIO_WritePin(p,pins,high?GPIO_PIN_SET:GPIO_PIN_RESET);
    g.Pin=pins;g.Mode=GPIO_MODE_OUTPUT_PP;g.Speed=GPIO_SPEED_FREQ_LOW;HAL_GPIO_Init(p,&g);
}
static int vbus(void){return HAL_GPIO_ReadPin(GPIOA,GPIO_PIN_9)==GPIO_PIN_SET;}
static int pgood(void){return HAL_GPIO_ReadPin(GPIOC,GPIO_PIN_2)==GPIO_PIN_RESET;}
static void loads_off(void) {
    output(GPIOD,GPIO_PIN_12,0); /* Backlight low before releasing its PWM. */
    if(RCC->APB1ENR & RCC_APB1ENR_TIM4EN)TIM4->CR1=0;
    output(GPIOD,GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_13,0);
    output(GPIOC,GPIO_PIN_5,0);
    output(GPIOB,GPIO_PIN_3|GPIO_PIN_5,0);
    output(GPIOE,GPIO_PIN_10|GPIO_PIN_11|GPIO_PIN_12|GPIO_PIN_14,0);
    output(GPIOE,GPIO_PIN_15,0); /* Signal pins low before shared boost off. */
    output(GPIOD,GPIO_PIN_14,0);lcd_ready=0;
}
void Boot_BoardRevoke(void) {
    if(high_load && usb_source) {
        __disable_irq();loads_off();high_load=0;
        RCC->CFGR=(RCC->CFGR & ~RCC_CFGR_HPRE)|RCC_CFGR_HPRE_DIV512;
        __HAL_RCC_PWR_CLK_ENABLE();PWR->CR|=PWR_CR_DBP;
        RTC->BKP2R=0x7561U;RTC->BKP4R=0x4641554CU;
        GPIOE->BSRR=(uint32_t)GPIO_PIN_9<<16;
        for(;;){IWDG->KR=0xAAAAU;__NOP();} /* Same non-rebooting power-fault policy as app. */
    }
}
static void power_poll(void) {
    if(high_load && (usb_source ? (!vbus() || !pgood() || !Boot_USBReady()) : (vbus() || pgood()))) {
        usb_source=1;Boot_BoardRevoke();
    }
}
static int clock_init(void) {
    RCC_OscInitTypeDef o={0};RCC_ClkInitTypeDef c={0};
    __HAL_RCC_PWR_CLK_ENABLE();__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    o.OscillatorType=RCC_OSCILLATORTYPE_HSE;o.HSEState=RCC_HSE_ON;
    o.PLL.PLLState=RCC_PLL_ON;o.PLL.PLLSource=RCC_PLLSOURCE_HSE;
    o.PLL.PLLM=8;o.PLL.PLLN=336;o.PLL.PLLP=RCC_PLLP_DIV2;o.PLL.PLLQ=7;
    if(HAL_RCC_OscConfig(&o)!=HAL_OK)return 0;
    c.ClockType=RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
    c.SYSCLKSource=RCC_SYSCLKSOURCE_PLLCLK;c.AHBCLKDivider=RCC_SYSCLK_DIV4;
    c.APB1CLKDivider=RCC_HCLK_DIV4;c.APB2CLKDivider=RCC_HCLK_DIV2;
    return HAL_RCC_ClockConfig(&c,FLASH_LATENCY_5)==HAL_OK;
}
static uint8_t byte(uint8_t value) {
    uint32_t start=HAL_GetTick();
    if(spi_failed)return 0;
    while(!(SPI1->SR & SPI_SR_TXE))if((uint32_t)(HAL_GetTick()-start)>10){spi_failed=1;return 0;}
    *(__IO uint8_t *)&SPI1->DR=value;
    while(!(SPI1->SR & SPI_SR_RXNE))if((uint32_t)(HAL_GetTick()-start)>10){spi_failed=1;return 0;}
    return *(__IO uint8_t *)&SPI1->DR;
}
static void command(uint8_t cmd,const uint8_t *data,unsigned n) {
    unsigned i;GPIOD->BSRR=(uint32_t)(GPIO_PIN_3|GPIO_PIN_4)<<16;byte(cmd);
    GPIOD->BSRR=GPIO_PIN_4;for(i=0;i<n;++i)byte(data[i]);
    {uint32_t t=HAL_GetTick();while(SPI1->SR & SPI_SR_BSY)if((uint32_t)(HAL_GetTick()-t)>10){spi_failed=1;break;}}
    GPIOD->BSRR=GPIO_PIN_3;
}
static void window(unsigned x,unsigned y,unsigned w,unsigned h) {
    uint8_t a[4];a[0]=x>>8;a[1]=x;a[2]=(x+w-1)>>8;a[3]=x+w-1;command(0x2A,a,4);
    a[0]=y>>8;a[1]=y;a[2]=(y+h-1)>>8;a[3]=y+h-1;command(0x2B,a,4);command(0x2C,0,0);
}
static void pixels(const uint16_t *p,unsigned n) {
    unsigned i;GPIOD->BSRR=(uint32_t)GPIO_PIN_3<<16;
    for(i=0;i<n;++i){byte(p[i]>>8);byte(p[i]);}
    {uint32_t t=HAL_GetTick();while(SPI1->SR & SPI_SR_BSY)if((uint32_t)(HAL_GetTick()-t)>10){spi_failed=1;break;}}
    GPIOD->BSRR=GPIO_PIN_3;
}
static void fill(unsigned x,unsigned y,unsigned w,unsigned h,uint16_t color) {
    unsigned i;for(i=0;i<w;++i)row[i]=color;window(x,y,w,h);
    for(i=0;i<h;++i)pixels(row,w);
}
static void chinese(unsigned x,unsigned y,const uint8_t *text,unsigned n,unsigned scale) {
    unsigned gy,gx,c,s,r;window(x,y,n*16*scale,16*scale);
    for(gy=0;gy<16;++gy){
        for(c=0;c<n;++c)for(gx=0;gx<16;++gx)for(s=0;s<scale;++s)
            row[(c*16+gx)*scale+s]=(boot_glyph[text[c]][gy*2+gx/8]&(128>>(gx%8)))?0x2104:0xFFFF;
        for(r=0;r<scale;++r)pixels(row,n*16*scale);
    }
}
static void ascii(unsigned x,unsigned y,const char *s) {
    unsigned c,gy,gx,k,n=strlen(s);window(x,y,n*12,16);
    for(gy=0;gy<8;++gy){
        for(c=0;c<n;++c)for(gx=0;gx<6;++gx){
            int idx=s[c]>='0'&&s[c]<='9'?s[c]-'0':s[c]>='A'&&s[c]<='Z'?s[c]-'A'+10:s[c]=='%'?36:-1;
            uint16_t col=idx>=0 && gx<5 && (boot_ascii[idx][gx]&(1<<gy))?0x2104:0xFFFF;
            for(k=0;k<2;++k)row[c*12+gx*2+k]=col;
        }
        pixels(row,n*12);pixels(row,n*12);
    }
}
static void progress(unsigned percent,int slot,int finish) {
    char number[8];if(!lcd_ready || (last_percent==percent && !finish))return;
    last_percent=percent;
    fill(24,176,192,8,0xE71C);if(percent)fill(24,176,192*percent/100,8,0x03FF);
    fill(40,206,160,20,0xFFFF);
    chinese(64,206,finish?label_ready:label_check,4,1);
    ascii(144,206,slot?"B":"A");
    sprintf(number,"%u%%",percent);fill(90,146,60,16,0xFFFF);ascii(120-strlen(number)*6,146,number);
}
static void lcd_init(void) {
    GPIO_InitTypeDef g={0};unsigned i;
    static const struct{uint8_t cmd,n,data[15];} init[]={
        {0xCF,3,{0,0xC1,0x30}},{0xED,4,{0x64,3,0x12,0x81}},{0xE8,3,{0x85,0,0x78}},
        {0xCB,5,{0x39,0x2C,0,0x34,2}},{0xF7,1,{0x20}},{0xEA,2,{0,0}},
        {0xC0,1,{0x13}},{0xC1,1,{0x13}},{0xC5,2,{0x1C,0x35}},{0xC7,1,{0xC8}},{0x21,0,{0}},
        {0xB6,2,{0x0A,0xA2}},{0x3A,1,{0x55}},{0xF6,2,{1,0x30}},{0xB1,2,{0,0x1B}},
        {0xF2,1,{0}},{0x26,1,{1}},{0x36,1,{8}},
        {0xE0,15,{0x0F,0x35,0x31,0x0B,0x0E,6,0x49,0xA7,0x33,7,0x0F,3,0x0C,0x0A,0}},
        {0xE1,15,{0,0x0A,0x0F,4,0x11,8,0x36,0x58,0x4D,7,0x10,0x0C,0x32,0x34,0x0F}}};
    output(GPIOE,GPIO_PIN_15,1);HAL_Delay(20);
    output(GPIOE,GPIO_PIN_14,1);output(GPIOD,GPIO_PIN_3|GPIO_PIN_4,1);
    g.Pin=GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5;g.Mode=GPIO_MODE_AF_PP;g.Speed=GPIO_SPEED_FREQ_VERY_HIGH;g.Alternate=GPIO_AF5_SPI1;HAL_GPIO_Init(GPIOB,&g);
    __HAL_RCC_SPI1_CLK_ENABLE();__HAL_RCC_SPI1_FORCE_RESET();__HAL_RCC_SPI1_RELEASE_RESET();
    SPI1->CR1=SPI_CR1_MSTR|SPI_CR1_SSM|SPI_CR1_SSI|SPI_CR1_BR_0|SPI_CR1_BR_1|SPI_CR1_SPE; /* APB2/16=5.25MHz. */
    HAL_Delay(20);output(GPIOD,GPIO_PIN_5,1);HAL_Delay(120);
    for(i=0;i<sizeof(init)/sizeof(init[0]);++i)command(init[i].cmd,init[i].data,init[i].n);
    command(0x11,0,0);HAL_Delay(120);command(0x29,0,0);HAL_Delay(20);
    fill(0,0,240,320,0xFFFF);chinese(56,88,label_start,4,2);
    if(spi_failed)return; /* Display failure must not prevent valid fallback boot. */
    lcd_ready=1;progress(0,0,0);
    __HAL_RCC_TIM4_CLK_ENABLE();TIM4->PSC=83;TIM4->ARR=999;TIM4->CCR1=180;
    TIM4->CCMR1=6U<<4;TIM4->CCER=TIM_CCER_CC1E;TIM4->EGR=TIM_EGR_UG;TIM4->CR1=TIM_CR1_CEN;
    g.Pin=GPIO_PIN_12;g.Mode=GPIO_MODE_AF_PP;g.Alternate=GPIO_AF2_TIM4;HAL_GPIO_Init(GPIOD,&g);
}
void Boot_BoardStart(void) {
    GPIO_InitTypeDef g={0};uint32_t start,mask;RCC_ClkInitTypeDef c={0};
    __HAL_RCC_GPIOA_CLK_ENABLE();__HAL_RCC_GPIOB_CLK_ENABLE();__HAL_RCC_GPIOC_CLK_ENABLE();__HAL_RCC_GPIOD_CLK_ENABLE();__HAL_RCC_GPIOE_CLK_ENABLE();
    loads_off();g.Pin=GPIO_PIN_9;g.Mode=GPIO_MODE_INPUT;HAL_GPIO_Init(GPIOA,&g);
    g.Pin=GPIO_PIN_2;g.Pull=GPIO_PULLUP;HAL_GPIO_Init(GPIOC,&g);
    if(!clock_init())return;
    usb_source=(vbus() || pgood())?1:0;
    if(usb_source){
        if(!vbus() || !Boot_USBStart())return;
        start=HAL_GetTick();
        while(!Boot_USBReady() && (uint32_t)(HAL_GetTick()-start)<4000U){
            if(!vbus())return;IWDG->KR=0xAAAAU;HAL_Delay(10);
        }
    }
    mask=__get_PRIMASK();__disable_irq();
    if(usb_source && (!vbus() || !pgood() || !Boot_USBReady())){__set_PRIMASK(mask);return;}
    high_load=1;output(GPIOD,GPIO_PIN_14,usb_source);__set_PRIMASK(mask);
    c.ClockType=RCC_CLOCKTYPE_HCLK;c.AHBCLKDivider=RCC_SYSCLK_DIV1;
    if(HAL_RCC_ClockConfig(&c,FLASH_LATENCY_5)!=HAL_OK)return;
    lcd_init();IWDG->KR=0xAAAAU;
}
void Boot_BoardProgress(uint32_t base,uint32_t done,uint32_t total) {
    unsigned slot=base==UPDATE_APP_B_BASE;power_poll();
    if(total && done<=total)progress(5+45*slot+45*done/total,slot,0);
}
void Boot_BoardFinish(int slot) {
    power_poll();if(slot>=0)progress(100,slot,1);
    else if(lcd_ready){fill(40,206,160,20,0xFFFF);chinese(56,206,label_error,8,1);}
}
void Boot_BoardLeave(void) {
    /* Remove all high loads BEFORE intentionally detaching USB. PE9 stays high. */
    uint32_t mask=__get_PRIMASK();__disable_irq();loads_off();
    RCC->CFGR=(RCC->CFGR & ~RCC_CFGR_HPRE)|RCC_CFGR_HPRE_DIV4;
    high_load=0;__set_PRIMASK(mask);SystemCoreClockUpdate();HAL_InitTick(TICK_INT_PRIORITY);
    Boot_USBStop();HAL_Delay(25); /* Host observes disconnect before app enumeration. */
    __HAL_RCC_SPI1_FORCE_RESET();__HAL_RCC_SPI1_RELEASE_RESET();__HAL_RCC_SPI1_CLK_DISABLE();
    __HAL_RCC_TIM4_FORCE_RESET();__HAL_RCC_TIM4_RELEASE_RESET();__HAL_RCC_TIM4_CLK_DISABLE();
    if(HAL_RCC_DeInit()!=HAL_OK)NVIC_SystemReset(); /* Never hand off with unknown clocks. */
    /* SystemInit does not reset RCC in this Cube version. DeInit returns to HSI16. */
}

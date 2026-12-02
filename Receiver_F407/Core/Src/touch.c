/* Private board-specific raw touch probe, pin mapping verified in vendor touch.h.
 * Resistive serial ADC protocol; no EEPROM, SD or other persistent storage.
 * Raw axes are NOT calibrated display coordinates and are not LVGL input yet.
 */
#include "main.h"
#include "touch.h"
static void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = (SystemCoreClock / 1000000U) * us;
    while ((uint32_t)(DWT->CYCCNT - start) < ticks) { }
}





static volatile uint8_t pressed;


static uint16_t ReadAD(uint8_t command)
{
    unsigned i;
    uint16_t value = 0;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_11, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);
    for (i = 0; i < 8; ++i) {
        HAL_GPIO_WritePin(GPIOF, GPIO_PIN_11, (command & 0x80) ? GPIO_PIN_SET : GPIO_PIN_RESET);
        command <<= 1;
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
        delay_us(1);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
    }
    delay_us(6);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
    delay_us(1);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
    delay_us(1);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
    for (i = 0; i < 16; ++i) {
        value <<= 1;
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
        delay_us(1);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET);
        if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_2)) ++value;
    }
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
    return value >> 4;
}
static uint16_t Median(uint8_t command)
{
    uint16_t values[5], temp;
    unsigned i, j;
    for (i = 0; i < 5; ++i) values[i] = ReadAD(command);
    for (i = 1; i < 5; ++i) {
        temp = values[i]; j = i;
        while (j && values[j - 1] > temp) { values[j] = values[j - 1]; --j; }
        values[j] = temp;
    }
    return values[2];
}
static void Touch_Init(void)
{
    GPIO_InitTypeDef pin = {0};
    __HAL_RCC_GPIOB_CLK_ENABLE(); __HAL_RCC_GPIOC_CLK_ENABLE(); __HAL_RCC_GPIOF_CLK_ENABLE();
    pin.Pin = GPIO_PIN_1 | GPIO_PIN_2; pin.Mode = GPIO_MODE_INPUT; pin.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOB, &pin);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOF, GPIO_PIN_11, GPIO_PIN_RESET);
    pin.Mode = GPIO_MODE_OUTPUT_PP; pin.Speed = GPIO_SPEED_FREQ_LOW;
    pin.Pin = GPIO_PIN_0; HAL_GPIO_Init(GPIOB, &pin);
    pin.Pin = GPIO_PIN_13; HAL_GPIO_Init(GPIOC, &pin);
    pin.Pin = GPIO_PIN_11; HAL_GPIO_Init(GPIOF, &pin);
    (void)ReadAD(0xD0); (void)ReadAD(0x90);
}
/* Private board-specific calibration, never a generic default. No EEPROM writes. */
#include "touch_math.h"
static TouchMap mapping;
static unsigned down_run, up_run;
static int screen_x,screen_y;
void Touch_InitInput(void)
{
    const int raw[3][2]={{2413,3547},{2391,622},{817,3505}};
    const int target[3][2]={{40,190},{280,190},{40,390}};
    Touch_Init();
    (void)TouchMap_Fit(&mapping,raw,target);
}
int Touch_Read(int *x,int *y)
{
    int valid=0, px=screen_x, py=screen_y;
    int down=HAL_GPIO_ReadPin(GPIOB,GPIO_PIN_1)==GPIO_PIN_RESET;
    if (down) {
        uint16_t rx=Median(0xD0),ry=Median(0x90);
        if (rx>10 && rx<4085 && ry>10 && ry<4085 &&
            HAL_GPIO_ReadPin(GPIOB,GPIO_PIN_1)==GPIO_PIN_RESET &&
            TouchMap_Apply(&mapping,rx,ry,&px,&py)) {
            valid=1;
            /* Only small calibrated edge excursions are clamped by the UI. */
            screen_x=px<0?0:(px>319?319:px);
            screen_y=py<0?0:(py>479?479:py);
        }
    }
    if (valid) {
        up_run=0;
        if (down_run<3) ++down_run;
        if (!pressed && down_run>=3) { pressed=1; }
    } else {
        down_run=0;
        if(up_run<5) ++up_run;
        if(pressed && up_run>=5) { pressed=0; }
    }
    *x=screen_x;*y=screen_y;
    return pressed;
}

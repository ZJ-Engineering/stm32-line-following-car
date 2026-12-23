#include "EncoderIO.h"
#include "stm32f10x.h"

static volatile uint32_t enc_left_abs, enc_right_abs;
static volatile int32_t  enc_left_signed, enc_right_signed;

void EncoderIO_Init(void)
{
    GPIO_InitTypeDef gpio;
    EXTI_InitTypeDef exti;
    NVIC_InitTypeDef nvic;

    enc_left_abs = enc_right_abs = 0U;
    enc_left_signed = enc_right_signed = 0;

    /* 注意：全局 NVIC 分组须由 main()/板级初始化统一配置一次，驱动只配置自身通道优先级 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_AFIO, ENABLE);

    /* 左轮 A 相 = PA0，右轮 A 相 = PA1 */
    gpio.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);

#if ENCODER_IO_MODE == ENCODER_IO_MODE_AB_1X || ENCODER_IO_MODE == ENCODER_IO_MODE_AB_2X
    /* AB 双相模式：初始化左右 B 相方向输入脚 */
    RCC_APB2PeriphClockCmd(ENCODER_LEFT_B_RCC | ENCODER_RIGHT_B_RCC, ENABLE);
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    gpio.GPIO_Pin = ENCODER_LEFT_B_PIN;
    GPIO_Init(ENCODER_LEFT_B_PORT, &gpio);
    gpio.GPIO_Pin = ENCODER_RIGHT_B_PIN;
    GPIO_Init(ENCODER_RIGHT_B_PORT, &gpio);
#endif

    GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, GPIO_PinSource0);
    GPIO_EXTILineConfig(GPIO_PortSourceGPIOA, GPIO_PinSource1);

    exti.EXTI_Line = EXTI_Line0 | EXTI_Line1;
    exti.EXTI_Mode = EXTI_Mode_Interrupt;
#if ENCODER_IO_MODE == ENCODER_IO_MODE_AB_2X
    exti.EXTI_Trigger = EXTI_Trigger_Rising_Falling; /* 双边沿 2 倍频 */
#else
    exti.EXTI_Trigger = EXTI_Trigger_Rising;         /* 上升沿 1 倍频 */
#endif
    exti.EXTI_LineCmd = ENABLE;
    EXTI_Init(&exti);
    EXTI_ClearITPendingBit(exti.EXTI_Line);

    nvic.NVIC_IRQChannelPreemptionPriority = ENCODER_IO_PREEMPT_PRIO;
    nvic.NVIC_IRQChannelSubPriority = 0;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    nvic.NVIC_IRQChannel = EXTI0_IRQn;
    NVIC_Init(&nvic);

    nvic.NVIC_IRQChannelSubPriority = 1;
    nvic.NVIC_IRQChannel = EXTI1_IRQn;
    NVIC_Init(&nvic);
}

void EXTI0_IRQHandler(void)
{
    if(EXTI_GetITStatus(EXTI_Line0) != RESET)
    {
        EXTI_ClearITPendingBit(EXTI_Line0);
        enc_left_abs++;
#if ENCODER_IO_MODE == ENCODER_IO_MODE_AB_2X
        {
            uint8_t a = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_0);
            uint8_t b = GPIO_ReadInputDataBit(ENCODER_LEFT_B_PORT, ENCODER_LEFT_B_PIN);
            /* 双边沿判向：A==B 与 A!=B 分别对应正/反转 */
            int32_t dir = (a == b) ? 1 : -1;
            if(ENCODER_LEFT_INVERT) dir = -dir;
            enc_left_signed += dir;
        }
#elif ENCODER_IO_MODE == ENCODER_IO_MODE_AB_1X
        {
            uint8_t b = GPIO_ReadInputDataBit(ENCODER_LEFT_B_PORT, ENCODER_LEFT_B_PIN);
            int32_t dir = (b != 0U) ? 1 : -1;
            if(ENCODER_LEFT_INVERT) dir = -dir;
            enc_left_signed += dir;
        }
#else
        enc_left_signed += (ENCODER_LEFT_INVERT ? -1 : 1);
#endif
    }
}

void EXTI1_IRQHandler(void)
{
    if(EXTI_GetITStatus(EXTI_Line1) != RESET)
    {
        EXTI_ClearITPendingBit(EXTI_Line1);
        enc_right_abs++;
#if ENCODER_IO_MODE == ENCODER_IO_MODE_AB_2X
        {
            uint8_t a = GPIO_ReadInputDataBit(GPIOA, GPIO_Pin_1);
            uint8_t b = GPIO_ReadInputDataBit(ENCODER_RIGHT_B_PORT, ENCODER_RIGHT_B_PIN);
            int32_t dir = (a == b) ? 1 : -1;
            if(ENCODER_RIGHT_INVERT) dir = -dir;
            enc_right_signed += dir;
        }
#elif ENCODER_IO_MODE == ENCODER_IO_MODE_AB_1X
        {
            uint8_t b = GPIO_ReadInputDataBit(ENCODER_RIGHT_B_PORT, ENCODER_RIGHT_B_PIN);
            int32_t dir = (b != 0U) ? 1 : -1;
            if(ENCODER_RIGHT_INVERT) dir = -dir;
            enc_right_signed += dir;
        }
#else
        enc_right_signed += (ENCODER_RIGHT_INVERT ? -1 : 1);
#endif
    }
}

void EncoderIO_Read(uint32_t *left, uint32_t *right)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if(left) *left = enc_left_abs;
    if(right) *right = enc_right_abs;
    __set_PRIMASK(mask);
}

void EncoderIO_ReadSigned(int32_t *left, int32_t *right)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if(left) *left = enc_left_signed;
    if(right) *right = enc_right_signed;
    __set_PRIMASK(mask);
}

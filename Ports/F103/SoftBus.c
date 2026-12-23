#include "SoftBus.h"
#include "stm32f10x.h"
#include "Delay.h"

static void Bus_SDA(uint8_t high)
{
    GPIO_WriteBit(SOFTBUS_GPIO_PORT, SOFTBUS_SDA_PIN, high ? Bit_SET : Bit_RESET);
}

static void Bus_Low(void)
{
    GPIO_ResetBits(SOFTBUS_GPIO_PORT, SOFTBUS_SCL_PIN);
    Delay_us(3);
}

static uint8_t Bus_High(void)
{
    uint8_t limit = 40U;
    GPIO_SetBits(SOFTBUS_GPIO_PORT, SOFTBUS_SCL_PIN);
    /* 支持从机时钟延展，但限制最多等待 40 us 防总线卡死 */
    while(!GPIO_ReadInputDataBit(SOFTBUS_GPIO_PORT, SOFTBUS_SCL_PIN))
    {
        if(!limit--) return 0U;
        Delay_us(1);
    }
    Delay_us(5);
    return 1U;
}

static uint8_t Bus_Stop(void)
{
    uint8_t ok;
    Bus_Low();
    Bus_SDA(0);
    Delay_us(3);
    ok = Bus_High();
    Bus_SDA(1);
    Delay_us(5);
    return (uint8_t)(ok && GPIO_ReadInputDataBit(SOFTBUS_GPIO_PORT, SOFTBUS_SDA_PIN));
}

uint8_t SoftBus_Init(void)
{
    GPIO_InitTypeDef gpio;
    uint8_t i;
    RCC_APB2PeriphClockCmd(SOFTBUS_GPIO_RCC, ENABLE);
    gpio.GPIO_Mode = GPIO_Mode_Out_OD;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    gpio.GPIO_Pin = SOFTBUS_SCL_PIN | SOFTBUS_SDA_PIN;
    GPIO_SetBits(SOFTBUS_GPIO_PORT, gpio.GPIO_Pin);
    GPIO_Init(SOFTBUS_GPIO_PORT, &gpio);
    Delay_us(5);

    /* 若异常复位导致从机拉住 SDA，发最多 9 个时钟释放总线 */
    for(i = 0U; i < 9U && !GPIO_ReadInputDataBit(SOFTBUS_GPIO_PORT, SOFTBUS_SDA_PIN); i++)
    {
        Bus_Low();
        Delay_us(3);
        if(!Bus_High()) break;
    }
    return Bus_Stop();
}

static uint8_t Bus_Start(void)
{
    Bus_SDA(1);
    Delay_us(3);
    if(!Bus_High() || !GPIO_ReadInputDataBit(SOFTBUS_GPIO_PORT, SOFTBUS_SDA_PIN)) return 0U;
    Bus_SDA(0);
    Delay_us(5);
    Bus_Low();
    return 1U;
}

static uint8_t Bus_Bit(uint8_t output, uint8_t *input)
{
    Bus_SDA(output);
    Delay_us(3);
    if(!Bus_High()) return 0U;
    if(input) *input = GPIO_ReadInputDataBit(SOFTBUS_GPIO_PORT, SOFTBUS_SDA_PIN);
    Bus_Low();
    return 1U;
}

static uint8_t Bus_Send(uint8_t value)
{
    uint8_t mask, nack = 1U;
    for(mask = 0x80U; mask; mask >>= 1)
    {
        if(!Bus_Bit((uint8_t)((value & mask) != 0U), 0)) return 0U;
    }
    return (uint8_t)(Bus_Bit(1U, &nack) && !nack);
}

static uint8_t Bus_Write(uint8_t addr, uint8_t reg, uint8_t value)
{
    uint8_t ok;
    if(addr > 0x7FU) return 0U;
    ok = (uint8_t)(Bus_Start() && Bus_Send((uint8_t)(addr << 1)) &&
                   Bus_Send(reg) && Bus_Send(value));
    return (uint8_t)(Bus_Stop() && ok);
}

static uint8_t Bus_Read(uint8_t addr, uint8_t reg, uint8_t *data, uint8_t len)
{
    uint8_t n, i, bit = 0U, value, ok = 0U;
    if(addr > 0x7FU || !data || len == 0U || len > 16U) return 0U;
    if(!Bus_Start() || !Bus_Send((uint8_t)(addr << 1)) || !Bus_Send(reg) ||
       !Bus_Start() || !Bus_Send((uint8_t)((addr << 1) | 1U)))
    {
        goto finish;
    }
    for(n = 0U; n < len; n++)
    {
        value = 0U;
        for(i = 0U; i < 8U; i++)
        {
            if(!Bus_Bit(1U, &bit)) goto finish;
            value = (uint8_t)((value << 1) | bit);
        }
        data[n] = value;
        if(!Bus_Bit((uint8_t)(n + 1U == len), 0)) goto finish; /* 最后一个字节发 NACK */
    }
    ok = 1U;
finish:
    return (uint8_t)(Bus_Stop() && ok);
}

const RegIO SoftBus = {Bus_Read, Bus_Write};

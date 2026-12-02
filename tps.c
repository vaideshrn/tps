
#include "ch32fun.h"
#include "ADC.h"
#include <stdint.h>
#include <stdio.h>

#define TPS_ADC_CHANNEL       3

#define CALIBRATION_SAMPLES   32
#define TPS_SAMPLES           16

#define TPS_ZERO_DEADBAND     25

uint16_t tps_raw = 0;
uint16_t tps_start_raw = 0;

uint8_t tps_zero_active = 1;

// ---------------- UART ----------------

void UART_Init(void)
{
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOA |
                      RCC_APB2Periph_USART1;

    GPIOA->CFGHR &= ~(0xF << 4);
    GPIOA->CFGHR |= (0xB << 4);

    USART1->BRR = FUNCONF_SYSTEM_CORE_CLOCK / 9600;

    USART1->CTLR1 = USART_CTLR1_TE;
    USART1->CTLR2 = 0;
    USART1->CTLR3 = 0;

    USART1->CTLR1 |= USART_CTLR1_UE;
}

void UART_SendChar(char c)
{
    while (!(USART1->STATR & USART_STATR_TXE));

    USART1->DATAR = c;
}

int _write(int file, const char *ptr, int len)
{
    (void)file;

    for (int i = 0; i < len; i++)
        UART_SendChar(ptr[i]);

    return len;
}

// ---------------- ADC INITIALIZATION ----------------

void TPS_ADC_Init(void)
{
    ADC_Init();

    ADC_ClearChannels();

    ADC_AddChannel(TPS_ADC_CHANNEL);
    ADC_SetSample(TPS_ADC_CHANNEL, 7);

    ADC_Start();

    Delay_Ms(100);
}

// ---------------- ADC RAW READING ----------------

uint16_t TPS_Read_Raw(void)
{
    uint32_t sum = 0;

    for (uint8_t i = 0; i < TPS_SAMPLES; i++)
    {
        sum += ADC_GetValue(TPS_ADC_CHANNEL);
        Delay_Ms(1);
    }

    return (uint16_t)(sum / TPS_SAMPLES);
}

// ---------------- INITIAL CALIBRATION ----------------

void TPS_Calibrate_Zero(void)
{
    uint32_t sum = 0;

    printf("Calibrating... Keep throttle still\r\n");

    for (uint8_t i = 0; i < CALIBRATION_SAMPLES; i++)
    {
        sum += TPS_Read_Raw();
        Delay_Ms(5);
    }

    tps_start_raw = sum / CALIBRATION_SAMPLES;

    printf("ZERO RAW: %u\r\n",
           (unsigned int)tps_start_raw);
}

// ---------------- TPS CALCULATION ----------------

uint16_t Get_TPS(void)
{
    tps_raw = TPS_Read_Raw();

    // Calculate difference from initial position
    int32_t difference =
        (int32_t)tps_start_raw - (int32_t)tps_raw;

    // Return to zero region
    if (difference <= TPS_ZERO_DEADBAND)
    {
        tps_zero_active = 1;
        return 0;
    }

    // Outside zero region
    tps_zero_active = 0;

    // Convert difference into percentage
    uint32_t percentage =
        ((uint32_t)difference * 1000UL)
        / tps_start_raw;

    if (percentage > 1000)
        percentage = 1000;

    return (uint16_t)percentage;
}

// ---------------- MAIN ----------------

int main(void)
{
    SystemInit();

    UART_Init();

    TPS_ADC_Init();

    printf("\r\nTPS SYSTEM STARTED\r\n");

    TPS_Calibrate_Zero();

    while (1)
    {
        uint16_t tps_percentage = Get_TPS();

        printf("RAW: %u | TPS: %u.%u%% | ZERO: %u\r\n",
               (unsigned int)tps_raw,
               (unsigned int)(tps_percentage / 10),
               (unsigned int)(tps_percentage % 10),
               (unsigned int)tps_zero_active);

        Delay_Ms(100);
    }

    return 0;
}

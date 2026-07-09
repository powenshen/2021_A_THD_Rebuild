#include "mspm0_platform.h"

#include "ti/driverlib/dl_adc12.h"
#include "ti/driverlib/dl_dma.h"
#include "ti/driverlib/dl_i2c.h"
#include "ti/driverlib/dl_timera.h"
#include "ti/driverlib/dl_uart_main.h"
#include "ti_msp_dl_config.h"

static float s_sample_rate_hz = 200000.0f;

#define I2C_WAIT_LIMIT (200000U)

static bool wait_i2c_idle(void)
{
#ifdef I2C_INST
    uint32_t guard = I2C_WAIT_LIMIT;
    while ((DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE) == 0U) {
        if (guard-- == 0U) {
            return false;
        }
    }
    return true;
#else
    return false;
#endif
}

void mspm0_platform_init(void)
{
    SYSCFG_DL_init();

    NVIC_ClearPendingIRQ(ADC12_0_INST_INT_IRQN);
    NVIC_ClearPendingIRQ(UART_0_INST_INT_IRQN);
#ifdef UART_1_INST_INT_IRQN
    NVIC_ClearPendingIRQ(UART_1_INST_INT_IRQN);
#endif

    NVIC_EnableIRQ(ADC12_0_INST_INT_IRQN);
    NVIC_EnableIRQ(UART_0_INST_INT_IRQN);
#ifdef UART_1_INST_INT_IRQN
    NVIC_EnableIRQ(UART_1_INST_INT_IRQN);
#endif
}

void mspm0_platform_start_capture(uint16_t *buffer, size_t sample_count)
{
    DL_TimerA_stopCounter(TIMER_0_INST);
    DL_DMA_disableChannel(DMA, ADC_DMA_CHAN_ID);
    DL_DMA_setSrcAddr(DMA, ADC_DMA_CHAN_ID,
                      DL_ADC12_getMemResultAddress(ADC12_0_INST, ADC12_0_ADCMEM_0));
    DL_DMA_setDestAddr(DMA, ADC_DMA_CHAN_ID, (uint32_t) buffer);
    DL_DMA_setTransferSize(DMA, ADC_DMA_CHAN_ID, (uint32_t) sample_count);
    DL_DMA_enableChannel(DMA, ADC_DMA_CHAN_ID);

    DL_ADC12_enableConversions(ADC12_0_INST);
    DL_TimerA_startCounter(TIMER_0_INST);
}

void mspm0_platform_stop_capture(void)
{
    DL_TimerA_stopCounter(TIMER_0_INST);
}

float mspm0_platform_set_sample_rate(float sample_rate_hz)
{
    if (sample_rate_hz < 1000.0f) {
        sample_rate_hz = 1000.0f;
    }

    if (sample_rate_hz > 2000000.0f) {
        sample_rate_hz = 2000000.0f;
    }

    uint32_t load = (uint32_t) (((float) CPUCLK_FREQ / sample_rate_hz) + 0.5f);
    if (load < 1U) {
        load = 1U;
    }

    DL_TimerA_setLoadValue(TIMER_0_INST, load - 1U);
    s_sample_rate_hz = (float) CPUCLK_FREQ / (float) load;
    return s_sample_rate_hz;
}

float mspm0_platform_get_sample_rate(void)
{
    return s_sample_rate_hz;
}

void mspm0_platform_uart_write(mspm0_platform_uart_t uart, const uint8_t *data, size_t len)
{
    if (data == 0) {
        return;
    }

    for (size_t i = 0; i < len; i++) {
        if (uart == MSPM0_PLATFORM_UART_AUX) {
#ifdef UART_1_INST
            DL_UART_Main_transmitDataBlocking(UART_1_INST, data[i]);
#else
            DL_UART_Main_transmitDataBlocking(UART_0_INST, data[i]);
#endif
        } else {
            DL_UART_Main_transmitDataBlocking(UART_0_INST, data[i]);
        }
    }
}

void mspm0_platform_uart_write_string(mspm0_platform_uart_t uart, const char *text)
{
    const char *p = text;
    while ((p != 0) && (*p != '\0')) {
        mspm0_platform_uart_write(uart, (const uint8_t *) p, 1U);
        p++;
    }
}

bool mspm0_platform_i2c_write(uint8_t address_7bit, const uint8_t *data, size_t len)
{
#ifdef I2C_INST
    if ((data == 0) || (len == 0U) || (len > 0x0FFFU)) {
        return false;
    }

    if (!wait_i2c_idle()) {
        return false;
    }

    DL_I2C_flushControllerTXFIFO(I2C_INST);

    size_t sent = DL_I2C_fillControllerTXFIFO(I2C_INST, data, (uint16_t) len);
    DL_I2C_startControllerTransfer(I2C_INST, address_7bit, DL_I2C_CONTROLLER_DIRECTION_TX,
                                   (uint16_t) len);

    uint32_t guard = I2C_WAIT_LIMIT;
    while (sent < len) {
        if ((DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_ERROR) != 0U) {
            return false;
        }

        if (!DL_I2C_isControllerTXFIFOFull(I2C_INST)) {
            DL_I2C_transmitControllerData(I2C_INST, data[sent]);
            sent++;
            guard = I2C_WAIT_LIMIT;
        } else if (guard-- == 0U) {
            return false;
        }
    }

    guard = I2C_WAIT_LIMIT;
    while ((DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_BUSY) != 0U) {
        if ((DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_ERROR) != 0U) {
            return false;
        }
        if (guard-- == 0U) {
            return false;
        }
    }

    return (DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_ERROR) == 0U;
#else
    (void) address_7bit;
    (void) data;
    (void) len;
    return false;
#endif
}

void ADC12_0_INST_IRQHandler(void)
{
    switch (DL_ADC12_getPendingInterrupt(ADC12_0_INST)) {
        case DL_ADC12_IIDX_DMA_DONE:
            mspm0_platform_stop_capture();
            thd_app_on_capture_complete();
            break;
        default:
            break;
    }
}

void UART_0_INST_IRQHandler(void)
{
    switch (DL_UART_Main_getPendingInterrupt(UART_0_INST)) {
        case DL_UART_MAIN_IIDX_RX:
            thd_app_on_uart_rx(DL_UART_Main_receiveData(UART_0_INST));
            break;
        default:
            break;
    }
}

#ifdef UART_1_INST_IRQHandler
void UART_1_INST_IRQHandler(void)
{
    switch (DL_UART_Main_getPendingInterrupt(UART_1_INST)) {
        case DL_UART_MAIN_IIDX_RX:
            thd_app_on_uart_rx(DL_UART_Main_receiveData(UART_1_INST));
            break;
        default:
            break;
    }
}
#endif

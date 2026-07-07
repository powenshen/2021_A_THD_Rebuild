/*
 * Copyright (c) 2021, Texas Instruments Incorporated
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "all.h"
#include "arm_math.h"
#include "ti/devices/msp/peripherals/hw_gptimer.h"
#include "ti/driverlib/dl_adc12.h"
#include "ti/driverlib/dl_timera.h"
#include "ti/driverlib/dl_uart.h"
#include "ti/driverlib/dl_uart_main.h"
#include "ti/driverlib/m0p/dl_core.h"
#include "ti_msp_dl_config.h"
#include "uart.h"



uint16_t gADCSamples[ADC_SAMPLE_SIZE];
float32_t TIMER_val=30;
uint8_t fft_flag;
uint8_t receiveflag;
uint8_t sample_rate_flag;//sample_rate_flag=1时所采数据全部作废
float32_t THD_LOAD[4];
int main(void)
{
    SYSCFG_DL_init();
    NVIC_ClearPendingIRQ(UART_0_INST_INT_IRQN);
    NVIC_ClearPendingIRQ(UART_1_INST_INT_IRQN);
    sample_rate_flag=false;
    fft_flag=4;
    //totest= DL_Timer_getLoadValue(TIMER_0_INST);
    //__BKPT();
    DL_DMA_setSrcAddr(DMA,ADC_DMA_CHAN_ID,(uint32_t)0x40556280);//0x40556280DL_ADC12_getFIFOAddress(ADC12_0_INST)
    DL_DMA_setDestAddr(DMA, ADC_DMA_CHAN_ID, (uint32_t)gADCSamples);
    DL_DMA_enableChannel(DMA, ADC_DMA_CHAN_ID);  
    NVIC_EnableIRQ(ADC12_0_INST_INT_IRQN );
    NVIC_EnableIRQ(UART_0_INST_INT_IRQN);
    NVIC_EnableIRQ(UART_1_INST_INT_IRQN);
    //DL_TimerA_startCounter(TIMER_0_INST);
    while (1) 
    {
        
    }
}
void ADC12_0_INST_IRQHandler()
{
    switch (DL_ADC12_getPendingInterrupt(ADC12_0_INST)) {
        case DL_ADC12_IIDX_DMA_DONE:
                DL_TimerA_stopCounter(TIMER_0_INST);
            
            if(fft_flag>0)
                fft();
            //__BKPT();
            if (sample_rate_flag==0)  
            {
                sample_rate_flag=1;
                if(gFFTFreqIndex[0]<=640)
                    TIMER_val=8.0*ADC_SAMPLE_SIZE/gFFTFreqIndex[0]/16*5;//64 points per T
                else
                    TIMER_val=65.0/2*ADC_SAMPLE_SIZE/(gFFTFreqIndex[0])*5;
                // TIMER_val=3300*ADC_SAMPLE_SIZE/(gFFTFreqIndex[0]);//改原始频率为100k
                //__BKPT();
                TIMER_val=(TIMER_val-(uint32_t)TIMER_val>=0.5)?(uint32_t)TIMER_val+1:(uint32_t)TIMER_val;
                DL_TimerA_setLoadValue(TIMER_0_INST,TIMER_val-1);
                DL_TimerA_startCounter(TIMER_0_INST);


                break;
            }
            
            if(fft_flag>0)
            {
                fft_flag--;
                // THD_after_goertzel(gADCSamples,gFFTFreqIndex, harmonic_magnitude);
                THD_calculation();
                if(THD>0.55)
                    fft_flag++;
                else 
                    THD_LOAD[fft_flag]=THD;
                //__BKPT();
                DL_TimerA_startCounter(TIMER_0_INST);
                break;
            }
            else 
            {
                THD=(THD_LOAD[0]+THD_LOAD[1]+THD_LOAD[2]+THD_LOAD[3])/4*100;//% mode
                
                
                for(int i=0;i<4;i++)
                {
                    harmonic_magnitude[i]/=gFFTmaxValue;//归一化
                }
                wave_rebuild();
                                                    
                {
                //mxf
                    SendNumF32(harmonic_magnitude[0]);//5个Byte
                    SendNumF32(harmonic_magnitude[1]);//5个Byte
                    SendNumF32(harmonic_magnitude[2]);//5个Byte
                    SendNumF32(harmonic_magnitude[3]);//5个Byte
                    
                    SendNumF32(THD);//5个Byte
                    SendNumF32(gFFTmaxValue);//5个Byte
                    SendNumF32(TIMER_val);//5个Byte
                }
                {
                    sendstring(10,"1");
                    sendstring(11,"%.2f",harmonic_magnitude[0]);
                    sendstring(12,"%.2f",harmonic_magnitude[1]);
                    sendstring(13,"%.2f",harmonic_magnitude[2]);
                    sendstring(14,"%.2f",harmonic_magnitude[3]);
                    sendstring(20,"%.2f%%",THD);
                    for(int i=0;i<1024;i++)
                    {
                        sendwave((uint8_t)gADCSamples[i]);
                    }
     
                }
            }
            break;
        default:
            break;
    }
}
void UART_0_INST_IRQHandler()
{
    switch (DL_UART_Main_getPendingInterrupt(UART_0_INST)) 
    {
        case DL_UART_MAIN_IIDX_RX:
        
            receiveflag=DL_UART_Main_receiveData(UART_0_INST);
            //__BKPT();
            if(receiveflag==88)//flag condition here
            {
                receiveflag=0;
                sample_rate_flag=false;
                TIMER_val=30;
                fft_flag=4;//
                
                DL_TimerA_startCounter(TIMER_0_INST);
            }
            break;
        
        default: break;
    }
    
}



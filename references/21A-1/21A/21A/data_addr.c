#include "all.h"
#include "arm_math.h"

int32_t ave;
float32_t gFFTmaxValue;
uint16_t gFFTFreqIndex[5];
float32_t harmonic_magnitude[4];
float32_t THD;
void fft() 
{
    float32_t gFFTInput[ADC_SAMPLE_SIZE * 2], gFFTOutput[ADC_SAMPLE_SIZE];
    uint16_t gFFTmaxFreqIndex_to_load;
    ave = 0;
    for (int i = 0; i < ADC_SAMPLE_SIZE;i++) // not sure that whether to get off the bias
    {
        ave = ave + gADCSamples[i];
    }
    ave = ave / ADC_SAMPLE_SIZE;
    for (int i = 0; i < ADC_SAMPLE_SIZE; i++) {
        gFFTInput[i * 2] = (gADCSamples[i] - ave) * hanning_2048[i];
        gFFTInput[i * 2 + 1] = 0;
    }
    arm_cfft_f32(&arm_cfft_sR_f32_len2048, gFFTInput, 0, 1);
    arm_cmplx_mag_f32(gFFTInput, gFFTOutput, ADC_SAMPLE_SIZE);
    //__BKPT();
    for (int i = 0; i < ADC_SAMPLE_SIZE; i++) {
        if (!i)
        gFFTOutput[i] /= ADC_SAMPLE_SIZE;
        else
        gFFTOutput[i] /= ADC_SAMPLE_SIZE / 2;
    }

    arm_max_f32(gFFTOutput, ADC_SAMPLE_SIZE/2, &gFFTmaxValue,(uint32_t *)&gFFTmaxFreqIndex_to_load);
    //__BKPT();
    gFFTFreqIndex[0]=gFFTmaxFreqIndex_to_load;
    if (sample_rate_flag) 
    {
        for(int i=0;i<4;i++)
        {
            arm_max_f32(gFFTOutput+gFFTFreqIndex[0]*(i+2)-10, 21, harmonic_magnitude+i,(uint32_t *)&gFFTmaxFreqIndex_to_load);
            gFFTFreqIndex[i+1]=gFFTmaxFreqIndex_to_load;
        }

    }
    
}
void THD_calculation()
{
    
    float64_t mid_val=0;
    for (int i=0;i<4;i++)
    {
        mid_val+=harmonic_magnitude[i]*harmonic_magnitude[i];

    }
    THD=sqrt(mid_val)/gFFTmaxValue;
}

// 计算特定频率的Goertzel算法

// void THD_after_goertzel(uint16_t *window, uint16_t *gFFTFreqIndex,float32_t *harmonic_wave_magnitude) 
// {
//     long long sum_real, sum_imag;
//     float32_t coeff;
//     float64_t mid_val = 0;
//     uint16_t GoertzelSize = ADC_SAMPLE_SIZE /gFFTFreqIndex[0]* 10;//81 or ?
//     for (int k = 0; k < 4; k++) 
//     {
//         sum_real = 0.0;
//         sum_imag = 0.0;
//         coeff = 2.0 * PI * gFFTFreqIndex[k] / ADC_SAMPLE_SIZE;//81 or ?
//         for (int i = 0; i < GoertzelSize; i++) 
//         {
//             sum_real += (window[i] - ave) * hanning_2048[i] * arm_cos_f32(coeff * i) -
//                         sum_imag * arm_sin_f32(coeff * i);
//             sum_imag += (window[i] - ave) * hanning_2048[i] * arm_sin_f32(coeff * i) +
//                         sum_real * arm_cos_f32(coeff * i);
//         }

//         harmonic_wave_magnitude[k] =
//         sqrt(sum_imag * sum_imag + sum_real * sum_real) /GoertzelSize; // 幅值归一化
//         mid_val += harmonic_wave_magnitude[k] * harmonic_wave_magnitude[k];
//     }
//     THD = sqrt(mid_val) / gFFTmaxValue;
//     //__BKPT();
// }

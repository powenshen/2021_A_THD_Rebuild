#include "all.h"
#include "arm_math.h"
#include "ti_msp_dl_config.h"

//mxf
volatile uint8_t sendData = 0;
float b[5];
int m=0;

//mxf
double convert1(double val) 
{
    char buffer[128];
    sprintf(buffer, "%.*g", 4, val);
    return atof(buffer);
}//将任意val保留4位有效数字

float* get5parts(float NumF32, float *a)
{
    int flag = fabs(NumF32)/NumF32;//符号
    float base = convert1(fabs(NumF32));
    int index = 0;
    if(base>=10)
    {
        while(base>=10)
        {
            index++;
            base/=10;
        }
    }
    if(base<1&&base!=0){
        while(base<1)
        {
            index--;
            base*=10;
        }
    }
    if(base==0){
        base=0;
        index=0;
    }
    //base的范围是原本是[1,10),为了方便传输先保证没有小数
    int base_enlarged=base*1000;
    //此时base的范围[1000,10000)的整数,但是单个uint8装不下这么大
    //因此把int16拆分成两个int8,高8位存在a[0],低8位存在a[1]
    a[1]=base_enlarged%256;
    a[0]=(base_enlarged-a[1])/256;//底数绝对值
    //base=a[0]*256+a[1];
    a[2]=(flag+1)/2;//底数符号
    a[3]=abs(index);//指数绝对值
    a[4]=(abs(index)/index+1)/2;//指数符号
    return a;
}

void SendNumF32(float NumF32)//发送五个整型数字，代表一个浮点数
{

    get5parts(NumF32,b);
    for(m=0;m<=4;m++)
    {
        sendData=b[m];
        DL_UART_Main_transmitDataBlocking(UART_0_INST, sendData);
    }
    m=0;
}
//mxf
//mxf
void wave_rebuild()
{
    float32_t wave[1024];
    for (int i=0;i<1024;i++)
    {
   
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0xEE);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0xB1);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0x33);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0x09);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFC);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
        DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
        wave[i]=arm_sin_f32(2*PI/1024*i)+harmonic_magnitude[0]*arm_sin_f32(2*PI/1024*i*2)+harmonic_magnitude[1]*arm_sin_f32(2*PI/1024*i*3)+harmonic_magnitude[2]*arm_sin_f32(2*PI/1024*i*4)+harmonic_magnitude[3]*arm_sin_f32(2*PI/1024*i*5);
        wave[i]=wave[i]*70;
        gADCSamples[i]=wave[i]+127;
        // gADCSamples[i]=gADCSamples[i]<<8;
    }
}
void sendstring(uint8_t Serial_number,const char *format,...)
{
    va_list args;
    char buffer[64];
    char *str=buffer;
    // 初始化 va_list
    va_start(args, format);
    // 使用 vsprintf 格式化字符串
    vsprintf(buffer, format, args);
    va_end(args);
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xEE);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xB1);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x10);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,Serial_number);//shit
    while(*str!='\0')
    {
        DL_UART_Main_transmitDataBlocking(UART_1_INST,*str++);
    }
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFC);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
}
void sendwave(uint8_t data)
{
    // va_list args;
    // char buffer[64];
    // char *str=buffer;
    // // 初始化 va_list
    // va_start(args, format);
    // // 使用 vsprintf 格式化字符串
    // vsprintf(buffer, format, args);
    // va_end(args);
    // EE B1 32 00 00 00 09 00 00 01 7F FF FC FF FF 
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xEE);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xB1);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x32);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x09);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x00);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0x01);//shit
    
    DL_UART_Main_transmitDataBlocking(UART_1_INST,data);//shit
    // while(*str!='\0')
    // {
    //     DL_UART_Main_transmitDataBlocking(UART_1_INST,*str++);
    // }
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFC);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
    DL_UART_Main_transmitDataBlocking(UART_1_INST,0xFF);//shit
}


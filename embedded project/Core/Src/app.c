//
// Created by link on 2025/12/5.
// uart1 为信标，uart2 uart3
// uart1 2 3 使用DMA + 串口Idle 中断接收数据到各自的ringbuf, 最后在主循环中处理数据
// uart 4 使用写数据到ringbuf,再使用DMA 发送的方式发送数据到mqtt服务器

#include "main.h"
#include "usart.h"
#include "ringbuf.h"
#include "stream_getline.h"
#include "app.h"
#include <string.h>
#include <stdio.h>


#define UART1_DMA_BUF_SIZE   512     //$HHRNG 优先级最高
#define UART2_DMA_BUF_SIZE   512     //$GNTXT 优先级低
#define UART3_DMA_BUF_SIZE   512     //$GNGGA 优先级高
#define UART4_DMA_BUF_SIZE   512     //MQTT 发送 优先级中等

#define UART1_RING_BUF_SIZE  2048
#define UART2_RING_BUF_SIZE  2048
#define UART3_RING_BUF_SIZE  2048
#define UART4_RING_BUF_SIZE  2048

#define LINE_MAX_LEN         256

static uint8_t uart1_dma_buf[UART1_DMA_BUF_SIZE];
static uint8_t uart2_dma_buf[UART2_DMA_BUF_SIZE];
static uint8_t uart3_dma_buf[UART3_DMA_BUF_SIZE];
static uint8_t uart4_dma_buf[UART4_DMA_BUF_SIZE];

static uint8_t uart1_ring_mem[UART1_RING_BUF_SIZE];
static uint8_t uart2_ring_mem[UART2_RING_BUF_SIZE];
static uint8_t uart3_ring_mem[UART3_RING_BUF_SIZE];
static uint8_t uart4_ring_mem[UART4_RING_BUF_SIZE];

static ringbuf_t uart1_rx_rb;
static ringbuf_t uart2_rx_rb;
static ringbuf_t uart3_rx_rb;
static ringbuf_t uart4_tx_rb;

static stream_getline_ctx_t uart1_ctx;
static stream_getline_ctx_t uart2_ctx;
static stream_getline_ctx_t uart3_ctx;

static uint16_t uart1_last_pos = 0;
static uint16_t uart2_last_pos = 0;
static uint16_t uart3_last_pos = 0;

static uint8_t uart4_dma_busy = 0;

//=============== MQTT 发送数据  ==========

//触发 uart4 dma 发送 ringbuf 数据
void uart4_kick_tx(void)
{
    if (uart4_dma_busy)
        return;

    size_t len = ringbuf_read(&uart4_tx_rb,
                              uart4_dma_buf,
                              sizeof(uart4_dma_buf));
    if (len == 0)
        return;

    uart4_dma_busy = 1;
    HAL_UART_Transmit_DMA(&huart4,
                          uart4_dma_buf,
                          len);
}

void uart4_send(const uint8_t *data, size_t len)
{
    ringbuf_write(&uart4_tx_rb, data, len);
    uart4_kick_tx();
}


//=============== 不同数据类型处理 ==========

/* 按\r\n 分割字符串
* LG580p:
* $GNGGA,000115.000,,,,,0,00,99.99,,M,,M,,*4D
$GNRMC,000115.000,V,,,,,,,060180,,,N,V*23
$GNGLL,,,,,000115.000,V,N*61
$GNVTG,,T,,M,,N,,K,N*32
$GNGSA,A,1,,,,,,,,,,,,,99.99,99.99,99.99,1*33
$GNGSA,A,1,,,,,,,,,,,,,99.99,99.99,99.99,3*31
$GNGSA,A,1,,,,,,,,,,,,,99.99,99.99,99.99,4*36
$GNGSA,A,1,,,,,,,,,,,,,99.99,99.99,99.99,5*37
$GNGSA,A,1,,,,,,,,,,,,,99.99,99.99,99.99,6*34
$GPGSV,1,1,00,1*64
$GPGSV,1,1,00,6*63
$GPGSV,1,1,00,8*6D
$GAGSV,1,1,00,7*73
$GAGSV,1,1,00,2*76
$GAGSV,1,1,00,1*75
$GAGSV,1,1,00,5*71
$GBGSV,1,1,00,1*76
$GBGSV,1,1,00,B*05
$GBGSV,1,1,00,8*7F
$GBGSV,1,1,00,3*74
$GBGSV,1,1,00,5*72
$GBGSV,1,1,00,6*71
$GQGSV,1,1,00,1*65
$GQGSV,1,1,00,6*62
$GQGSV,1,1,00,8*6C
$GIGSV,1,1,00,1*7D
$PQTMTAR,1,000115.000,0,,,,,,,,,00*45
$GNTHS,,V*10
*/
void process_rtk_data(void)
{
    static char line[LINE_MAX_LEN];

    while (stream_getline(&uart3_rx_rb, &uart3_ctx,
                           line, sizeof(line)))
    {
        // if (!strncmp(line, "$GNGGA", 6) ||
        //     !strncmp(line, "$PQTMTAR", 8) ||
        //     !strncmp(line, "$GNTHS", 6))
        {
            uart4_send((uint8_t *)line, strlen(line));
        }
    }
}

/* 按\r\n 分割字符串
* $GNGGA,042940.000,3954.5815,N,11627.0177,E,1,15,0.67,174.4,M,-5.9,M,,*6B
* $GNGSA,A,3,11,23,21,16,09,18,07,08,30,26,27,,1.14,0.67,0.92,1*07
* $GNGSA,A,3,08,07,10,13,,,,,,,,,1.14,0.67,0.92,4*06
* $GPGSV,3,1,11,27,72,054,47,08,64,217,47,16,42,063,44,09,35,260,41,0*62
* $GPGSV,3,2,11,07,34,312,45,23,27,216,43,26,18,081,37,11,14,193,37,0*69
* $GPGSV,3,3,11,21,12,041,31,18,11,171,35,30,08,312,32,0*50
* $BDGSV,3,1,09,07,75,046,44,10,65,315,41,08,35,169,41,13,16,187,37,0*72
* $BDGSV,3,2,09,04,,,41,02,,,36,01,,,38,03,,,39,0*79
* $BDGSV,3,3,09,05,,,32,0*79
* $GNRMC,042940.000,A,3954.5815,N,11627.0177,E,0.00,0.00,150518,,,A,V*09
* $GNZDA,042940.000,15,05,2018,,*49
* $GNTXT,WARMUP,ANTENNA OK*26
*
 * */
void process_pps_data(void)
{
    static char line[LINE_MAX_LEN];

    while (stream_getline(&uart2_rx_rb, &uart2_ctx,
                           line, sizeof(line)))
    {
        if (!strncmp(line, "$GNTXT", 6))
        {
            uart4_send((uint8_t *)line, strlen(line));
        }
    }
}

/*
 * $HHRNG,12,20,-110,21,-110,22,-110,547
 * $HHRNG,12,20,22.78m,0.01499s,-9.5dB,21,22.65m,0.01490s,-5.2dB,22,21.89m,0.01440s,1.2dB,5323
 */
void process_acoustic_data(void)
{
    static char line[LINE_MAX_LEN];

    while (stream_getline(&uart1_rx_rb, &uart1_ctx,
                           line, sizeof(line)))
    {
        // if (!strncmp(line, "$HHRNG", 6))
        {
            uart4_send((uint8_t *)line, strlen(line));

            HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
        }
    }
}

//app init
void app_init(void)
{
    //4G PWR 使能
    HAL_GPIO_WritePin(ML307_PWR_GPIO_Port, ML307_PWR_Pin, GPIO_PIN_SET);
    HAL_Delay(1000);

    //初始化环形缓冲区
    ringbuf_init(&uart1_rx_rb, uart1_ring_mem, UART1_RING_BUF_SIZE);
    ringbuf_init(&uart2_rx_rb, uart2_ring_mem, UART2_RING_BUF_SIZE);
    ringbuf_init(&uart3_rx_rb, uart3_ring_mem, UART3_RING_BUF_SIZE);
    ringbuf_init(&uart4_tx_rb, uart4_ring_mem, UART4_RING_BUF_SIZE);

    //初始化行接收
    stream_getline_init(&uart1_ctx);
    stream_getline_init(&uart2_ctx);
    stream_getline_init(&uart3_ctx);

    //空闲中断DMA 接收不定长数据
    HAL_UARTEx_ReceiveToIdle_DMA(&huart1, uart1_dma_buf, UART1_DMA_BUF_SIZE); // 信标测距
    HAL_UARTEx_ReceiveToIdle_DMA(&huart2, uart2_dma_buf, UART2_DMA_BUF_SIZE); // 高精度时钟
    HAL_UARTEx_ReceiveToIdle_DMA(&huart3, uart3_dma_buf, UART3_DMA_BUF_SIZE); // RTK信息
}

// app loop
void app_task(void)
{
    process_acoustic_data();
    process_pps_data();
    process_rtk_data();
}

// uart tx irq
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart4)
    {
        uart4_dma_busy = 0;
        uart4_kick_tx();   // 继续发剩余数据
    }
}

static const char *uart_name_from_handle(UART_HandleTypeDef *huart)
{
    if (huart == &huart1) return "UART1";
    if (huart == &huart2) return "UART2";
    if (huart == &huart3) return "UART3";
    if (huart == &huart4) return "UART4";
    return "UART?";
}


// uart rx irq (circular dma + idle)
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    uint16_t curr_pos, len;

    if (huart == &huart1)
    {
        curr_pos = UART1_DMA_BUF_SIZE - __HAL_DMA_GET_COUNTER(huart->hdmarx);
        if (curr_pos >= uart1_last_pos)
            len = curr_pos - uart1_last_pos;
        else
            len = UART1_DMA_BUF_SIZE - uart1_last_pos + curr_pos;

        if (len > 0)
        {
            if (uart1_last_pos + len <= UART1_DMA_BUF_SIZE)
            {
                // 数据未跨界
                ringbuf_write(&uart1_rx_rb, &uart1_dma_buf[uart1_last_pos], len);
            }
            else
            {
                // 数据跨界
                uint16_t first_part = UART1_DMA_BUF_SIZE - uart1_last_pos;
                ringbuf_write(&uart1_rx_rb, &uart1_dma_buf[uart1_last_pos], first_part);
                ringbuf_write(&uart1_rx_rb, &uart1_dma_buf[0], len - first_part);
            }
        }

        uart1_last_pos = curr_pos;
    }
    else if (huart == &huart2)
    {
        curr_pos = UART2_DMA_BUF_SIZE - __HAL_DMA_GET_COUNTER(huart->hdmarx);
        if (curr_pos >= uart2_last_pos)
            len = curr_pos - uart2_last_pos;
        else
            len = UART2_DMA_BUF_SIZE - uart2_last_pos + curr_pos;

        if (len > 0)
        {
            if (uart2_last_pos + len <= UART2_DMA_BUF_SIZE)
                ringbuf_write(&uart2_rx_rb, &uart2_dma_buf[uart2_last_pos], len);
            else
            {
                uint16_t first_part = UART2_DMA_BUF_SIZE - uart2_last_pos;
                ringbuf_write(&uart2_rx_rb, &uart2_dma_buf[uart2_last_pos], first_part);
                ringbuf_write(&uart2_rx_rb, &uart2_dma_buf[0], len - first_part);
            }
        }

        uart2_last_pos = curr_pos;
    }
    else if (huart == &huart3)
    {
        curr_pos = UART3_DMA_BUF_SIZE - __HAL_DMA_GET_COUNTER(huart->hdmarx);
        if (curr_pos >= uart3_last_pos)
            len = curr_pos - uart3_last_pos;
        else
            len = UART3_DMA_BUF_SIZE - uart3_last_pos + curr_pos;

        if (len > 0)
        {
            if (uart3_last_pos + len <= UART3_DMA_BUF_SIZE)
                ringbuf_write(&uart3_rx_rb, &uart3_dma_buf[uart3_last_pos], len);
            else
            {
                uint16_t first_part = UART3_DMA_BUF_SIZE - uart3_last_pos;
                ringbuf_write(&uart3_rx_rb, &uart3_dma_buf[uart3_last_pos], first_part);
                ringbuf_write(&uart3_rx_rb, &uart3_dma_buf[0], len - first_part);
            }
        }

        uart3_last_pos = curr_pos;
    }
}

void log_uart_error(UART_HandleTypeDef *huart)
{
    uint32_t err = huart->ErrorCode;
    char msg[64];

    const char *uart_name = uart_name_from_handle(huart);

    if (err & HAL_UART_ERROR_ORE)
    {
        snprintf(msg, sizeof(msg), "%s ORE Error\r\n", uart_name);
        uart4_send((uint8_t *)msg, strlen(msg));
    }

    if (err & HAL_UART_ERROR_NE)
    {
        snprintf(msg, sizeof(msg), "%s NE Error\r\n", uart_name);
        uart4_send((uint8_t *)msg, strlen(msg));
    }

    if (err & HAL_UART_ERROR_FE)
    {
        snprintf(msg, sizeof(msg), "%s FE Error\r\n", uart_name);
        uart4_send((uint8_t *)msg, strlen(msg));
    }

    if (err & HAL_UART_ERROR_PE)
    {
        snprintf(msg, sizeof(msg), "%s PE Error\r\n", uart_name);
        uart4_send((uint8_t *)msg, strlen(msg));
    }

    if (err & HAL_UART_ERROR_DMA)
    {
        snprintf(msg, sizeof(msg), "%s DMA Error\r\n", uart_name);
        uart4_send((uint8_t *)msg, strlen(msg));
    }
}

// uart err irq
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    log_uart_error(huart);  // todo: print error

    if(huart->ErrorCode & HAL_UART_ERROR_ORE)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
    }

    if(huart->ErrorCode & HAL_UART_ERROR_FE)
    {
        __HAL_UART_CLEAR_FEFLAG(huart);
    }

    if(huart->ErrorCode & HAL_UART_ERROR_NE)
    {
        __HAL_UART_CLEAR_NEFLAG(huart);
    }

    if(huart->ErrorCode & HAL_UART_ERROR_PE)
    {
        __HAL_UART_CLEAR_PEFLAG(huart);
    }

    //重启接收
    if (huart == &huart1)
    {
        uart1_last_pos = 0;
        HAL_UARTEx_ReceiveToIdle_DMA(&huart1, uart1_dma_buf, UART1_DMA_BUF_SIZE);
    }
    else if (huart == &huart2)
    {
        uart2_last_pos = 0;
        HAL_UARTEx_ReceiveToIdle_DMA(&huart2, uart2_dma_buf, UART2_DMA_BUF_SIZE);
    }
    else if (huart == &huart3)
    {
        uart3_last_pos = 0;
        HAL_UARTEx_ReceiveToIdle_DMA(&huart3, uart3_dma_buf, UART3_DMA_BUF_SIZE);
    }
}

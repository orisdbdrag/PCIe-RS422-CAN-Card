#include "main.h"
#include "fdcan.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
/* USER CODE END Includes */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MAX_CMD_LEN     8
#define RX_BUF_SIZE     64
#define CMD_QUEUE_SIZE  16
#define CMD_QUEUE_BYTES 64
/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
volatile uint32_t led_timer = 0;
volatile uint32_t blink_timer = 0;
volatile uint8_t blink_active = 0;

uint8_t rx_buffer[RX_BUF_SIZE] = {0};
volatile uint8_t buffer_head = 0;
volatile uint8_t buffer_tail = 0;

uint8_t cmd_buf[MAX_CMD_LEN] = {0};
uint8_t cmd_len = 0;

typedef struct {
    uint8_t data[MAX_CMD_LEN];
    uint8_t len;
} CanCmd_t;

CanCmd_t cmd_queue[CMD_QUEUE_SIZE];
volatile uint8_t queue_head = 0;
volatile uint8_t queue_tail = 0;
volatile uint8_t queue_count = 0;

volatile uint8_t rx_index = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
void Buffer_Push(uint8_t byte);
uint8_t Buffer_Pop(void);
uint8_t Buffer_IsEmpty(void);
void Buffer_Process(void) __attribute__((section("ramfunc")));
void UART_SendString(char* str);
void CAN_Send_Now(uint8_t* data, uint8_t len);
void CAN_Process_Queue(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

void UART_SendString(char* str)
{
    while (*str)
    {
        while (!(USART1->ISR & USART_ISR_TXE_TXFNF));
        USART1->TDR = *str++;
    }
    while (!(USART1->ISR & USART_ISR_TC));
}

void Buffer_Push(uint8_t byte)
{
    uint8_t next_head = (buffer_head + 1) % RX_BUF_SIZE;
    if (next_head != buffer_tail)
    {
        rx_buffer[buffer_head] = byte;
        buffer_head = next_head;
    }
}

uint8_t Buffer_Pop(void)
{
    uint8_t byte = 0;
    if (buffer_tail != buffer_head)
    {
        byte = rx_buffer[buffer_tail];
        buffer_tail = (buffer_tail + 1) % RX_BUF_SIZE;
    }
    return byte;
}

uint8_t Buffer_IsEmpty(void)
{
    return (buffer_tail == buffer_head);
}

/**
  * @brief Immediately transmits a frame via FDCAN or pushes it to the queue if busy.
  */
void CAN_Send_Now(uint8_t* data, uint8_t len)
{
    if (len == 0 || len > 8) return;

    /* Wait for Tx Buffer availability (max 1000 attempts) */
    uint32_t timeout = 1000;
    while ((FDCAN1->TXBRP & (1U << 0)) != 0)
    {
        if (--timeout == 0)
        {
            /* CAN is busy — push message to queue */
            uint8_t next_tail = (queue_tail + 1) % CMD_QUEUE_SIZE;
            if (next_tail != queue_head)
            {
                for (uint8_t i = 0; i < len; i++) {
                    cmd_queue[queue_tail].data[i] = data[i];
                }
                cmd_queue[queue_tail].len = len;
                queue_tail = next_tail;
                queue_count++;
            }
            return;
        }
    }

    /* CAN is free — transmit immediately */
    uint32_t w2_low  = ((uint32_t)data[0] << 0)  |
                       ((uint32_t)data[1] << 8)  |
                       ((uint32_t)data[2] << 16) |
                       ((uint32_t)data[3] << 24);

    uint32_t w3_high = ((uint32_t)data[4] << 0)  |
                       ((uint32_t)data[5] << 8)  |
                       ((uint32_t)data[6] << 16) |
                       ((uint32_t)data[7] << 24);

    volatile uint32_t *can_fifo = (volatile uint32_t *)(hfdcan1.msgRam.TxFIFOQSA);

    can_fifo[0] = (0x100UL << 18);
    can_fifo[1] = ((uint32_t)len << 16);
    can_fifo[2] = w2_low;
    can_fifo[3] = w3_high;

    FDCAN1->TXBAR = (1U << 0);
}

/**
  * @brief Pushes a command to the fallback queue.
  */
uint8_t Queue_Push(uint8_t* data, uint8_t len)
{
    uint8_t next_tail = (queue_tail + 1) % CMD_QUEUE_SIZE;
    if (next_tail == queue_head) return 0;

    for (uint8_t i = 0; i < len; i++) {
        cmd_queue[queue_tail].data[i] = data[i];
    }
    cmd_queue[queue_tail].len = len;
    queue_tail = next_tail;
    queue_count++;
    return 1;
}

/**
  * @brief Pops a command from the fallback queue.
  */
uint8_t Queue_Pop(uint8_t* data, uint8_t* len)
{
    if (queue_head == queue_tail) return 0;

    *len = cmd_queue[queue_head].len;
    for (uint8_t i = 0; i < *len; i++) {
        data[i] = cmd_queue[queue_head].data[i];
    }
    queue_head = (queue_head + 1) % CMD_QUEUE_SIZE;
    queue_count--;
    return 1;
}

/**
  * @brief Processes pending commands in the CAN transmission queue.
  */
void CAN_Process_Queue(void)
{
    if (FDCAN1->TXBRP & (1U << 0)) return;

    if (queue_count > 0)
    {
        uint8_t data[MAX_CMD_LEN];
        uint8_t len;

        if (Queue_Pop(data, &len))
        {
            CAN_Send_Now(data, len);
        }
    }
}

/**
  * @brief Main UART ring buffer parser and command dispatcher.
  */
__attribute__((section("ramfunc"))) void Buffer_Process(void)
{
    while (!Buffer_IsEmpty())
    {
        uint8_t byte = Buffer_Pop();

        if (byte == '\n')
        {
            if (cmd_len > 0)
            {
                CAN_Send_Now(cmd_buf, cmd_len);
                UART_SendString("ok\n");

                /* Turn on activity LED (PD1) */
                GPIOD->BSRR = GPIO_BSRR_BS1;
                blink_active = 1;
                blink_timer = HAL_GetTick();
            }
            cmd_len = 0;
        }
        else if (byte != '\r')
        {
            if (cmd_len < MAX_CMD_LEN)
            {
                cmd_buf[cmd_len++] = byte;
            }
        }
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
    HAL_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_FDCAN1_Init();
    MX_USART1_UART_Init();

    /* USER CODE BEGIN 2 */
    //UART_SendString("UART-CAN Bridge Started\r\n");

    /* Enable GPIOD clock and configure PD0, PD1 as outputs */
    RCC->IOPENR |= RCC_IOPENR_GPIODEN;
    GPIOD->MODER &= ~(GPIO_MODER_MODE0 | GPIO_MODER_MODE1);
    GPIOD->MODER |= (GPIO_MODER_MODE0_0 | GPIO_MODER_MODE1_0);
    GPIOD->BRR = (GPIO_BSRR_BS0 | GPIO_BSRR_BS1);

    /* Configure USART1 hardware FIFO */
    USART1->CR1 |= USART_CR1_FIFOEN;
    USART1->CR2 &= ~(3U << 24);
    USART1->CR2 |= (0U << 24);
    USART1->CR2 &= ~(3U << 22);
    USART1->CR2 |= (0U << 22);
    USART1->RQR |= USART_RQR_RXFRQ;
    USART1->RQR |= USART_RQR_TXFRQ;

    /* Enable UART interrupts and start FDCAN */
    USART1->CR1 |= USART_CR1_RXNEIE_RXFNEIE;
    USART1->CR2 &= ~USART_CR2_ADD;
    USART1->CR2 |= (10 << USART_CR2_ADD_Pos);
    USART1->CR1 |= USART_CR1_CMIE;

    HAL_FDCAN_Start(&hfdcan1);
    HAL_FDCAN_ActivateNotification(&hfdcan1, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0);

    //UART_SendString("Ready\r\n");
    /* USER CODE END 2 */

    /* Infinite loop */
    /* USER CODE BEGIN WHILE */
    while (1)
    {
        Buffer_Process();
        CAN_Process_Queue();

        /* Heartbeat LED toggle every 50 ms */
        if (HAL_GetTick() - led_timer >= 50)
        {
            led_timer = HAL_GetTick();
            GPIOD->ODR ^= GPIO_PIN_0;
        }

        /* Turn off activity LED (PD1) after 100 ms */
        if (blink_active && (HAL_GetTick() - blink_timer >= 100))
        {
            GPIOD->BRR = GPIO_BSRR_BS1;
            blink_active = 0;
        }
        /* USER CODE END WHILE */

        /* USER CODE BEGIN 3 */
    }
    /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
    RCC_OscInitStruct.PLL.PLLN = 8;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV5;
    RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                | RCC_CLOCKTYPE_PCLK1;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
    {
        Error_Handler();
    }

//    /* Configure SysTick to 1 ms (64 MHz / 1000) */
//    HAL_SYSTICK_Config(HAL_RCC_GetHCLKFreq() / 1000);
//    HAL_SYSTICK_CLKSourceConfig(SYSTICK_CLKSOURCE_HCLK);
//    HAL_NVIC_SetPriority(SysTick_IRQn, 0, 0);
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
    __disable_irq();
    while (1)
    {
    }
}

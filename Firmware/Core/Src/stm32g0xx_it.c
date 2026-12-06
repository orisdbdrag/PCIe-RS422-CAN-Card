/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32g0xx_it.c
  * @brief   Interrupt Service Routines.
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "stm32g0xx_it.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "fdcan.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN TD */

/* USER CODE END TD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
extern uint8_t rx_buffer[];
extern volatile uint8_t buffer_head;
extern volatile uint8_t buffer_tail;
extern volatile uint8_t rx_index;

void Buffer_Push(uint8_t byte);
void UART_SendString(char* str);
/* USER CODE END PV */

/* External variables --------------------------------------------------------*/
extern FDCAN_HandleTypeDef hfdcan1;
extern UART_HandleTypeDef huart1;
extern TIM_HandleTypeDef htim15;

/* USER CODE BEGIN EV */

/* USER CODE END EV */

/******************************************************************************/
/*           Cortex-M0+ Processor Interruption and Exception Handlers          */
/******************************************************************************/

void NMI_Handler(void)
{
    while (1) {}
}

void HardFault_Handler(void)
{
    while (1) {}
}

void SVC_Handler(void)
{
}

void PendSV_Handler(void)
{
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

/******************************************************************************/
/* STM32G0xx Peripheral Interrupt Handlers                                    */
/******************************************************************************/


/**
  * @brief FDCAN1 Interrupt 0 handler (RX FIFO 0 new message).
  */
void TIM16_FDCAN_IT0_IRQHandler(void)
{
    /* USER CODE BEGIN TIM16_FDCAN_IT0_IRQn 0 */

    /* Check if a new message arrived in RX FIFO 0 */
    if (FDCAN1->IR & FDCAN_IR_RF0N)
    {
        FDCAN1->IR = FDCAN_IR_RF0N;

        FDCAN_RxHeaderTypeDef RxHeader;
        uint8_t RxData[8] = {0};

        if (HAL_FDCAN_GetRxMessage(&hfdcan1, FDCAN_RX_FIFO0, &RxHeader, RxData) == HAL_OK)
        {
            /* Filter incoming frames by ID 0x105 and DLC = 2 bytes */
            if (RxHeader.Identifier == 0x105 && RxHeader.DataLength == FDCAN_DLC_BYTES_2)
            {
                /* Extract LED states from command nibbles */
                uint8_t led1_state = RxData[0] & 0x0FU;
                uint8_t led0_state = (RxData[0] >> 4U) & 0x0FU;
                uint8_t led2_state = (RxData[1] >> 4U) & 0x0FU;

                uint32_t pins_to_on  = 0;
                uint32_t pins_to_off = 0;

                if (led0_state == 1) pins_to_on  |= GPIO_BSRR_BS0;
                else                 pins_to_off |= GPIO_BSRR_BS0;

                if (led1_state == 1) pins_to_on  |= GPIO_BSRR_BS1;
                else                 pins_to_off |= GPIO_BSRR_BS1;

                if (led2_state == 1) pins_to_on  |= GPIO_BSRR_BS2;
                else                 pins_to_off |= GPIO_BSRR_BS2;

                /* Active-low LEDs: write to BRR to turn ON, BSRR to turn OFF */
                GPIOA->BRR  = pins_to_on;
                GPIOA->BSRR = pins_to_off;
            }
        }
    }

    /* USER CODE END TIM16_FDCAN_IT0_IRQn 0 */
}

void TIM17_FDCAN_IT1_IRQHandler(void)
{
    /* USER CODE BEGIN TIM17_FDCAN_IT1_IRQn 0 */

    /* USER CODE END TIM17_FDCAN_IT1_IRQn 0 */
    HAL_FDCAN_IRQHandler(&hfdcan1);
    /* USER CODE BEGIN TIM17_FDCAN_IT1_IRQn 1 */

    /* USER CODE END TIM17_FDCAN_IT1_IRQn 1 */
}

/**
  * @brief USART1 global interrupt handler with hardware FIFO support.
  */
void USART1_IRQHandler(void)
{
    /* USER CODE BEGIN USART1_IRQn 0 */

    /* Clear overrun, noise, and framing error flags immediately */
    if (USART1->ISR & (USART_ISR_ORE | USART_ISR_NE | USART_ISR_FE))
    {
        USART1->ICR = (USART_ICR_ORECF | USART_ICR_NECF | USART_ICR_FECF);
    }

    /* Drain hardware RX FIFO into the software ring buffer */
    if (USART1->ISR & USART_ISR_RXNE_RXFNE)
    {
        while (USART1->ISR & USART_ISR_RXNE_RXFNE)
        {
            uint8_t byte = (uint8_t)(USART1->RDR);
            Buffer_Push(byte);
        }
    }

    /* Clear Character Match ('\n') interrupt flag */
    if (USART1->ISR & USART_ISR_CMF)
    {
        USART1->ICR = USART_ICR_CMCF;
    }

    /* USER CODE END USART1_IRQn 0 */
}

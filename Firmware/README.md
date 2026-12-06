# STM32G0B1 UART-to-CAN Bridge (PCIe Isolated RS422 + CAN Card)

High-speed, ultra-low-latency **UART to Classic CAN (1 Mbps)** bridge firmware built for the **STM32G0B1CBT6** microcontroller.

This firmware runs on the auxiliary CAN channel of a custom **PCIe expansion card** designed for high-speed SMT / OpenPnP motion control systems:
* **PCIe Bridge:** Exar **XR17V352** dual-channel PCIe UART controller (eliminates USB polling latency).
* **Channel 1:** Full-duplex isolated RS422 with hardware RTS/CTS flow control (`CA-IS3086WX`) for the main motion controller.
* **Channel 2 (This Firmware):** Isolated CAN interface implemented via **STM32G0B1CBT6** paired with an isolated **CA-IS2062A** CAN transceiver.

---

## Key Features

* **Deterministic Low-Latency Pipeline:** Direct UART connection to the **Exar XR17V352** PCIe UART paired with STM32 hardware RX FIFO (`FIFOEN`) and Character Match (`\n`) interrupts.
* **Zero-Wait-State RAM Execution:** The main packet parser (`Buffer_Process`) executes directly from SRAM (`ramfunc`) to eliminate Flash read latency.
* **Direct Message RAM Access:** Outgoing CAN frames are written directly into `FDCAN1` Tx FIFO/Queue Message RAM (`TxFIFOQSA`), bypassing HAL transmission overhead.
* **Fallback Transmission Queue:** Includes a 16-message software queue (`cmd_queue`) to buffer frames during temporary CAN bus congestion.
* **Visual Status Indicators:**
  * `PD0`: Heartbeat LED (toggles every 50 ms).
  * `PD1`: Activity LED (flashes for 100 ms upon successful UART-to-CAN frame dispatch).

---

## Hardware & Clock Configuration

* **MCU:** STM32G0B1CBT6
* **CAN Transceiver:** Isolated CA-IS2062A
* **Host Interface:** Exar XR17V352 Dual PCIe UART (256-byte hardware FIFOs)
* **External Crystal (HSE):** 16 MHz
* **System Clock (SYSCLK / HCLK / PCLK1):** 64 MHz (`HSE 16 MHz / PLLM 1 * PLLN 8 / PLLR 2`)
* **USART1 (115200 baud, 8N1):**
  * `PA9` — `USART1_TX`
  * `PA10` — `USART1_RX`
* **FDCAN1 (Classic CAN mode, 1 Mbps):**
  * `PB8` — `FDCAN1_RX`
  * `PB9` — `FDCAN1_TX`
  * **Bit Timing:** 64 MHz clock, `Prescaler = 4`, `TimeSeg1 = 11`, `TimeSeg2 = 4` (16 TQ per bit, 75% sample point, **1 Mbps** nominal bitrate).
* **Status LEDs:**
  * `PD0` — System Heartbeat
  * `PD1` — TX Activity Indicator

---

## Communication Protocol (UART → CAN)

### Frame Formatting & Payload Length
1. **Delimiter:** Every command sent over UART must end with a Line Feed character (`\n`, `0x0A`). Carriage Return (`\r`, `0x0D`) is automatically ignored.
2. **Payload Capacity:** Maximum CAN payload is **8 bytes** (Classic CAN standard).
3. **Line Endings Excluded:** Neither `\n` nor `\r` is included in the CAN frame payload or counted toward the 8-byte limit. They act strictly as packet delimiters.
   * *Example:* Sending `0x01 0x02 0x03 0x0A` (`\n`) transmits a **3-byte** CAN frame (`DLC = 3`) containing `[0x01, 0x02, 0x03]`.
   * *Truncation:* If more than 8 data bytes are sent before `\n`, only the first 8 bytes are captured; extra bytes are discarded until the next `\n`.
4. **CAN Frame Parameters:**
   * **CAN ID:** `0x100` (Standard 11-bit ID)
   * **Frame Format:** Classic CAN (`FDCAN_FRAME_CLASSIC`)
   * **Bitrate:** 1 Mbps (1000 kbps)
   * **Data Length Code (DLC):** `1` to `8` bytes (matches actual received byte count)
5. **Acknowledgment:** Upon queuing/sending the CAN frame, the bridge responds over UART with:
   ```text
   ok\n
   ```

---

## CAN Feedback Demonstration (`CAN → GPIO`)

The `TIM16_FDCAN_IT0_IRQHandler` interrupt routine includes a demonstration handler for incoming CAN messages:

* **Filter:** Listens for Standard CAN ID **`0x105`** with **`DLC = 2`**.
* **Bit Mapping:** Extracts nibbles from the 2-byte payload to control active-low outputs on `GPIOA`:
  * `PA0`: High nibble of Byte 0 (`(RxData[0] >> 4) & 0x0F`)
  * `PA1`: Low nibble of Byte 0 (`RxData[0] & 0x0F`)
  * `PA2`: High nibble of Byte 1 (`(RxData[1] >> 4) & 0x0F`)

> **Hardware Note:** On the current custom PCIe PCB revision, pins **`PA0`, `PA1`, and `PA2` are not routed** to physical LEDs or headers. This CAN-to-GPIO feedback logic is kept in the firmware strictly as a reference template for handling incoming CAN frames.

---

## Project Structure

* `Core/Src/main.c` — System clock setup (16 MHz HSE → 64 MHz), hardware FIFO initialization, ring buffer parser, and direct FDCAN TX routines.
* `Core/Src/stm32g0xx_it.c` — Interrupt service routines for `USART1` (RX FIFO + Character Match) and `FDCAN1` (RX FIFO 0).
* `Core/Src/fdcan.c` — `FDCAN1` peripheral timing (1 Mbps) and GPIO (`PB8`/`PB9`) configuration.
* `Core/Src/usart.c` — `USART1` peripheral (`PA9`/`PA10`) and FIFO threshold configuration.
* `MDK-ARM/UART_CAN_BRIDGE.bin` & `UART_CAN_BRIDGE.hex` — Pre-compiled release firmware binaries ready for flashing.

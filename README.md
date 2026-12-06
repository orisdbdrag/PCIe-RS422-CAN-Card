# PCIe Isolated RS422 + Isolated CAN Expansion Card

Custom **PCI Express (x1)** expansion card designed for deterministic, ultra-low-latency communication in high-speed SMT / OpenPnP motion control systems and industrial automation.

By interfacing directly over the PCIe bus instead of USB-to-serial adapters, this board eliminates USB polling jitter and latency bottlenecks.

---

## Hardware Architecture

* **PCIe-to-UART Bridge:** **Exar XR17V352** dual-channel PCIe UART controller with 256-byte hardware FIFOs (tested stable at up to **4 Mbps** with hardware RTS/CTS flow control).
* **Channel 1 — Isolated Full-Duplex RS422:**
  * Galvanically isolated differential interface built with **CA-IS3086WX** transceivers.
  * Dedicated differential pairs for **TX, RX, RTS, and CTS** (4 pairs total) for reliable high-speed hardware flow control with the main motion controller.
* **Channel 2 — Isolated Classic CAN (1 Mbps):**
  * Implemented as a deterministic **UART-to-CAN bridge** powered by an **STM32G0B1CBT6** MCU (16 MHz HSE crystal, 64 MHz core clock) and an isolated **CA-IS2062A** CAN transceiver.
  * Dedicated firmware documentation and source code are located in the [`Firmware/`](Firmware/README.md) directory.

---

## PCB Manufacturing & Impedance Control (KiCad)

The PCB design files (`Hardware/PCIe_EXAR.kicad_pro`) are created in **KiCad**.

* **Layer Count:** 4-layer PCB
* **Board Thickness:** 1.6 mm (standard PCIe edge connector thickness; **gold fingers + 30°/45° edge beveling** recommended).
* **Impedance Control:** Designed for PCIe differential pairs. When ordering fabrication (e.g., at JLCPCB), select **4-layer impedance control stackup with 3313 prepreg** (`JLC04161H-3313`):
  * **L1 / L4 (Outer Copper):** 1 oz (0.035 mm)
  * **Prepreg (PP):** 3313 (RC 57%, ~0.0994 mm / 3.91 mil)
  * **L2 / L3 (Inner Copper):** 0.5 oz (0.0152 mm)
  * **Core:** 1.265 mm (FR-4)

![PCB Stackup](Hardware/prep.png)

---

## Repository Structure

* [`Hardware/`](Hardware/) — KiCad project files (`.kicad_pro`, `.kicad_sch`, `.kicad_pcb`), custom symbol libraries, and production Gerber files (`Hardware/GERBER/`).
* [`Firmware/`](Firmware/) — Keil µVision project and source code for the **STM32G0B1** UART-to-CAN bridge ([Firmware README](Firmware/README.md)).

---

## License & Disclaimer

This project (both hardware design files and firmware) is released under the **MIT License** — see the [LICENSE](LICENSE) file for details.

> **Disclaimer:** The hardware and firmware are provided **"as is"**, without warranty of any kind. You are solely responsible for verifying the PCB design, electrical isolation, and safety before manufacturing or connecting the card to a host PC.

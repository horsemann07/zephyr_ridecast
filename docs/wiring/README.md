# RideCast — Phase 3.1: STM32H7B3I-DK ↔ TI BP-CC3351 Wiring

**Hardware:** STM32H7B3I-DK + TI BP-CC3351 BoosterPack + optional ST MB1280 fan-out board  
**Firmware target:** Zephyr 4.5.0 (`stm32h7b3i_dk`)  
**Environment:** Windows PowerShell  
**Status:** **Pin allocation selected; wiring, solder-bridge routing, electrical compatibility and firmware bring-up NOT YET VERIFIED.**

> **Do not connect or power the boards based solely on this table.** Check the STM32 main-board revision, solder bridges, TI voltage-selection jumpers and power configuration first. This document captures our agreed *candidate* layout; it is not a report of successful CC3351 communication.

## 1. Goal and decisions

Use the easy-to-access **Arduino Uno V3 digital headers** for most CC3351 signals. Reserve `D11` and `D12` for **UART4 BLE flow control**, so SPI2's data pins must move to **PC3 / PC2** on the **STMod+ / MB1280 fan-out** connector.

- **Wi-Fi:** SPI2 (`PA12`, `PC3`, `PC2`, `PI0`) plus IRQ (`PI9`) and reset (`PH9`).
- **BLE:** UART4 with hardware RTS/CTS (`PH13`, `PH14`, `PB15`, `PB14`).
- **Ground:** one common ground connection between the two separately powered boards.
- **Preserved:** STM32 LCD/touch and USART1 ST-LINK console (`PA9`, `PA10`).
- **Not part of this test:** onboard Inventek Wi-Fi; it shares SPI2 and its electrical interaction must be checked.

The STM32 Arduino headers **are not mechanically or electrically pin-compatible** with the TI BoosterPack headers. Use identified jumper wires; **do not directly plug the CC3351 onto the Arduino connectors**.

## 2. Wiring diagram

![Proposed STM32H7B3I-DK ↔ BP-CC3351 connection diagram](assets/cc3351_stm32_wiring.png)

A vector version of the diagram is also supplied as [`assets/cc3351_stm32_wiring.svg`](assets/cc3351_stm32_wiring.svg). The arrows in signal names indicate **logical data flow**; all connections are point-to-point wires. `P1` on the **TI** board and `P1` on the **STM32 STMod+** connector are *different connectors*.

## 3. Complete signal-by-signal wiring table

### 3.1 CC3351 Wi-Fi over SPI2

| Purpose | TI CC3351 header / signal | STM32 MCU pin | STM32 physical connection | Notes |
|---|---|---|---|---|
| SPI clock | **P1.7** — `SDIO_CLK_3V3` | **PA12** | **D13**, Arduino **CN10 pin 6** | Host clock output |
| SPI MOSI / PICO | **P2.15** — `SDIO_CMD_3V3` | **PC3** | **STMod+ P1 pin 2** → MB1280 **CN9 pad 4** | Host → CC3351 |
| SPI MISO / POCI | **P2.14** — `SDIO_D0_3V3` | **PC2** | **STMod+ P1 pin 3** → MB1280 **CN9 pad 3** | CC3351 → host |
| SPI chip select | **P2.18** — `SDIO_D3_3V3` | **PI0** | **D10**, Arduino **CN10 pin 3** | Host-controlled CS |

**Why not Arduino D11/D12 for SPI?** Those physical pins are `PB15`/`PB14`, and we are allocating them to **UART4 CTS/RTS**, respectively. A single STM32 pad cannot serve SPI2 and UART4 simultaneously.

### 3.2 CC3351 Wi-Fi control signals

| Purpose | TI CC3351 header / signal | STM32 MCU pin | STM32 physical connection | Notes |
|---|---|---|---|---|
| Wi-Fi IRQ | **P1.8** — `IRQ_WL_3V3` | **PI9** | **D2**, Arduino **CN11 pin 3** | STM32 interrupt input |
| Reset | **P1.5** — `LP_RESET` | **PH9** | **D3**, Arduino **CN11 pin 4** | STM32 output; CC3351 reset **active low** |

### 3.3 CC3351 BLE HCI via UART4 (four-wire)

| Purpose | TI CC3351 header / signal | STM32 MCU pin | STM32 physical connection | Direction |
|---|---|---|---|---|
| STM32 receives BLE data | **P1.3** — `UART_TX_3V3` | **PH14**, UART4 RX | **D0**, Arduino **CN11 pin 1** | CC3351 TX → STM32 RX |
| STM32 sends BLE data | **P1.4** — `UART_RX_3V3` | **PH13**, UART4 TX | **D1**, Arduino **CN11 pin 2** | STM32 TX → CC3351 RX |
| STM32 receives BLE flow control | **P2.36** — `UART_RTS_3V3` | **PB15**, UART4 CTS | **D11**, Arduino **CN10 pin 4** | CC3351 RTS → STM32 CTS |
| STM32 drives BLE flow control | **P2.37** — `UART_CTS_3V3` | **PB14**, UART4 RTS | **D12**, Arduino **CN10 pin 5** | STM32 RTS → CC3351 CTS |

UART4 hardware flow-control pin functions are documented in **UM2569 Table 27**. The exact UART4 pinctrl node and driver support must be verified when creating the Zephyr overlay.

### 3.4 Ground, power, and optional signals

| Item | Connection / decision |
|---|---|
| **Common ground — required** | STM32 **CN19 pin 6 or 7 (`GND`)** ↔ CC3351 **P1.22 (`GND`)** or **P2.20 (`GND`)**. |
| **CC3351 power — proposed** | Supply the TI board through **its USB J7**, after checking J6/J8 and other power-path jumpers against TI documentation. |
| **STM32 power — existing** | Keep the STM32 powered by **ST-LINK CN14** (with appropriate JP1 position). |
| **Do not bridge supply rails** | **Do not** wire the STM32's `3V3` or `+5V` header to the BoosterPack's VCC pins while using separate USB supplies unless the complete board power-path configuration has been validated. |
| **I/O level** | Check TI **J12/J13/J14** and set host I/O level to **3.3 V** per the markings and TI guide. Never apply 5 V to STM32 GPIO signals. |
| **Slow clock** | No wire planned to TI **P2.19**. The BoosterPack includes its own 32.768 kHz slow-clock oscillator in the documented configuration. |
| **BLE IRQ** | TI **P2.11** (`IRQ_BLE`) is **not allocated** in this UART HCI proof-of-concept. Verify whether the selected BLE driver actually needs it before firmware integration. |

TI documents a Wi-Fi peak-current demand that can approach **500 mA**; do not assume the STM32's 3.3 V expansion output can power the CC3351 BoosterPack. The MB1280's onboard regulator is **not** our CC3351 power supply.

## 4. What the MB1280 fan-out board changes

Instead of trying to grab `PC2` and `PC3` from the STM32's small STMod+ connector directly, attach the **ST MB1280 fan-out** to the STM32 STMod+ connector (if your specific board revision permits full insertion) and use its **2.54 mm breadboard breakout pads**.

| STM32 MCU | Main-board STMod+ `P1` | MB1280 breakout | Marking / function |
|---|---|---|---|
| **PC3** | Pin **2** | **CN9 pad 4** | `MOSIp / TX` (set STM32 connection to **SPI2 MOSI**) |
| **PC2** | Pin **3** | **CN9 pad 3** | `MISOp / RX` (set STM32 connection to **SPI2 MISO**) |

**Important:** The MB1280 manual calls **CN9/CN12 *pads only***. A pin header may **not** be pre-soldered. Fit an appropriate 2.54 mm header or make a secure soldered connection; don't assume jumper leads will grip empty through-holes. The **MB1280 CN10/CN11** connectors are **mikroBUS**, and are *not* the same as the STM32 main-board **Arduino CN10/CN11** connectors.

### Reference image A — STMod+ multiplexing (STM32 UM2569, Table 27)

![STM32H7B3I-DK STMod+ shared GPIO and alternate functions, Table 27](assets/stmod_gpio_multiplexing_table27.png)

Relevant entries: **PC3 → MOSI2**, **PC2 → MISO2**, **PB15 → UART4_CTS**, **PB14 → UART4_RTS**. The P1 connector's signals may be selected through solder bridges.

### Reference image B — MB1280 fan-out expansion board (ST UM2695, Figure 1)

![ST MB1280 STMod+ fan-out board top view](assets/mb1280_fanout_top_view.png)

The **CN9/CN12 breadboard pad areas** are near the lower edges of the fan-out board. The photo is a reference for locating the board features, **not** a substitute for matching pin numbers and board orientation to the manual.

### Reference image C — Arduino Uno V3 pinout (STM32 UM2569, Table 23)

![STM32H7B3I-DK Arduino Uno V3 CN10/CN11/CN19/CN20 connector pinout, Table 23](assets/arduino_uno_v3_pinout_table23.png)

Use the **right-hand `CN10` / `CN11` columns** in this image when connecting the Arduino digital jumpers. The `Pin number` column is the **physical connector position**, while `D0`–`D13` are the names printed for Arduino signals.

| Arduino label | STM32 GPIO | Connector and physical pin | Proposed CC3351 function |
|---|---|---|---|
| **D13** | PA12 | CN10 pin **6** | Wi-Fi SPI clock |
| **D12** | PB14 | CN10 pin **5** | BLE UART4 RTS → CC3351 CTS |
| **D11** | PB15 | CN10 pin **4** | BLE UART4 CTS ← CC3351 RTS |
| **D10** | PI0 | CN10 pin **3** | Wi-Fi SPI chip select |
| **D3** | PH9 | CN11 pin **4** | CC3351 reset output |
| **D2** | PI9 | CN11 pin **3** | Wi-Fi interrupt input |
| **D1** | PH13 | CN11 pin **2** | BLE UART4 TX → CC3351 RX |
| **D0** | PH14 | CN11 pin **1** | BLE UART4 RX ← CC3351 TX |

**Not on the Arduino headers:** SPI2 `PC3` (MOSI) and `PC2` (MISO) remain on **STMod+ P1 pins 2 and 3**, routed through **MB1280 CN9 pads 4 and 3**. The Arduino **A0–A5 pins are not used** in this proposed wiring.

**Do not interpret the screenshot as permission to power the BoosterPack from Arduino 3V3/5V.** Follow the separate-supply and common-ground checks in Section 3.4.

## 5. Pre-wiring checklist — DO NOT SKIP

- [ ] Read your **MB1332 main-board revision** from the board label (B02/C01/C02/C03 or other) and match the schematic. The B02 revision has a known fan-out mechanical limitation.
- [ ] Verify that **SPI2 uses PC3/PC2 via STMod+ P1 pins 2/3**. Check **SB8/SB10** (SPI route) versus **SB9/SB11** (USART2 route), based on the *actual revision*. Do **not** change solder bridges blindly.
- [ ] Verify the alternate pin functions and Zephyr `pinctrl`: `SPI2 PA12/PC3/PC2`, `UART4 PH13/PH14/PB15/PB14`.
- [ ] Check the **onboard Inventek module's SPI2 sharing**. Disabling its Zephyr driver does **not** itself electrically isolate a device connected to the same physical bus. Confirm inactive chip-select and no MISO contention; isolate the relevant hardware route only if required and verified from the schematic.
- [ ] Confirm `D2 = PI9` is suitable for the Wi-Fi IRQ, and `D3 = PH9` can drive CC3351 reset.
- [ ] Confirm **TI P1/P2 header orientation** using the BoosterPack silkscreen and official pinout. Never infer direction from the numbering alone.
- [ ] Verify TI **J12/J13/J14** = 3.3 V host interface; check **J6/J8** power rails and **J7** USB supply.
- [ ] With power **OFF**, connect signal jumpers and one **common GND**. Ensure there is **no accidental 3.3 V/5 V backfeed** between separately powered boards.
- [ ] Check continuity, ground and voltages with a multimeter **before** enabling the CC3351 SPI or UART Zephyr drivers.

## 6. First bring-up sequence (after wiring passes inspection)

1. Build a **separate** `bringup/cc3351/` Zephyr application; keep the main RideCast application unchanged.
2. Configure `SPI2`, the Wi-Fi IRQ GPIO, and the reset GPIO using the verified devicetree pin assignments.
3. Validate reset output and IRQ idle level; confirm physical signals with a logic analyzer if available.
4. Integrate TI's approved CC33xx host transport/firmware startup procedure and verify Wi-Fi interface bring-up. A GPIO toggle or generic SPI transfer is **not** proof that the CC3351 host protocol is working.
5. Enable `UART4` with **RTS/CTS hardware flow control**, then bring up CC3351 BLE HCI.
6. Test Wi-Fi and BLE together before passing data between the wireless host and RideCast's UART transport.

> **Scope:** RideCast is a wireless-to-UART transport adapter. The STM32H7B3I-DK LCD is useful for lab diagnostics; vehicle-cluster application behavior belongs to the end device.

## 7. Primary references

1. **ST UM2569**, *Discovery kit with STM32H7B3LI MCU*, Rev. 7 (January 2025), **Table 15** (p. 27, STMod+ connector), **Table 23** (p. 33, Arduino connector), **Table 27** (p. 41, STMod+ multiplexing), **Table 29** (p. 45, board revisions). See the supplied `um2569-discovery-kit-with-stm32h7b3li-mcu-stmicroelectronics.pdf`.
2. **ST UM2695**, *STMod+ fan-out expansion board*, Rev. 1, **Table 6** (CN9/CN12 breadboard pad mapping). https://www.st.com/resource/en/user_manual/um2695-stmod-fanout-expansion-board-for-stm32-discovery-kits-and-evaluation-boards-stmicroelectronics.pdf
3. **TI CC33X1 BoosterPack Hardware User's Guide**, header P1/P2 pin assignments; jumper J6/J8, J7, J12–J14; power and onboard oscillator. https://software-dl.ti.com/simplelink/esd/simplelink_wifi_sdk/10.10.01.08/exports/docs/WiFi-toolbox/html/cc33xx/BP-CC33X1_HW_UserGuide.html
4. **TI CC33XX RTOS/MCU reference driver:** https://www.ti.com/tool/download/CC33XX-RTOS-MCU

## Change log

| Date | Change |
|---|---|
| 2026-11-21 | Added Arduino Uno V3 Table 23 reference image and D0–D13 to CN10/CN11 quick-reference table. |
| 2026-11-21 | Initial Phase 3.1 pin allocation, wiring diagram, two reference images, MB1280 CN9 pad mapping, power and solder-bridge checks. |

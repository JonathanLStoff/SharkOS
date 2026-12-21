---
created: 2026-11-28
updated: 2026-11-28
type: bug
status: fixed
priority: normal
epic: epic-subghz-current
closed: 2026-11-28
---

# Investigate LLCC68 LoRa TX_DONE not firing on HSPI

_Source: main/hw_diag.ino, main/globals.h_

## Description

lora.begin(915.0) succeeds and SPI IRQ reads 0x0000 (not 0xFFFF), but TX_DONE never fires in hwDiagTestLora(). Check TXEN/RXEN, TCXO/LDO config, antenna, and HSPI wiring.

## Comments

### 2026-11-28T19:31:19Z · @agent

Root cause verified on COM4 silicon (SX1261 V2D 2D02): GPIO8 LORA_BUSY reads stuck 0 during calibration/ramp and +10 dBm high-power PA drooped without LDO. Fixed via SharkLoraHal 4.5 ms post-SPI settle + -9 dBm + useRegulatorLDO=true + XTAL + RADIOLIB_NC on GPIO48. Verified irq=0x0001 TX_DONE and RX RSSI=-95..-100 dBm.

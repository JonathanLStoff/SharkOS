/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * Based on ESPARGOS esp-sdr (github.com/ESPARGOS/esp-sdr), via the esp-sdr-zephyr port; rewritten and extended here.
 *
 * The three dump banks 0x3fcb0000..0x3fce0000 (SOC_RESERVE_MEMORY_REGION in src/esp_sdr.c keeps
 * the heap out): the static image must end below them, in both the IRAM and the DRAM alias.
 */
ASSERT(_iram_end <= 0x403c0000, "esp_sdr: IRAM alias reaches capture dump bank 2")
ASSERT(_data_end <= 0x3fcd0000, "esp_sdr: .data reaches capture dump bank 2")
ASSERT(_bss_end <= 0x3fcd0000, "esp_sdr: .bss reaches capture dump bank 2")

#ifndef SHARKOS_SDR_SCAN_H_
#define SHARKOS_SDR_SCAN_H_

/* Thin C/C++ bridge to NoModem's receive-only LTE cell scanner.
 * Nothing in this header touches the Wi-Fi PHY at boot; callers must
 * hold the radio arbiter lock before calling any scan_*() function. */

#ifdef __cplusplus
extern "C" {
#endif

#include "../external/NoModem/apps/cell_scan/main/scan.h"

typedef void (*sdr_scan_cell_cb_t)(const struct cell *c, void *ctx);

#ifdef __cplusplus
}
#endif

#endif /* SHARKOS_SDR_SCAN_H_ */

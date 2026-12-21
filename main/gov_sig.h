#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Receive-only heuristic matcher mirroring signatures.json.
// Returns true on match and writes static strings to out_cat and out_why.
bool gov_sig_match_wifi(const char *bssid, const char *ssid,
                        const char **out_cat, const char **out_why);

bool gov_sig_match_ble(const char *addr, const char *name,
                       const char *manuf, const char *svc,
                       const char **out_cat, const char **out_why);

#ifdef __cplusplus
}
#endif

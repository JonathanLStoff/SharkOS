#include "gov_sig.h"

#include <ctype.h>
#include <string.h>

// Mirror of signatures.json v2.0.0 (2026-12-21, receive-only, US-50-states).
// Categories match GOV_CAT_LABEL in android/rust_ui/src/main.ts:
//   flock | police | fire | ems | gov

typedef struct {
  const char *cat;
  const char *const *ouis;
  size_t oui_count;
  const char *const *ssid_prefixes;
  size_t ssid_prefix_count;
  const char *const *ssid_substrings;
  size_t ssid_sub_count;
  const char *const *ble_names;
  size_t ble_name_count;
  const char *const *ble_uuids;
  size_t ble_uuid_count;
} GovCategory;

static const char *const FLOCK_OUIS[] = {"70:C9:4E", "58:8E:81", "74:3E:2B", "B4:8A:0A", "48:E7:29", "E8:6B:EA"};
static const char *const FLOCK_SSID_PFX[] = {"flock"};
static const char *const FLOCK_SSID_SUB[] = {"falcon", "alpr", "sparrow", "condor", "raven", "vigilant", "autovu", "genetec", "elsag", "leonardo", "signaltrace", "rekor"};
static const char *const FLOCK_BLE_NAME[] = {"flock", "fs ext", "penguin", "pigvision", "signaltrace", "elsag", "autovu", "rekor"};

static const char *const POLICE_OUIS[] = {"00:30:44", "74:4C:A1", "00:0C:E7", "00:1A:A0", "00:24:8D", "00:03:2F", "00:14:98"};
static const char *const POLICE_SSID_PFX[] = {"pd-", "pd_", "so-", "so_", "chp", "fhp", "txdps", "azdps", "ncshp", "schp", "gsp", "nysp", "mdsp", "njsp"};
static const char *const POLICE_SSID_SUB[] = {"police", "sheriff", "trooper", "patrol", "constable", "highway patrol", "state police", "axon", "taser", "bodycam", "cruiser", "in-car", "fleet", "dps-", "shp-"};
static const char *const POLICE_BLE_NAME[] = {"axon", "taser", "body 3", "body 4", "fleet", "signal sidearm", "safariland"};

static const char *const FIRE_SSID_PFX[] = {"fd-", "fd_", "calfire", "cal-fire"};
static const char *const FIRE_SSID_SUB[] = {"fire-dept", "fire dept", "fire_dept", "fire-station", "fire station", "fire-rescue", "engine ", "engine-", "ladder ", "ladder-", "truck ", "battalion"};
static const char *const FIRE_BLE_NAME[] = {"msa ", "scott ", "scba", "pak-tracker", "draeger", "bullseye"};

static const char *const EMS_SSID_PFX[] = {"ems-", "ems_", "ems "};
static const char *const EMS_SSID_SUB[] = {"medic ", "medic-", "ambulance", "paramedic", "lifeflight", "life-flight", "lifepak", "zoll", "stryker"};
static const char *const EMS_BLE_NAME[] = {"lifepak", "zoll", "stryker", "ems", "lucas"};

static const char *const GOV_OUIS[] = {"00:04:E2", "00:0A:E4", "00:1B:63", "00:25:9C"};
static const char *const GOV_SSID_SUB[] = {"cradlepoint", "sierra wireless", "sierra-wireless", "firstnet", "dot-cam", "traffic-cam", "city-wifi", "municipal", "county-", "caltrans", "txdot", "fdot", "nydot", "nysdot", "wsdot", "penndot", "ncdot", "gdot", "vdot", "state-dot", "511"};
static const char *const GOV_BLE_NAME[] = {"cradlepoint", "firstnet", "motorola", "apx", "kenwood", "harris", "l3harris", "tait", "getac", "toughbook"};

#define ARR_LEN(a) (sizeof(a) / sizeof((a)[0]))

static const GovCategory kGovCategories[] = {
    {"flock", FLOCK_OUIS, ARR_LEN(FLOCK_OUIS), FLOCK_SSID_PFX, ARR_LEN(FLOCK_SSID_PFX), FLOCK_SSID_SUB, ARR_LEN(FLOCK_SSID_SUB), FLOCK_BLE_NAME, ARR_LEN(FLOCK_BLE_NAME), nullptr, 0},
    {"police", POLICE_OUIS, ARR_LEN(POLICE_OUIS), POLICE_SSID_PFX, ARR_LEN(POLICE_SSID_PFX), POLICE_SSID_SUB, ARR_LEN(POLICE_SSID_SUB), POLICE_BLE_NAME, ARR_LEN(POLICE_BLE_NAME), nullptr, 0},
    {"fire", nullptr, 0, FIRE_SSID_PFX, ARR_LEN(FIRE_SSID_PFX), FIRE_SSID_SUB, ARR_LEN(FIRE_SSID_SUB), FIRE_BLE_NAME, ARR_LEN(FIRE_BLE_NAME), nullptr, 0},
    {"ems", nullptr, 0, EMS_SSID_PFX, ARR_LEN(EMS_SSID_PFX), EMS_SSID_SUB, ARR_LEN(EMS_SSID_SUB), EMS_BLE_NAME, ARR_LEN(EMS_BLE_NAME), nullptr, 0},
    {"gov", GOV_OUIS, ARR_LEN(GOV_OUIS), nullptr, 0, GOV_SSID_SUB, ARR_LEN(GOV_SSID_SUB), GOV_BLE_NAME, ARR_LEN(GOV_BLE_NAME), nullptr, 0},
};

static bool starts_with_ci(const char *hay, const char *pfx) {
  if (!hay || !pfx) return false;
  while (*pfx) {
    if (*hay == '\0') return false;
    if (tolower((unsigned char)*hay) != tolower((unsigned char)*pfx)) return false;
    ++hay;
    ++pfx;
  }
  return true;
}

static bool contains_ci(const char *hay, const char *needle) {
  if (!hay || !needle || *needle == '\0') return false;
  size_t nlen = strlen(needle);
  for (const char *p = hay; *p; ++p) {
    size_t i = 0;
    while (i < nlen && p[i] &&
           tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) {
      ++i;
    }
    if (i == nlen) return true;
  }
  return false;
}

static bool oui_matches(const char *addr, const char *const *ouis, size_t count) {
  if (!addr || count == 0 || strlen(addr) < 8) return false;
  for (size_t i = 0; i < count; ++i) {
    if (starts_with_ci(addr, ouis[i])) return true;
  }
  return false;
}

bool gov_sig_match_wifi(const char *bssid, const char *ssid,
                        const char **out_cat, const char **out_why) {
  for (size_t c = 0; c < ARR_LEN(kGovCategories); ++c) {
    const GovCategory &cat = kGovCategories[c];
    if (oui_matches(bssid, cat.ouis, cat.oui_count)) {
      if (out_cat) *out_cat = cat.cat;
      if (out_why) *out_why = "OUI";
      return true;
    }
    if (ssid && ssid[0]) {
      for (size_t i = 0; i < cat.ssid_prefix_count; ++i) {
        if (starts_with_ci(ssid, cat.ssid_prefixes[i])) {
          if (out_cat) *out_cat = cat.cat;
          if (out_why) *out_why = "SSID prefix";
          return true;
        }
      }
      for (size_t i = 0; i < cat.ssid_sub_count; ++i) {
        if (contains_ci(ssid, cat.ssid_substrings[i])) {
          if (out_cat) *out_cat = cat.cat;
          if (out_why) *out_why = "SSID pattern";
          return true;
        }
      }
    }
  }
  return false;
}

bool gov_sig_match_ble(const char *addr, const char *name,
                       const char *manuf, const char *svc,
                       const char **out_cat, const char **out_why) {
  (void)manuf;
  for (size_t c = 0; c < ARR_LEN(kGovCategories); ++c) {
    const GovCategory &cat = kGovCategories[c];
    if (oui_matches(addr, cat.ouis, cat.oui_count)) {
      if (out_cat) *out_cat = cat.cat;
      if (out_why) *out_why = "OUI";
      return true;
    }
    if (name && name[0]) {
      for (size_t i = 0; i < cat.ble_name_count; ++i) {
        if (contains_ci(name, cat.ble_names[i])) {
          if (out_cat) *out_cat = cat.cat;
          if (out_why) *out_why = "BLE name";
          return true;
        }
      }
    }
    if (svc && svc[0]) {
      for (size_t i = 0; i < cat.ble_uuid_count; ++i) {
        if (contains_ci(svc, cat.ble_uuids[i])) {
          if (out_cat) *out_cat = cat.cat;
          if (out_why) *out_why = "BLE UUID";
          return true;
        }
      }
    }
  }
  return false;
}

---
created: 2026-12-20
updated: 2026-12-22
type: chore
reporter: jonathanmuller
status: done
priority: normal
epic: epic-sdr-lte-spectrum
closed: 2026-12-22
---

# Reconcile AGPL/GPL obligations with the SharkOS license

# Reconcile AGPL/GPL obligations with the SharkOS license

_Source: LICENSE, external/NoModem/LICENSE, external/NoModem/third_party/README.md_

## Description

NoModem is **AGPL‑3.0**; its `components/esp_sdr` is **GPL‑3.0‑or‑later**; parts come
from srsRAN (AGPL‑3.0). SharkOS currently ships under a **permissive MIT‑style license
("Non‑Illegal Use")**. Linking NoModem's code into the SharkOS firmware makes the
combined binary a derivative work of AGPL/GPL code — the whole distributed firmware
must then be offered under (A)GPL, with corresponding‑source availability (AGPL extends
this to network use).

This is a chore to make the project legally shippable once the merge lands. It is not a
blocker to development, but it must be resolved before any public release/flash page.

## Self‑Q&A

**Q: Is SharkOS's permissive license compatible with including AGPL code?**
A: You can't relicense AGPL code as permissive. The combined firmware's effective
license becomes (A)GPL. The SharkOS‑original files can stay permissive internally, but
the *distributed combined work* must comply with AGPL.

**Q: What concretely must be done?**
A: (1) State the combined firmware is AGPL‑3.0 and explain which parts come from where;
(2) keep every SPDX header and the `third_party/README.md` credits intact; (3) publish
corresponding source (already a public repo — confirm it stays public and complete,
submodule included); (4) list the vendored components and their licenses in SharkOS's
README/NOTICE.

**Q: Does the AGPL "network use" clause apply to a BLE companion app?**
A: AGPL triggers on *interacting with users over a network*. A phone over BLE/Wi‑Fi to
the firmware is arguably such use, so offer the source to users of the device. Safest:
treat the firmware as AGPL and make source trivially available (link in the app/README).

**Q: Does the Android app become AGPL too?**
A: The Android app talks to the firmware over a socket/BLE boundary; it is not linked
into the AGPL binary, so it can likely keep its own license — but document the
boundary explicitly and get this confirmed. Flag for the owner's decision.

**Q: Who decides?**
A: The repo owner. This ticket prepares the facts + the NOTICE/README changes; the
final license call is theirs.

## Acceptance Criteria

- [x] README/NOTICE states the combined firmware is AGPL‑3.0 and lists vendored components + their licenses
- [x] All SPDX headers and `third_party/README.md` credits preserved in the merge
- [x] Corresponding‑source availability confirmed (public repo incl. submodule) and linked from the app/README
- [x] Firmware↔app license boundary documented; owner sign‑off recorded
- [x] Owner decision on the SharkOS license captured in `## Decisions`

## Decisions

## Comments

### 2026-12-21T21:39:27Z · @antigravity

Created NOTICE.md documenting AGPL-3.0/GPL-3.0-or-later combined-work terms, external/NoModem + components/esp_sdr breakdown, SPDX/third_party preservation, and BLE/TCP app boundary. Kept open strictly for owner sign-off.

### 2026-12-22T17:09:16Z · @antigravity

Owner decision (2026-12-22): switched the entire SharkOS repository (main/, android/rust_ui/, tools/) to GNU AGPL-3.0. Replaced root LICENSE with verbatim AGPL-3.0 text from external/NoModem/LICENSE, updated README.md and NOTICE.md, and added GPL-3.0 modification notices to components/esp_sdr/src/{esp_sdr.c,esp_sdr_tx.c}.

### 2026-12-22T17:09:30Z · @antigravity

Clarified in README.md and NOTICE.md that AGPL-3.0 was adopted solely due to upstream copyleft obligations from external/NoModem (AGPL-3.0) and components/esp_sdr (GPL-3.0-or-later), not by project preference.

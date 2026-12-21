# SharkOS UI designs

The current design system for the Android app and the Home Assistant card is **Design System 2.0** ("Phosphor"). It lives in two Claude artifacts:

| What | Link |
|---|---|
| **Design System 2.0 canvas ("Phosphor")**: foundations, 10 linked Android screens, Home Assistant dashboard, feature-coverage table | https://claude.ai/artifact/5QL8w6crq9cTUwy4XtwpUZ |
| Design System 1.0 (teal "Tactical Telemetry"; superseded by Design System 2.0) | https://claude.ai/artifact/DhEiAUFzieNqzW88jrajye |

## Design System 2.0 pages

- **Foundations**: phosphor-green palette taken from the app icon, type (Space Grotesk / Inter / JetBrains Mono), buttons with command lifecycle, activity bar, receipts, spectrum + waterfall, 4-tab navigation.
- **Android app**: Home, Tools, Captures, Device, Transmit confirm, Sub-GHz, Wi-Fi, Bluetooth, NFC, Failure + reconnect. Screens are linked: press Play and tap the nav.
- **Home Assistant**: the `sharkos-card` dashboard (status, quick replay, live toggles, activity, run a command).
- **States & edge cases**: the five state machines found in the firmware (link, command, job slot, LTE radio-dark, transmit) plus 8 edge-state screens (wrong PIN, not found, crash, job switch, radio dark, format confirm, jamming alert, feature not in firmware).
- **Scenario matrix**: 74 scenarios: firmware signal → what the user sees → actions → haptic/LED, plus the 8 firmware changes the UI needs (reply ids, one reply shape, state snapshot, radio-dark notice, capabilities list…).
- **Feature coverage**: every control in `android/rust_ui/src/index.html` mapped to its new screen. Check it before removing anything from the old UI.

## Color roles

Implemented as CSS tokens in `android/rust_ui/src/styles.css` (`:root`).

| Role | Dark (phone) | Light (HA) | Meaning |
|---|---|---|---|
| phosphor | `#3dff8f` | `#0a7a3e` | primary action, listening, healthy |
| amber | `#ffb02e` | `#9a5200` | transmitting RF / IR, nothing else |
| fault | `#ff6b6b` | `#c22b2b` | failed, always with a reason |
| trace | `#4fd8ff` | `#06708f` | sending / waiting for ESP ack |
| ground | `#030806` | `#f2f6f3` | background |

---
created: 2026-11-27
updated: 2026-11-28
type: feature
status: done
priority: normal
epic: epic-planned-sd-system-apps
labels: [planned, android, ui]
closed: 2026-11-28
---

# Implement Design System 1.0 for the Android app (Tactical Telemetry)

_Source: docs/design-system-template.html, android/rust_ui/src/index.html, android/rust_ui/src/main.ts_

## Summary

Adopt a unified, OLED-first "Tactical Telemetry" design system for the SharkOS Android companion app (`android/rust_ui/src/index.html` + `main.ts`), replacing ad-hoc inline styles with semantic CSS custom properties, consistent 44dp+ touch targets, responsive Landscape navigation rail / Portrait bottom navigation, radio-domain color coding, and dedicated Boot Diagnostics & RF telemetry cards.

Interactive preview template: `docs/design-system-template.html`

## Acceptance Criteria

- [x] Extract design tokens (surfaces, borders, domain accents, typography scale, spacing/radii) into a dedicated stylesheet imported by `android/rust_ui/src/index.html`
- [x] Replace inline `style="..."` attributes across `index.html` and `main.ts` with design-system component classes (`.tool-tile`, `.diag-card`, `.badge`, `.rf-toolbar`, `.btn`, `.nav-rail`)
- [x] Implement responsive Landscape nav rail + Portrait bottom bar with >= 44px touch targets and Android safe-area insets
- [x] Render Boot Diagnostics (`showBootDiag`) and Device Status (`showDeviceStatus`) using the unified `.diag-card` + `.badge` components and LED state pill
- [x] Verify frontend build (`cd android/rust_ui && npm run build`) and visual parity with `docs/design-system-template.html`

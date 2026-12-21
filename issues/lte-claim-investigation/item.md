---
created: 2026-12-20
updated: 2026-12-21
type: task
status: done
priority: normal
epic: epic-sdr-lte-spectrum
labels: [research]
closed: 2026-12-21
---

# Investigate whether LTE payload sniffing is impossible or illegal

## Description

Goal: determine whether the claim in lte-sniffing-impossibility-proof (LTE user-plane traffic cannot be read with this setup, and doing so is illegal) is technically and legally accurate.

Deliverable: a single HTML report (issues/lte-claim-investigation/attachments/report.html) with: sources, technical findings (ciphering, key hierarchy, null cipher EEA0 and when it is used, what the scanner can and cannot decode), legal findings by jurisdiction, and a verdict per claim (confirmed / needs qualifier / wrong).

Open questions:
- Is EEA0 (null ciphering) ever negotiated in practice, and can a passive receiver see user-plane data in that case?
- Which statements in the issue are technical facts versus framing?
- What do interception statutes say about receiving broadcast or unencrypted radio traffic?

## Comments

### 2026-12-21T21:38:22Z · @antigravity

Created standalone HTML report at issues/lte-claim-investigation/attachments/report.html covering 3GPP TS 33.401 key hierarchy, EEA0-EEA3, ESP32-S3 hardware limits, US/EU/UK legal distinctions, and per-claim verdicts.

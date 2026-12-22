---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: high
epic: epic-hardware-logging-current
labels: [robustness, android, logging, diagnostics]
closed: 2026-12-21
---

# Global JS/Kotlin error boundary and persistent crash log

_Source: android/rust_ui/src/main.ts, android/rust_ui/gen/android/app/src/main/java/com/sharkos/MainActivity.kt_

## Summary

Install global error handlers in both the WebView (`window.onerror`, `unhandledrejection`) and Kotlin (`Thread.setDefaultUncaughtExceptionHandler`, `WebChromeClient.onConsoleMessage`) that write structured entries to a bounded persistent ring log viewable inside the **Device** tab.

## Motivation

Silent JS promise rejections, JNI exceptions, and WebView console errors currently vanish unless a developer is watching `adb logcat`. When a field bug happens away from a PC, there is no way to see what threw or which command triggered it.

## Implementation Plan

1. Add a bounded ring buffer (e.g. last 200 entries, capped at 64 KB) stored in app-private storage (or SQLite table `app_errors` in `recorder_store.rs`).
2. In `main.ts`, register `window.addEventListener('error', ...)` and `window.addEventListener('unhandledrejection', ...)` to capture timestamp, message, stack snippet, active tab/sub-tab, and last sent command.
3. In `MainActivity.kt`, capture `WebChromeClient.onConsoleMessage` (ERROR level only) and uncaught JVM exceptions to the same ring log before delegating to the default handler.
4. Add a collapsible **App Error Log** card on the **Device** tab with Copy, Clear, and badge count of unread errors since last open.
5. Never crash the error logger itself (wrap every write in `try/catch`).

## Edge Cases & Risks

- Avoid infinite loops if rendering the error toast throws an error (guard with a re-entrancy flag).
- Truncate individual stack traces to 1 KB and redact any accidental credentials/PINs if present.
- Ensure `onConsoleMessage` does not spam the log on harmless Chart.js or font warnings.

## Acceptance Criteria

- [ ] Throwing a deliberate unhandled promise rejection in WebView records an entry with timestamp, active tab, and stack trace
- [ ] Log persists across force-stop and app relaunch
- [ ] **Device → App Error Log** renders entries cleanly and supports **Copy** and **Clear**
- [ ] Ring buffer caps size cleanly at 200 entries without growing unbounded

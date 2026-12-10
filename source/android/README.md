# BallClock Android

Native Android shell with the same 128-LED circle geometry as Qt and a
bundled mobile settings panel using the same clock APIs as the web page.
Version 2.0/code 12. Android 8.0+ (API 26), target API 35.

## BallClock AP protection (2.0)

Six tabs include Network and autonomous Internet screens. Network contains a
separate BallClock AP WPA2 password editor: 8–63 printable ASCII characters,
repeat, explicit reconnect acknowledgement, and atomic save/apply on firmware 2.0.
No password drafts are autosent or included in ordinary settings/profile JSON.
Router credentials are independent. An empty draft keeps an existing password;
disabling protection is an explicit action. See ../../AP-SECURITY.md.

The native Wi-Fi menu separately accepts the password USED BY THE PHONE to
join BallClock. Android 10+ requests exact SSID + WPA2. The credential is AES-GCM
encrypted via Android Keystore; decrypt errors fail closed. No JS/native secret
bridge was added. Android 8/9 never overwrites an existing system profile and
may require manual profile updates. Firmware 2.0 is required for device changes.

Build/signature checks, host/DOM/browser tests passed. Physical protected-AP
association and the platform Keystore on a real phone remain unverified for 2.0:
the owner explicitly chose release without changes/tests on the running clock.
The sections below describe historical releases, not the 2.0 installed state.

## Dedicated adaptive drawing workspace (1.8)

Five tabs: dial, light, time, drawing, network. Drawing is no longer built into
the background card/choice grid; entering its tab does not change clock mode.
A separate stage and inspector DOM is shared by the library and draft editor.
Portrait stacks the full-width sticky stage above tools; landscape gives the
stage all remaining width/height and an independently scrollable right inspector.
The physical honeycomb geometry is preserved, with letterboxing where needed;
SVG getScreenCTM inverse coordinates keep hit testing correct at any aspect/zoom.
Zoom supports both axes, with a pan tool enabling native touch scrolling.

MainActivity's read-only layoutLoop queries BallClockLayout without a JS/native
bridge or network request, even when clock preview networking is unavailable.
Only in drawing does it hide the duplicate native preview and title/status/buttons,
giving the WebView the complete inset-safe body. Other tabs restore normal UI.
Manifest configChanges and onConfigurationChanged reflow the same WebView rather
than recreating it, preserving unsaved pixels, selection, brush and undo on rotation.
Device orientation is passed explicitly to CSS so a portrait keyboard shrinking
the WebView does not incorrectly activate the landscape workspace. Window resize
in the ordinary browser falls back to viewport orientation.

JVM/Node regressions and host10/10 passed. Browser25 width/tab cases plus eight
portrait/landscape phone/tablet viewports verified canvas/tool geometry, the same
draft/SVG objects through rotation, no orientation-triggered network requests,
real pointer hit testing and normal-tab restoration. Screenshots:
build/android-preview/drawing-workspace-<width>x<height>.png (not Android captures).
APK signed/aligned with the same key. Physical Android rotation remains to verify.
No firmware/PC/network/storage changes or hardware operations were made for1.8.
The on-clock browser page remains the installed1.7 UI; future firmware builds
will bundle this shared updated HTML, but no firmware update is needed for APK1.8.

## Drawing (1.7)

Mode4 introduces eight named clock-owned pictures in separate atomic LittleFS
files (not thousands of general settings). Each physical LED has static/off,
four-color smooth or stepped animation, period and phase. Shared artcodec.h is
used by firmware and PC native engine. Names + selected data travel in bounded
normal state; editing arbitrary slots uses /api/v1/art. API details: api/README.md.

The mobile editor follows the exact 128-LED physical zig-zag mapping, verified
against compiled firmware geometry. SVG local draft preview uses the same
integer interpolation as the device. Select/brush/eyedropper, group apply,
fill, selected clear, zoom, 20-operation undo, explicit save and confirmed delete
are available. No drawing frames are streamed from Android. draft edits never
touch the device before save; saved pictures animate autonomously. The optional
digit overlay respects the selected font; night suppression/current limiting
are unchanged. A blank eyedropper brush is normalized to a valid animation
period when switching to fade/blink. Named picture selection has a Play button.

Qt has a native drawing editor and additive art USB/HTTP commands, and still
generates actual device frames. Loaded picture data is cached only for offline
PC rendering, not automatically replayed into the clock library. EXE and native
DLL internal ABI were updated together, including matching Python test bindings.

Tests cover codec/storage/reset, per-pixel periods/phases and integer RGB parity,
time overlay, native editor apply/brush, UTF-8 USB/HTTP form transport, invalid
save preservation, browser edit/save/load and geometry. Physical COM5 test:
128 independent effects, 10 PC/firmware RGB comparisons, autonomous animation,
actual hardware-reset persistence; temporary picture/settings restored afterwards.
Physical APK1.7 installation and physical HTTP drawing remain unverified.

## Visual picker and clock-owned gradients (1.6)

Existing color swatches remain. "Свой цвет" opens an inline saturation/value
plane and rainbow hue slider, using pointer capture and keyboard arrows. HEX
is optional inside collapsed details. No native picker, external activity,
permission or Wi-Fi reconfiguration is needed for color changes.

The gradient editor stores a local draft (name and four evenly spaced colors),
then writes one of the clock's eight `grad0`..`grad7` slots and waits for save
acknowledgement. UTF-8 names are limited to 64 bytes; the client rejects duplicate
names. Saved gradients appear alongside built-ins; edit/rename and confirmed
deletion are supported. Unsaved drafts can be cancelled. There is no phone-only
preset database. New clients read the library from normal state. Firmware
validates encoded presets and atomically renames a LittleFS temporary settings
file over the prior settings file. Old mode/palette IDs remain valid.

Qt adds the same shared library selection and a native name/four-color editor;
the shared renderer produces frames on PC as before. The native engine struct
and matching internal Python test bindings were extended together. Deploy the
new EXE and clockengine.dll as a matched pair (build.cmd does this).

The APK and embedded firmware browser page share assets/mobile.html through
firmware/tools/gen_page.py. The previous firmware/tools/page.html is retained
as a historical page and is no longer built.

Tests: JVM/Node including 1024 HSV roundtrips, shared-library reads by separate
simulated clients, invalid/duplicate names, cancel, save failure/retry, simulated
reboot, rename/delete and full capacity. Chromium20 viewport/tab tests include
real pointer input, hue/keyboard input, optional HEX, named create/edit/delete
and no Wi-Fi calls. Physical COM5 test verified UTF-8 name + selected gradient
after actual reset and exact PC/firmware/autonomous displayed RGB. Qt physical
USB GUI passed; temporary settings were restored and time resynchronized.
The user confirmed phone Wi-Fi visibility/association after a full power cycle.
Windows could not find/associate to the AP in this session, so new physical HTTP
gradient/stress tests were not completed; do not describe them as passed.
The 1.6 APK itself still needs installation/validation on physical Android.

## Earlier solid-background update

1.5 adds real solid background mode (`bmode=3`) with independent `bcolor`
and existing `bbright`. Previous mode IDs remain unchanged; mode 0 is now
correctly labelled "Без фона", not "Однотонный". Background color uses the
existing inline swatch/HEX editor. Active night mode still disables backgrounds.
Firmware and Qt renderer/control have matching support; firmware was flashed
on COM5, and five colors matched PC raw RGB and autonomous displayed RGB.
The physical Android installation is still a user validation step.
No Gradle, Kotlin, AndroidX, native ABI libraries, or cloud service is needed.

## Usage

1. Install `android/BallClock.apk` on the phone (allow installation from the
   chosen file manager when Android asks).
2. Start from your normal Wi-Fi and open the app. Grant the Wi-Fi-management
   runtime permission and approve the system request for **BallClock**.
3. Subsequent exact-AP requests can reuse Android's stored approval. Keep Wi-Fi
   enabled. The fixed device address is `192.168.4.1`. Tap Wi-Fi to retry;
   long-press it for manual system settings.
4. The top dial reads actual displayed RGB, targeting up to 20 network fps
   (bounded by response time), with UI-only RGB interpolation at screen vsync.
   The circles, LED order and endpoint RGB match the desktop widget. Settings
   use the same device APIs; no independently drifting clock renderer runs.
5. Back -> Save and exit waits for acknowledgement before releasing the network.

The app does **not** POST frames or need to remain open. The clock keeps its
own time and renders autonomously after the phone leaves. Its power must stay
on. Exact time is reinitialized after a power loss unless battery RTC/NTP is
available. The web page initializes an unset clock from phone time.

Firmware must support `GET /api/v1/frame`; otherwise settings still work, but
the dial reports that firmware needs updating. USB PC control is unchanged.

Version 1.2 retains the dark graphite/mint UI, four settings tabs, palette chips,
large sliders, and responsive cards. The HTML is bundled in the APK and served
at the fixed device origin by WebView request interception (no JS/native bridge).
It needs no new firmware over the preview-enabled 1.0 installation. The same
private signing key permits installing the new version over the old one.
Earlier versioned APKs are retained as rollback artifacts.

## Automatic Wi-Fi session (1.3)

Android 10+: application-scoped WifiNetworkSpecifier request for the exact open
SSID BallClock, with INTERNET capability removed and 30s acquisition timeout.
The system owns user approval and restoration of the previous default network.
Release unbinds this process and unregisters only this app's own request. Prior
network availability/auto-join and OEM behavior determine actual reconnection;
this is not a promise of silent arbitrary network switching. Dual-STA devices
may keep the normal network connected while the app uses the clock locally.

Android 8/9: a guarded legacy path remembers only the previous numeric network
ID in memory, selects an existing open BallClock profile or creates a temporary
one, and tries to restore the previous ID on release. It removes only profiles
it created, and avoids overriding a different network chosen by the user.
A radio it enabled can be returned to its original off state. Process-kill
restoration is not guaranteed on this legacy path; manual Wi-Fi remains available.

The lease lives in Application, not Activity. Rotation preserves it; a genuine
Home/user-leave transition releases it after a 1.5s save grace. A pending system
approval dialog does not prematurely cancel its own request. Timeout/denial
does not immediately re-prompt in a loop. Late background success is released.
Explicit Save and exit polls a bounded save acknowledgement before finishing,
or offers to stay/exit without confirmation on failure. Home-save is best effort.

## Stability hardening (1.4)

Any onStop was previously treated as an exit. It now requires a genuine
onUserLeaveHint or explicit finish; transient windows/configuration changes
retain the lease. App-opened settings intents use FLAG_ACTIVITY_NO_USER_ACTION.
Color editing uses inline swatches and validated HEX, not a native color-picker
window. Preview fetches pause while settings are pending/flushing.
Long-press the connection status to view/copy a bounded in-memory lifecycle log
(24 events; no prior SSIDs, passwords or coordinates).

Firmware separately keeps the AP present in direct AND router modes. Explicit
network applies preserve a healthy AP/DHCP; no WIFI_OFF or softAPdisconnect
calls remain in firmware/src/net.cpp. Direct mode rejects Wi-Fi scans that
would hop channels. LED output uses FastLED's interrupt-friendly ESP8266 path
on the same GPIO14/GRB order, with unchanged manual brightness/current scaling,
no dithering, and no redundant full-strip writes for identical frames.
The pinned FastLED ESP8266 default INTERRUPT_THRESHOLD=0 is specified alongside
FASTLED_ALLOW_INTERRUPTS=1 in project build flags; vendor files were not edited.

Physical test evidence: PC scan saw BallClock at 93% on channel 6; a temporary
manual PC Wi-Fi profile associated to the AP. 100 HTTP night-mode toggles plus
313 concurrent displayed-frame reads passed in 18.31s. AP start count stayed 1,
no uptime/time reset, minimum reported heap 33280 bytes; original settings were
restored. Raw Python keep-alive GETs needed 80 safe reconnect retries because
the single-client ESP server closes idle connections to serve another client
(not AP disassociations; browsers normally retry such GETs). The temporary PC
profile/connection was removed afterwards. USB/Qt and RGB diagnostics passed.
The new APK lifecycle behavior still requires physical Android validation.

Android 13+ requests NEARBY_WIFI_DEVICES with neverForLocation. Older versions
request coarse+fine location because Android ties Wi-Fi management to that
permission. Android 10-12 also require location services enabled. No coordinates,
GPS fixes or background-location permission are used. If Wi-Fi radio is off,
Android 10+ opens the system panel: apps cannot silently enable it.
Already being manually connected to BallClock at entry does not establish a
different home network to restore: test a full cycle starting on your home Wi-Fi.

Official platform behavior:
- https://developer.android.com/develop/connectivity/wifi/wifi-bootstrap
- https://developer.android.com/develop/connectivity/wifi/wifi-permissions

## Preview repair and tablet UI (1.2)

The user reported working settings while the native preview showed no connection.
The exact old native HTTP exception was not captured. The separate native
HttpURLConnection path has been removed: preview now uses the same WebView fetch
transport as the working settings. Native code reads only bounded structured
results through evaluateJavascript; no addJavascriptInterface is exposed.
Frame loading is serial, abortable where supported, backoff-paced, and validates
device identity, all 768 hex digits, length and body size. Settings heartbeat
and frame readiness are independent: frame failures cannot alone mark working
settings offline. HTTP 404, timeout, bad frame and offline states are distinct.
Stale frames are explicitly labeled instead of silently advertised as live.

All boolean settings are full-row illuminated buttons with aria-pressed;
pressing again sends 0 and extinguishes the indication. Enumeration choices
retain their mutually exclusive selection semantics. Card layout becomes two
columns at 560 CSS pixels. Native layout at 800 dp uses a persistent dial at
left and controls at right; narrow tablet portrait has a taller preview above
two-column controls. Short landscape windows also use side-by-side layout.
Activity recreation recomputes policy on rotation/window resize.
No firmware or device settings changes were made for this APK release.

Polling is serial and deadline-paced, never overlapping or catching up in bursts.
WebView handles connection reuse; transient failures hold
the last sample rather than flashing the dial off. UI status text is not reset
on every frame, avoiding full-layout work. Interpolation eases sample/jitter
steps and settles at exact endpoint RGB; it does not increase the real clock's
frame rate. Actual throughput/smoothness still needs a physical-phone check.

## Local network and privacy

- Only `http://192.168.4.1` is allowed in the WebView. External navigation,
  local-file/content access, cookies, form-data saving and JS/native bridges
  are disabled. No analytics, ads, or accounts.
- Network permission is needed for HTTP. Network-state/change permissions
  let this process prefer local Wi-Fi even when mobile internet works.
  There are no camera, storage, contacts, microphone or background-location permissions.
- Auto-join targets only BallClock. Router passwords are not requested by the
  auto-connect workflow or stored by the Wi-Fi session. On Android <=32 the
  location permission is used solely for Wi-Fi management, not coordinate access.
- Preview is read-only, bounded to 4096-byte responses (streaming limit on modern WebViews), no redirects,
  with strict device identity, LED count and full RGB validation.
- App preview polling stops in the background. Unsaved browser drafts are
  not guaranteed to survive an app kill. Last confirmed clock settings do.
- The clock AP is currently open and HTTP is unencrypted. Nearby users can
  control it. This is private/local use, not an internet-exposed service.

## Build

Run `build-android.cmd` at project root. Requires JDK 17+, Android platform 35
and Windows build-tools 35.0.0. Set `ANDROID_SDK_ROOT` to their location, or
use the portable SDK at the default path in `build.ps1`.
The output is `android/BallClock.apk`. APK signature and ZIP alignment are
verified by the build. Build artifacts are in timestamped `build/android`.

The private local signing key/password are in **backups/android-signing**.
Keep them private and preserve them for compatible updates. Do not send
that folder, flash backups or the SDK to the phone: distribute only the APK.
This is a locally signed sideload APK, not a Play Store publication.

## Tests

`powershell -NoProfile -ExecutionPolicy Bypass -File source/android/test.ps1`
checks strict RGB decoding and compares every Java LED index/position against
a program compiled from the actual firmware geometry.cpp used by Qt.
It also checks continuous frame interpolation and the bundled page's time,
save acknowledgement and offline-retry behavior (Node.js needed). Preview
transport tests cover exact frame delivery, separate heartbeat status, HTTP 404,
invalid/oversized data, recovery, abort, no overlap, and no-AbortController fallback.
Adaptive-layout policy is checked on the JVM.
Wi-Fi lease-policy tests cover rotation retention, picker protection, actual
exit release and API-specific permission names. Save tests check true/false
acknowledgements for explicit close. Android request/restore and legacy profile
behavior have NOT been exercised on a physical device; verify on the user's OS.
`node source/android/tests/preview_mobile.cjs` checks all four tabs at 320/380/600/768/1024
CSS pixels in desktop Chromium mobile emulation, asserts no horizontal overflow
and all boolean buttons toggle on and off. It verifies tablet card columns and
captures `build/android-preview/panel-*-*.png`. These are settings-panel
browser previews, NOT screenshots of Android or measured phone frame-rate tests.
This does not replace installation/lifecycle/network tests on a real phone.

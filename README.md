# RetroCamKey

Use the **multimedia key** of the Nokia N79 (and N82) as a second camera key.
Tap it to focus, hold it to take the picture. The real camera key keeps working as it always did.

- **Tap**: focus (same as a half press of the camera key)
- **Hold** (about 0.6 s, adjustable 300 to 1500 ms): shutter
- Works only while the Camera app is in front (switchable), so the multimedia key behaves normally everywhere else.

Version 0.1.0. S60 3rd Edition (FP1 and FP2), native Symbian C++ app, UID `0xE7A3D5F1`.

## Status

| Phone | Status |
|---|---|
| Nokia N79 (FP2) | Camera is detected, the key is captured and the focus and shutter events are sent (checked in the app's log). The "flash fires in the dark" behaviour is the camera's own low-light focus rule, same as with the real key. |
| Nokia N82 (FP1) | Built for it and compile-checked against the FP1 SDK. **Not tested on a real N82.** Its key codes may differ; run RetroKeyTest first (see below). |

## How it works

On the N79 the multimedia key sends scancode `0xBA`, the camera key sends `0xE2` (half press) and `0xE3` (full press on top of it). These were measured with a key-code tester, they are not in the SDK headers. RetroCamKey captures `0xBA` with `RWindowGroup::CaptureKeyUpAndDowns` and sends the camera-key events with `RWsSession::SimulateRawEvent`. Injected events are never captured back.

## Install

1. Needs a phone where **Open4All (rp+)** is applied, because the app uses the SwEvent capability.
2. Set *Software installation* to **All** and *Online certificate check* to **Off**.
3. Install `RetroCamKey.sis`, open it, open the Camera app and use the multimedia key.

Options: enable or disable the remap, hold time, "Only in Camera", test buttons (inject focus, inject shutter), hide to background, exit. Settings are in `C:\private\E7A3D5F1\retrocamkey.ini`. A short log of the app's own state changes (not of other keys) goes to `E:\retrocamkey_log.txt`.

## Known issues

- The Camera app UID `0x101FFA86` is not confirmed; the app also matches the window caption "Camera". If detection fails, use *Use last app as Camera*.
- The stock multimedia menu may still open on top on some phones, because that key can be handled below the window server.
- If the app crashes while the key is held, the camera key may auto-repeat until you press a key.

## Build

Uses the Symbian S60 3rd Edition toolchain from [symbian-s60v3-toolchain](https://github.com/manojanasuri16/symbian-s60v3-toolchain) (GnuPoc and GCCE). `sh build.sh` builds for FP1 and FP2 and writes `dist/RetroCamKey.sis` (self-signed with a certificate generated into `cert/`, which is not committed).

## Credit

If you build on this, a link back to this repository is appreciated.

## Licence

MIT, see `LICENSE`.

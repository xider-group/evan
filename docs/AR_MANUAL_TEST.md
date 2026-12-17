# AR manual validation (AR-107)

The AR toggle can only be proven on a real headset. This checklist validates
that AR is requested **exclusively through the public engine API**
(`Engine::setAREnabled()`), that the composition is visible in `logcat`, and
that desktop builds refuse AR.

## What the samples do

| Sample | Input | Action |
| --- | --- | --- |
| `examples/xr-android` (Quest) | **B** on the right Touch controller | `Engine::setAREnabled(!Engine::isAREnabled())` |
| `examples/base` (desktop) | **B** key | `Engine::setAREnabled(!Engine::isAREnabled())` |

The input only triggers the engine API. Nothing wires a controller action to
passthrough inside the engine.

Log lines used by this checklist:

- `AR harness: ...` — sample side: the request and the result returned by
  `Engine::setAREnabled()` (`Ok`, `NotReady`, `Unsupported`).
- `AR toggle applied: on|off` — engine side, at the next frame boundary.
- `OpenXR frame end: layers=<n> passthrough=<on|off> blend=<MODE>` — backend
  side, emitted on the first frame and whenever the composition changes.

## Prerequisites

- A Quest headset with passthrough support and `adb` access.
- The Android sample built and installed:

```sh
cd examples/xr-android
./gradlew assembleQuestDebug          # or assemblePicoDebug
adb install -r app/build/outputs/apk/quest/debug/app-quest-debug.apk
```

`app/cpp/CMakeLists.txt` fetches `evan` at `GIT_TAG main`. To validate a
feature branch, point `GIT_TAG` at that branch (locally, uncommitted) or use a
local `SOURCE_DIR`, then rebuild.

- For the desktop gate:

```sh
cmake -S . -B build \
  -DBUILD_FOR_GLFW=ON -DBUILD_FOR_LINUX=ON -DBUILD_EXAMPLES=ON
cmake --build build --target base -j
./build/examples/base/base
```

## Capturing the logs

```sh
adb logcat -c
adb logcat | grep -E "AR harness|OpenXR frame end|AR toggle|AR preference"
```

## Test matrix

| # | Case | Action | Expected logs | Expected result |
| --- | --- | --- | --- | --- |
| 1 | AR on | Launch, press **B** | `AR harness: Engine::setAREnabled(true) -> Ok`, `AR toggle applied: on`, `OpenXR frame end: layers=2 passthrough=on blend=OPAQUE` | Real world visible around the cube |
| 2 | AR off | Press **B** again | `AR harness: Engine::setAREnabled(false) -> Ok`, `AR toggle applied: off`, `OpenXR frame end: layers=1 passthrough=off blend=OPAQUE` | Opaque VR background restored |
| 3 | Rapid toggle | Press **B** ~10 times quickly | Layers alternate `2`/`1`, no `Failed` or crash line | Last press wins, app stays responsive |
| 4 | Resume with AR on | AR on, open the system menu (home), resume the app | `AR preference saved` path followed by `OpenXR frame end: layers=2 passthrough=on blend=OPAQUE` without pressing **B** | Passthrough comes back on resume |
| 5 | Runtime without passthrough | Run on a runtime/headset that does not expose passthrough, press **B** | `AR harness: Engine::setAREnabled(true) -> Unsupported` | App keeps running in opaque VR, no crash |
| 6 | Desktop gate | Run `base`, press **B** | `AR supported: no`, then `AR toggle requested through Engine::setAREnabled(true): Unsupported` | Scene unchanged |

Record the outcome of each case in the PR description when validating a release.

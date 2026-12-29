# Native LLM Server tray

C++17 with Win32 menus, Shell_NotifyIcon, WinHTTP and a Windows job object. There is no .NET, PowerShell or browser runtime in the tray/supervisor. Short-lived nvidia-smi calls handle GPU readings and power limits. The elevated power helper is another invocation of the same executable; the UI stays unelevated. An existing backend-specific PowerShell wrapper may still run while that model is loaded.

## Build

Run `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/Build-NativeTray.ps1` from the repository root. The build writes `LLM Server.exe` in the root with embedded icons and application identity. Include the updated EXE when committing changes to the app so other PCs can run it after pulling. The compiler and build cache stay local.

The build uses the portable Zig 0.15.2 C++ toolchain under `app/toolchain/zig-x86_64-windows-0.15.2/`. Download its Windows x86-64 ZIP from the URL recorded in `app/toolchain/downloads.json`, verify SHA-256 `3a0ed1e8799a2f8ce2a6e6290a9ff22e6906f8227865911fb7ddedc3cc14cb0c`, then extract into `app/toolchain/`. No system installation is required. Its C++ libraries are statically linked; the compiler is not needed to run the app. Compiler caches live under the ignored `app/build/zig-cache/` folder.

## Behavior

- The launcher selects the unique profile matching NVIDIA GPU 0 by full name in `profiles/profiles.json`. Use `--profile <id>` to select explicitly. Detection errors, missing matches and ambiguous matches stop automatic startup. Each entry supplies a relative YAML path and optional `power_limit_watts`.
- The router starts suspended, is assigned to a kill-on-close job, and resumes only after ownership is established. Its descendants are cleaned up if the tray crashes.
- API calls run on a worker thread; menus remain responsive. Backend readiness supplies the display name and Unload availability.
- Teal indicates a ready server with no model loaded. Amber indicates a loaded model. Muted teal indicates startup, shutdown or temporary API failure. Red indicates startup or worker failure.
- The tray listens to llama-swap v286's loopback `/api/events` stream. It tracks active request IDs via snapshots, upserts and removals. Activity can include queueing and loading before prefill. The lights stop after the last request or on disconnection. The next snapshot restores activity after reconnecting.
- `tray-pulse.h` builds 30 frames in memory from the embedded amber icon. Only active requests run the 60 ms animation timer. The `processing` field in the local status JSON follows activity without logging individual frames.
- GPU power changes follow configured backend process lifetime, including startup/loading. Limits are restored on unload, idle eviction, normal exit and owner crash. Power tuning is skipped, with the reason in `logs/native-tray.log`, when no installed GPU has the configured `gpu_name` or the card does not support the wattage. The full name must match, ignoring case; if several GPUs match, the first one listed by nvidia-smi is used.
- The elevated helper validates the requested power against bounds reported by nvidia-smi. It cannot execute arbitrary command strings. It monitors its owner and retains the pre-load limit for restoration.
- Power readings come from nvidia-smi, updated every three seconds while a model backend runs and about ten seconds while idle.
- Startup uses a shortcut to the actual executable, with FileDescription/ProductName `LLM Server`. The old repository script shortcut is migrated if present.
- `--exit` requests normal shutdown of the instance for that root; `--unload` invokes the same unload command as the menu.

## Validation

`LLM Server.exe --smoke-test` validates profile parsing and embedded icons and writes `logs/native-smoke-test.json` without starting the server or changing startup settings.

For lifecycle tests, build `app/tests/mock-backend.cpp` into `app/build/mock-backend.exe` using the same Zig C++ toolchain (`-target x86_64-windows-gnu -lws2_32`). Run `app/tests/Test-Lifecycle.ps1`. It uses an isolated profile, port 18080, and a dummy backend instead of model weights. `-WithPower` additionally tests the detected profile's wattage and restoration; `-SkipPower Model`, `Range` or `Disabled` tests that the server still starts with an explicit override when the GPU model does not match, the wattage is unsupported or the limit is turned off; `-Crash` tests owner-crash cleanup. `-Port` selects another port, so tests that do not change the power limit can run in parallel. Power tests require an idle GPU. They compare the restored limit with the value read before startup. These switches are for local testing, not production profile selection.

`--root <directory> --port <number>` selects an isolated root/port for tests. `--monitor` monitors an existing server without claiming its processes or power settings.

Tests cover router/model startup, ready/loaded icon states, display-name selection, unload, graceful shutdown, process-job cleanup, PID cleanup, GPU application/restoration and owner-crash restoration. The private compiler and raw test fixtures stay in ignored runtime/profile folders.

## Third-party source

`vendor/json.hpp`: nlohmann/json v3.12.0, MIT license in `vendor/json.LICENSE.MIT`. Source: https://raw.githubusercontent.com/nlohmann/json/v3.12.0/single_include/nlohmann/json.hpp . SHA-256: `aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63`.

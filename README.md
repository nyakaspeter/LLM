# Local LLM server

This Windows launcher and llama-swap setup is designed for **single-GPU inference**. The launcher selects a profile using NVIDIA GPU 0. Each profile runs inference on one card, even when the PC has multiple GPUs.

## Set up another PC

Clone the repo, open it with the assistant, and use this prompt:

> Read README.md. Find, set up and optimize the best local models and runtimes for this PC and my workload. Benchmark suitable candidates and save machine-specific settings and findings under its profile.

Inspect hardware and workload before downloading. Research current primary model cards, quality evaluations, backend compatibility and comparable hardware reports. Choose models for task quality, latency, context and memory headroom; do not assume another machine's models, runtime, weight quantization, context size or KV precision suit this PC. Verify requested tools, vision and reasoning.

Download and verify only the selected artifacts; preserve original filenames and record model revisions/hashes in models/models.json and runtime versions/URLs/hashes in runtimes/runtimes.json. Use resumable downloads. Keep existing verified weights until replacements pass verification. Model weights and runtime binaries live under the shared root models/ and runtimes/ folders, so multiple profiles can reuse identical artifacts. Keep different runtime versions in distinct directories. The shared launcher uses llama-swap v286 at `runtimes/llama-swap-286-windows-amd64/llama-swap.exe`; its path is defined in `app/main.cpp`, so every PC needs that version in `runtimes/` after pulling a new `LLM Server.exe`.

The tracked manifests in `models/models.json` and `runtimes/runtimes.json` describe available artifacts, including llama-swap. Keep these JSON catalogs minimal: model source, revision, original filename, size and hash (the local folder is derived from the source); runtime name/version, download URL, directory, executable and hash. Do not add selection status, preset lists, redundant local paths, tuning results or commentary. Presets belong in the profile YAML and findings in its documentation. Download only artifacts selected for this PC. Binary contents remain ignored by Git; manifests are shared so multiple profiles can reuse the same downloads.

## Files and profiles

The root contains generic docs, launcher scripts and shared artifact folders. Keep each model in `models/<owner>/<repository>/`, mirroring its `repository` entry in `models/models.json`, with the weights and supporting license/metadata files under their original upstream filenames. Two models may therefore share a filename. Keep runtime versions in separate `runtimes/` directories. Binaries are ignored by Git; the model and runtime catalogs track revisions and hashes. Machine-specific configuration and findings belong under `profiles/<pc-or-hardware>/`:

- `llama-swap.yaml`: the model/backend configurations for this profile, tracked so settings can be synced between PCs. Review profile changes before committing or pulling.
- `OPTIMIZATION.md`: hardware/model-specific tuning methodology and assumptions. The general reference procedure lives in `docs/OPTIMIZATION.md`.
- `testing/`: ignored per-PC test scripts, fixtures, results and experiment backups. Fresh clones create their own tests.
- `logs/`: ignored server logs, dated findings and configuration backups. Keep private prompts and raw request logs here, outside Git.

The launcher reads [profiles/profiles.json](profiles/profiles.json) on each start. It compares the full name of NVIDIA GPU 0 with each `gpu_name`, ignoring case. Check the name with `nvidia-smi -i 0 --query-gpu=name --format=csv,noheader`. If detection fails or there is no unique match, the launcher shows an error and exits before starting the router or the power helper.

Each profile ID is a folder name. The tray shows `display_name` when supplied and otherwise shows the ID. The `config` path points to a YAML file inside that folder, relative to `profiles/`. Omit `power_limit_watts` to leave the card at its existing limit. Check supported power limits on each PC. The catalog is shared across machines and stores no active selection.

To override detection, run `& '.\LLM Server.exe' --profile rtx5090-32gb` in PowerShell from the repository root. This selects the configuration only. It does not remap devices. Choose a profile compatible with the PC. The tray menu shows the selected profile.

A profile can contain multiple model presets in its llama-swap.yaml. See that profile's OPTIMIZATION.md for preset names, measured limits, tuning results and usage.

YAML commands run from the repository root, so use paths such as `./models/<owner>/<repository>/<original-filename>` and `./runtimes/<runtime-version>/<executable>`; request logs belong under `./profiles/<profile-name>/logs/`. Each model can use a different compatible backend; confirm API endpoints, health checks and shutdown behavior. llama-swap is the common routing layer.

## Runtime dependencies

Everything a runtime needs besides its own files. Downloadable helpers go in `runtimes/` like the engines and are listed in `runtimes/runtimes.json`; presets point to them by path, so nothing has to be on PATH.

| Runtime | Needed from Windows | Separate helper | Cannot do |
|---|---|---|---|
| Basalt 0.12.0 | NVIDIA Blackwell with CUDA 13 driver | cuBLAS 13.4 DLLs in `bin/`, private Python 3.13 environment from Basalt's `uv.lock` | Video requires optional FFmpeg DLLs |
| QEngine 2.7.0 | NVIDIA driver with CUDA 13.1 or newer; Visual C++ x64 Redistributable (`MSVCP140.dll` is not in the zip) | none; Python, WebP and video support are included. Only AV1 video needs ffmpeg | AVIF, audio, `/v1/responses` |
| seppia 0.7.0 | NVIDIA driver with CUDA 13; Visual C++ x64 Redistributable | none; WebP and JSON-schema support are built in | `https` image links (added in 0.8.0); see the profile notes for formats |
| llama-swap, `LLM Server.exe` | `nvidia-smi` (comes with the driver) for the GPU power limit | none | |

On a new PC, install the Visual C++ runtime with `winget install Microsoft.VCRedist.2015+.x64`.

An image a runtime cannot read stays in the chat history, so every later turn of that chat fails too. Clients can convert images to WebP on their own (DeepSeek Harness does this for images with transparency), so test formats, not only PNG.

## Start and stop

Double-click `LLM Server.exe` to start the native tray app and server without a terminal window. The executable is built locally from `app/`; see `app/README.md` to rebuild it after changing the source. No application runtime or installation is needed to run the built executable. Right-click the tray icon (possibly under Windows' hidden-icons arrow) to see the loaded model and current GPU power limit, open the web interface, toggle startup, unload the model or exit. Unload is enabled only while a model is loaded. An unloaded model is shown as `Model: not loaded`. Hovering shows `LLM Server` followed by the two status lines; long model names are shortened to fit Windows' 127-character tooltip limit. Double-click the icon to open the web interface. Tray diagnostics are in the selected profile's `logs/native-tray.log` and `logs/native-tray-status.json`.

The **Start with Windows** menu toggle creates/removes an `LLM Server` shortcut in your user Startup folder, pointing directly to the native executable. It is off by default and starts the tray and server when you sign in. Existing script startup entries for this repository are migrated when present. GPU power management still requests elevation once per server session. **Exit** waits for server shutdown and power restoration. If a server is already running from another launcher, the tray monitors it; that server stays under its original launcher's control.

The tray icon is teal when the server is ready with no model loaded and steady amber when a loaded model is idle. Light travels along the amber knot while llama-swap is handling a request, from prompt processing through the last streamed token. Muted teal indicates a transition or temporary connection loss. Red indicates a launcher error. Artwork lives under `app/assets/tray/`; `scripts/Build-TrayIcons.ps1` rebuilds the multi-resolution Windows icons from the source PNGs.

The native tray executable manages the server directly and runs an elevated copy of itself for GPU power control. A configured model backend may still use its existing PowerShell wrapper while loaded. API: http://127.0.0.1:8080/v1; interface: http://127.0.0.1:8080/ui/. Only one model is loaded at a time in the reference profile. Clients execute tool calls.

All profiles set `globalTTL: 3600` in their `llama-swap.yaml`: models automatically unload after one hour idle, freeing their VRAM and process memory. llama-swap stays running and reloads the requested model on the next request, which incurs a loading delay and starts with an empty inference cache. Energy savings depend on GPU/driver idle behavior. Set `globalTTL: 0` to disable idle unloading, or use a model's `ttl` setting to override the profile default.

Starting the launcher leaves the GPU power limit unchanged. The hidden elevated helper applies the configured limit within about half a second of a configured model backend process starting and restores the previous limit when the last model process exits, including after the one-hour idle timeout. It reapplies the limit on the next load; elevation is requested once per server session. Choose **Exit** in the tray menu to stop the server and restore configured GPU power limits. The hidden elevated helper also attempts power restoration after owner exit. Restoration requires the helper to remain alive. No power limit is applied if the selected profile omits `power_limit_watts`, the configured GPU is absent, or the requested wattage is unsupported.

## Optimize and sync

Read docs/OPTIMIZATION.md. Benchmark one model at a time; create or adapt local harnesses. Validate runtime flags and YAML, test production routes and required features, near-limit retrieval, sustained generation after long prompts, and model switching. Record repeated-run spread, quality checks, failures, selected arguments and rollback paths under the PC profile. A short retrieval answer is not proof of full-context decode performance. Preserve existing IDs when retaining models; name replacements accurately. Do not alter another PC's active setup.

Leave reusable profiles and shared improvements as local changes for review. Do not commit or push automatically; do either only when explicitly requested by the user. Models, backend installations, testing and logs remain local; `profiles/profiles.json` is tracked. Runtime/model license terms still apply to downloads and redistribution.

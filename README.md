# Local LLM server

Run local models on Windows with a **single NVIDIA GPU**, a native tray launcher and llama-swap.

## Configured profiles

These profiles were optimized for PCs with **at least 32 GB of system RAM**.

### [RTX 3090 24 GB](profiles/rtx3090-24gb/OPTIMIZATION.md) (315 W power limit)

| Model | Engine | Context | KV cache |
| --- | --- | ---: | --- |
| Glimmer 1.5 (INT4) | QEngine 2.7.2 | 1M | 4-bit |
| Qwen4 (UD-IQ4_XS) | seppia 0.7.0 | 512K | seal4 |
| Swift Qwen4 (IQ4_XS) | seppia 0.7.0 | 512K | seal4 |

### [RTX 4090 24 GB](profiles/rtx4090-24gb/OPTIMIZATION.md) (350 W power limit)

| Model | Engine | Context | KV cache |
| --- | --- | ---: | --- |
| Glimmer 1.5 (INT4) | QEngine 2.7.2 | 1M | 4-bit |
| Qwen4 (UD-IQ4_XS) | seppia 0.7.0 | 512K | seal4 |
| Swift Qwen4 (IQ4_XS) | seppia 0.7.0 | 512K | seal4 |

### [RTX 5090 32 GB](profiles/rtx5090-32gb/OPTIMIZATION.md) (450 W power limit)

| Model | Engine | Context | KV cache |
| --- | --- | ---: | --- |
| Glimmer 1.5 (NVFP4) | Basalt 0.12.0 | 1M | INT8 |
| Qwen4 (NVFP4) | Basalt 0.12.0 | 1M | NVFP4 |
| Swift Qwen4 (NVFP4) | Basalt 0.12.0 | 1M | NVFP4 |

## Set up another PC

The launcher uses `nvidia-smi` to identify GPU 0 by its full name, select the matching profile and manage power limits.

For a new configuration, open the clone with an assistant and use this prompt:

> Read README.md and OPTIMIZATION.md. Find, set up and optimize the best local models and runtimes for this PC and my workload. Benchmark suitable candidates and save machine-specific settings and findings under its profile.

To reproduce an existing profile, run commands from the repository root in PowerShell.

1. Check `nvidia-smi -i 0 --query-gpu=name --format=csv,noheader` against [profiles/profiles.json](profiles/profiles.json). Follow the matching profile notes above and check the power limits supported by this card.
2. Install llama-swap 286 at `runtimes/llama-swap-286-windows-amd64/llama-swap.exe`. The launcher expects this exact path. Extract the profile's other runtimes into the directories in [runtimes/runtimes.json](runtimes/runtimes.json). Check the [runtime dependencies](#runtime-dependencies).
3. Download only the files needed by that profile from [models/models.json](models/models.json). Use the pinned repositories and revisions. Save each file at `models/<repository>/<file>`, preserving subdirectories and original names. Verify SHA-256 for each model file and runtime archive. Git includes the launcher and configs. Downloads stay local.
4. Validate the selected profile, then start the server. The smoke test uses automatic GPU detection and checks the launcher and icons without loading weights.

```powershell
$profileId = 'rtx5090-32gb'  # or 'rtx4090-24gb' or 'rtx3090-24gb'
$config = (Get-Content -Raw ./profiles/profiles.json | ConvertFrom-Json).profiles.$profileId.config
& ./runtimes/llama-swap-286-windows-amd64/llama-swap.exe -validate -config "./profiles/$config"
& '.\LLM Server.exe' --smoke-test
```

## Start and stop

Double-click **LLM Server.exe**. Open the [web interface](http://127.0.0.1:8080/ui/) or set your client's OpenAI-compatible base URL to `http://127.0.0.1:8080/v1`. Clients execute tool calls.

List the available IDs with `(Invoke-RestMethod http://127.0.0.1:8080/v1/models).data.id`. Send a short message to each model you plan to use. The first request loads the weights.

- **Tray controls.** Double-click to open the web interface. Right-click to see the profile, model and power limit, toggle **Start with Windows**, unload the model or exit. Startup is off by default.
- **Status.** Teal means ready, steady amber means loaded and idle, and moving highlights indicate active requests. Muted teal indicates a transition or connection loss. Red indicates an error. Check `logs/native-tray.log` and `logs/native-tray-status.json` inside the selected profile.
- **Idle unloading.** Both profiles use `globalTTL: 3600`. After an hour idle the backend releases memory and the router stays available. A model's `ttl` overrides the global setting.
- **Power.** The helper requests elevation once per session when configured. It applies the limit while a backend runs and restores the previous limit on unload or exit. If another launcher already owns the server, exit through that launcher.

## Runtime dependencies

| Runtime | Windows requirements | Additional dependencies |
|---|---|---|
| Basalt 0.12.0 | NVIDIA Blackwell with CUDA 13 driver | cuBLAS 13.4 DLLs in `bin/`, private Python 3.13 environment from Basalt's `uv.lock`. Video needs FFmpeg DLLs |
| QEngine 2.7.2 | NVIDIA driver with CUDA 13.1 or newer, Visual C++ x64 Redistributable | Python is bundled. AV1 video needs FFmpeg |
| seppia 0.7.0 | NVIDIA driver with CUDA 13, Visual C++ x64 Redistributable | None |
| llama-swap 286 and `LLM Server.exe` | NVIDIA driver with `nvidia-smi` for detection and power control | None |

Install the Visual C++ runtime if needed with `winget install Microsoft.VCRedist.2015+.x64`. Supported image and video formats are in the profile notes.

## Update an existing PC

For an existing installation, give the assistant this prompt:

> Update this PC using README.md and CHANGELOG.md. Record the starting commit and local changes before pulling. Apply the relevant migrations for this GPU, verify the server, and report any remaining work.

1. Run `git status --short` and save `$before = git rev-parse HEAD` in PowerShell. Record the current profile, client model IDs and local overrides. Preserve local changes and ignored configuration. Let active requests finish and exit the tray before replacing the executable.
2. Run `git pull --ff-only`. If it fails, resolve the conflict or divergence before migrating. Avoid resetting local work. Review `git log --reverse --oneline "$before..HEAD"` and `git diff --name-status $before HEAD`. If the pull already happened, use `git reflog` to identify the previous checkout.
3. Match [changelog](CHANGELOG.md) entries to the commits in that range. Apply shared and relevant GPU-specific migrations oldest first. Use the target checkout's catalogs and profile to skip superseded downloads. Check the diff for changes since the last documented release.
4. Verify the tray profile, client IDs, model loading, switching, unloading and power restoration. Follow the [cleanup procedure](OPTIMIZATION.md#clean-up-unused-models-and-runtimes) only after verification.

## Files and profiles

- [profiles/profiles.json](profiles/profiles.json) maps each profile ID to a folder, `display_name`, `gpu_name`, a YAML `config` path relative to `profiles/` and an optional `power_limit_watts`. Omit the limit to leave power unchanged. The tray falls back to the ID if the display name is absent.
- `profiles/<id>/llama-swap.yaml` defines presets and launch commands relative to the repository root. Basalt resolves model and adapter paths relative to its JSON files. Keep hardware-specific findings in the profile's `OPTIMIZATION.md`.
- `profiles/<id>/testing/` and `profiles/<id>/logs/` are ignored. Keep test harnesses, private prompts, raw results and backups there.
- The [model](models/models.json) and [runtime](runtimes/runtimes.json) catalogs pin every download with its version, path and hash. Each runtime version has its own directory. License terms apply to downloads and redistribution.
- [app/README.md](app/README.md) covers building and testing the native launcher. Its source, build scripts and icons live in `app/`.

If the launcher finds no matching profile, fix the registry or choose one with `& '.\LLM Server.exe' --profile rtx5090-32gb`.

## Optimize

Follow the [shared optimization procedure](OPTIMIZATION.md). Standing rules for assistants are in [AGENTS.md](AGENTS.md). Release rules are at the top of the [changelog](CHANGELOG.md).

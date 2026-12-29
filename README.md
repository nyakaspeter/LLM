# Local LLM server

Run local models on Windows with a native tray launcher and llama-swap. This setup targets **single-GPU inference**. The launcher selects a profile using the full name of NVIDIA GPU 0.

| Profile and setup notes | Glimmer 1.5 | Qwen4 and Swift Qwen4 | Loaded power limit |
| --- | --- | --- | ---: |
| [RTX 3090 24 GB](profiles/rtx3090-24gb/OPTIMIZATION.md) | QEngine, 1M | seppia, 512K | 315 W |
| [RTX 5090 32 GB](profiles/rtx5090-32gb/OPTIMIZATION.md) | Basalt, 1M | Basalt, 1M | 450 W |

Both profiles offer standard and `-uncensored` variants that share base files on disk. The 5090 switches variants within a family without reloading. The 3090 currently restarts the backend when switching variants. Both run one model family at a time.

## Set up another PC

For a new configuration, open the clone with an assistant and use this prompt:

> Read README.md and OPTIMIZATION.md. Find, set up and optimize the best local models and runtimes for this PC and my workload. Benchmark suitable candidates and save machine-specific settings and findings under its profile.

To reproduce an existing profile, run commands from the repository root in PowerShell.

1. Check `nvidia-smi -i 0 --query-gpu=name --format=csv,noheader` against [profiles/profiles.json](profiles/profiles.json). Follow the matching profile notes above and check the power limits supported by this card.
2. Install llama-swap 286 at `runtimes/llama-swap-286-windows-amd64/llama-swap.exe`. The launcher expects this exact path. Extract the profile's other runtimes into the directories in [runtimes/runtimes.json](runtimes/runtimes.json). Check the [runtime dependencies](#runtime-dependencies).
3. Download only the files needed by that profile from [models/models.json](models/models.json). Use the pinned repositories and revisions. Save each file at `models/<repository>/<file>`, preserving subdirectories and original names. Verify SHA-256 for each model file and runtime archive. Git includes the launcher and configs. Downloads stay local.
4. Validate the selected profile, then start the server. The smoke test uses automatic GPU detection and checks the launcher and icons without loading weights.

```powershell
$profileId = 'rtx5090-32gb'  # or 'rtx3090-24gb'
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

| Runtime | Windows requirements | Additional dependencies | Limitations |
|---|---|---|---|
| Basalt 0.12.0 | NVIDIA Blackwell with CUDA 13 driver | cuBLAS 13.4 DLLs in `bin/`, private Python 3.13 environment from Basalt's `uv.lock` | Video requires optional FFmpeg DLLs |
| QEngine 2.7.0 | NVIDIA driver with CUDA 13.1 or newer, Visual C++ x64 Redistributable | Python is bundled. AV1 video needs FFmpeg | No AVIF, audio or `/v1/responses` |
| seppia 0.7.0 | NVIDIA driver with CUDA 13, Visual C++ x64 Redistributable | WebP and JSON schema support are built in | No HTTPS image links, AVIF, video or audio |
| llama-swap 286 and `LLM Server.exe` | NVIDIA driver with `nvidia-smi` for detection and power control | None | One GPU per profile |

Install the Visual C++ runtime if needed with `winget install Microsoft.VCRedist.2015+.x64`. Test the formats your client actually sends, including transparent WebP after image conversion.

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
- The model and runtime catalogs hold download locations, revisions or versions, filenames, sizes where available, installation paths and hashes. Keep different runtime versions in separate directories. Preserve verified artifacts until replacements pass validation. License terms apply to downloads and redistribution.
- [app/README.md](app/README.md) covers building and testing the native launcher. Its source, build scripts and icons live in `app/`.

Automatic selection requires one matching GPU name, ignoring case. If detection fails or the match is missing or ambiguous, the launcher exits before starting the router or power helper. Correct the registry or explicitly select a compatible profile with `& '.\LLM Server.exe' --profile rtx5090-32gb`. This override leaves GPU numbering unchanged.

## Optimize and record a release

Follow the [shared optimization procedure](OPTIMIZATION.md). Keep changes scoped to the target PC and leave them available for review. Only commit or push when explicitly requested.

When preparing a release, first finalize the commits being released. Use `git log --reverse --format="%as %h %s"` to check dates and hashes. Add one [changelog](CHANGELOG.md) entry per significant change with its commit hash, date and affected PCs.

Give enough detail to migrate from the previous release. Include old and new paths, model IDs or settings where they changed. Explain which files to reuse, which downloads are superseded and what to verify before removing obsolete files. Keep general setup instructions here and tuning details in the optimization guides.

Record only changes with known commit hashes. Commit the changelog separately before publishing, with the user's authorization. The changelog-only commit needs no entry of its own.

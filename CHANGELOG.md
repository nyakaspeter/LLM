# Changelog

Entries are listed oldest first. When preparing a release:

- Finalize the commits being released. Use `git log --reverse --format="%as %h %s"` to check dates and hashes.
- Add one entry per significant change with its commit hash, date and affected PCs. Record only changes with known commit hashes.
- Give enough detail to migrate from the previous release. Include old and new paths, model IDs or settings where they changed. Explain which files to reuse, which downloads are superseded and what to verify before removing obsolete files.
- Keep general setup instructions in the [README](README.md) and tuning details in the optimization guides.
- Commit the changelog separately before publishing, with the user's authorization. The changelog-only commit needs no entry of its own.

## 2026-10-02

### `fccb895` · RTX 5090 · Initial server

The first profile served `qwen3.8-27b` and `swift-1.5` with NInfer 0.9.1 and llama-swap 260. These installations stored the two `.ninfer` files directly under `models/`.

### `d18c0d1` · RTX 3090 · Separate 24 GB profile

Added the RTX 3090 build of NInfer 0.12.0, profile-specific power settings and separate 168K and 256K presets for Qwen3.8 and Swift 1.5. Clients moving from the original 5090 setup needed the context suffix on each model ID.

### `f789207` · Both PCs · Idle unloading

Changed `globalTTL` from `0` to `3600`. Models now unload after one idle hour while the router stays available. If retaining a custom YAML, check for a per-model `ttl` that overrides the new default. The first request after unloading includes a cold start.

## 2026-10-10

### `980ac79` · RTX 5090 · Profile power limit

Added `profiles/rtx5090-32gb/power-limit.json`. If this file was customized locally, preserve the chosen wattage and whether power management was enabled for the December registry migration.

## 2026-10-19

### `ec9fdb1` · RTX 3090 · NInfer 0.16.0

Updated the 3090 runtime from 0.12.0 and revised the presets. This revision exposed only `swift-1.5-256k` for Swift. The 168K option returned in `f4585b7`.

### `acb2b82` · Both PCs · Power follows model activity

The launcher now waits for a model backend before applying the power limit. Monitoring scripts should expect the original limit while the router is idle and the configured limit while a model is loaded.

### `0bb1a29` · RTX 3090 · Host-memory fallback

Added `scripts/Start-NInfer-3090.ps1` to retry startup after a host-memory allocation failure. Custom NInfer launch commands bypassed this fallback. The December switch to seppia retired the wrapper.

## 2026-10-20

### `f4585b7` · Both PCs · Model directory layout and Swift variants

Model paths changed from `models/<filename>` to `models/<owner>/<repository>/<filename>`. The 3090 gained uncensored Swift presets at 168K and 256K.

**Migration.** Match existing files to the target catalog by hash. Move matching files into their repository directories under the original upstream names, including any supporting files. Update paths in local launch commands and archived YAML before reusing them. If migrating directly off NInfer, skip relocating obsolete packs.

## 2026-10-31

### `26ab791` · RTX 3090 · Uncensored Qwen and NInfer 0.17.0

Added `qwen3.8-27b-uncensored-144k` and `qwen3.8-27b-uncensored-256k`. The shorter stock Swift preset changed from `swift-1.5-168k` to `swift-1.5-144k`. The uncensored Swift preset retained its 168K ID.

## 2026-11-17

### `9bc65a4` · Both PCs · Native Windows tray launcher

`LLM Server.exe` replaced `START.bat`, `scripts/Start-Server.ps1` and `scripts/Gpu-PowerHelper.ps1`.

**Migration.** Stop the old launcher and wait for power restoration. Point custom shortcuts and scheduled tasks at the root executable. Check **Start with Windows** in the tray before adding a startup shortcut. Remove duplicate startup entries so only one launcher owns the router.

## 2026-12-12

### `5efe38a` · RTX 3090 · Qwen4 replaces NInfer presets

Replaced the eight Qwen3.8 and Swift 1.5 presets with Qwen4 35B-A3B on seppia. Qwen4 uses a 512K window and drops the context suffix from the model ID.

**Migration.** Replace saved Qwen3.8 selections with `qwen4-35b-a3b` or `qwen4-35b-a3b-uncensored`. For Swift, use the December 13 replacements below. Remove references to `Start-NInfer-3090.ps1` and the old Qwen3.8 Jinja template. If upgrading past December 25, skip the standalone uncensored packs and use the adapters in `ee09972`.

## 2026-12-13

### `f1f953b` · RTX 3090 · Swift Qwen4

Added Swift Qwen4 on seppia build `b0491ed`. Replace saved Swift 1.5 selections with `swift-qwen4-35b-a3b` or `swift-qwen4-35b-a3b-uncensored`. Both accept 512K context. The official build in `ba804cd` supersedes this development build.

## 2026-12-16

### `5035b96` · Both PCs · README cleanup

Removed an obsolete repository note. No installation changes.

## 2026-12-23

### `8da4b5b` · Both PCs · GPU matching by name

Power configuration changed from `gpu_uuid` to `gpu_name`. For custom profiles, use the exact model name reported by `nvidia-smi`. Preserve the local power preference. If updating through `51cc82c`, enter it directly in the new registry.

### `ba804cd` · RTX 3090 · Official seppia 0.7.0

All four Qwen4 and Swift commands now use `runtimes/seppia-0.7.0-windows-cu134/bin/seppia.exe`. Update any custom paths to the old build. The model files, IDs and context limits stayed the same.

## 2026-12-24

### `e5eeeaf` · RTX 3090 · Glimmer 1.5

Added `muse-glimmer-1.5-30b` using glimmer-turbo-win 0.6.0 and GGUF weights. If upgrading through `97d1a0f`, skip this runtime and its weights.

## 2026-12-25

### `97d1a0f` · Both PCs · Router upgrade and 3090 Glimmer backend

- **Both PCs.** The rebuilt launcher expects `runtimes/llama-swap-286-windows-amd64/llama-swap.exe`. Install version 286 before starting the updated executable. Retire version 260 after checking local launch scripts.
- **RTX 3090.** Glimmer kept its ID and moved to QEngine 2.7.0 with a 1M window. Install the bundled Python runtime under `runtimes/qengine-2.7.0-win-x64/` and the INT4 checkpoint under `models/meta-models/Muse-Glimmer-1.5-30B-INT4/`. Verify Glimmer loads before removing the old Glimmer GGUF and glimmer-turbo-win installation. Keep seppia for Qwen4 and Swift.

### `ee09972` · RTX 3090 · Shared base files for uncensored presets

- **Glimmer.** Added `muse-glimmer-1.5-30b-uncensored`. Keep the stock INT4 weights. The new preset needs both the refusal-direction GGUF referenced by `QE_STEER` and the tracked `glimmer-uncensored.json` referenced by `QE_STEER_META`.
- **Qwen4 and Swift.** The existing uncensored IDs now load their respective Heretic LoRAs with the standard weights. Keep the standard shards, matching vision projectors and DFlash 2 drafter. After testing both variants, remove only the superseded full uncensored shards and their unused projectors. Preserve the `lora/` subdirectories inside those same repositories.

## 2026-12-29

### `7a4965d` · RTX 5090 · Glimmer on Basalt

Replaced NInfer Qwen3.8 and Swift 1.5 with `muse-glimmer-1.5-30b` and `muse-glimmer-1.5-30b-uncensored`. The two IDs share one NVFP4 pack and a running Basalt engine.

**Migration.** Install Basalt 0.12.0 with its private Python environment and cuBLAS 13.4.0.1. Use the pack and vector referenced by `profiles/rtx5090-32gb/glimmer.json`. Resolve its paths relative to that JSON file. Update saved client selections because the old IDs have no automatic mapping. After both Glimmer variants load, check the old flat and repository-specific model directories for unused `.ninfer` files.

### `51cc82c` · Both PCs · Automatic profile selection and tray activity

The launcher now selects a profile using NVIDIA GPU 0. The tray animates while requests are in flight. If no single profile matches, the launcher exits before starting the router or power helper.

**Migration for custom profiles.**

1. Add the profile under `profiles` in `profiles/profiles.json`. Use its folder name as the ID and set `display_name`, the full `gpu_name` and `config` relative to `profiles/`, for example `rtx3090-24gb/llama-swap.yaml`.
2. Transfer a locally tuned `power-limit.json` value from `watts` to `power_limit_watts`. If power control was disabled, omit `power_limit_watts`. The supplied entries use 315 W for the 3090 and 450 W for the 5090.
3. Replace calls to `scripts/Select-Profile.ps1` with automatic detection or `LLM Server.exe --profile <id>`. Confirm the selected profile in the tray before removing the old machine-local `profiles/CURRENT`. It may appear as untracked after pulling.

**Catalog renames.** Update local download scripts and verification tools. Existing verified artifacts stay in place.

| Previous path | New path |
| --- | --- |
| `models/downloads.json` | `models/models.json` |
| `runtimes/downloads.json` | `runtimes/runtimes.json` |

### `e440eef` · RTX 5090 · Qwen4 and Swift Qwen4 at 1M context

Added `qwen4-35b-a3b` and `swift-qwen4-35b-a3b`, each with an `-uncensored` alias. Glimmer remains available. The RTX 3090 presets and dependencies are unchanged.

**Migration from the Glimmer-only profile.**

1. Reuse llama-swap 286, Basalt 0.12.0, its Python and cuBLAS dependencies, and the existing Glimmer files. Add the four files pinned in [models/models.json](models/models.json) for the new presets.

   | Preset | NVFP4 pack | Uncensored add-on |
   | --- | --- | --- |
   | [Qwen4](profiles/rtx5090-32gb/qwen4.json) | jesdga Qwen4 | lilcheaty refusal-projection vector |
   | [Swift Qwen4](profiles/rtx5090-32gb/swift-qwen4.json) | ukisai Swift | empyrealworks `swift-qwen4-refusal-clamp.gguf` only |

2. Keep the filenames and directories referenced in each JSON. If Swift previously used the generic vector, retain that file for Qwen4. The 3090 Heretic LoRAs exceed this Basalt version's rank limit.
3. Restart the tray and confirm six IDs. Alternate standard and uncensored requests within each family and check that the backend stays loaded. Switching between families should replace the backend. Verify Glimmer still loads before clearing unused test packs.

**Repository layout for both PCs.** Update local automation from `scripts/Build-NativeTray.ps1` and `scripts/Build-TrayIcons.ps1` to the same filenames under `app/`. The shared guide moved from `docs/OPTIMIZATION.md` to [OPTIMIZATION.md](OPTIMIZATION.md). These moves require no launcher rebuild.

### `a48dd09` · RTX 3090 · QEngine 2.7.2 and one process for both Glimmer IDs

`muse-glimmer-1.5-30b` and `muse-glimmer-1.5-30b-uncensored` now share one QEngine process, so switching between them no longer reloads the model. QEngine 2.7.2 also fixes tool calls with unknown or repeated parameters. The model IDs, the Qwen4 and Swift presets and the RTX 5090 profile are unchanged.

**Migration.**

1. Download QEngine 2.7.2 from [runtimes/runtimes.json](runtimes/runtimes.json), verify its hash and extract it to `runtimes/qengine-2.7.2-win-x64`. Reuse all model files, including the refusal-direction vector, which is now loaded for both IDs.
2. Carry over local changes to the Glimmer preset. The separate `muse-glimmer-1.5-30b-uncensored` entry is gone from `llama-swap.yaml`; `setParamsByID` creates that ID and overrides any `steering` value a client sends. `GLIMMER_POOL_GB` went from 7 to 6, because 2.7.2 needs about 0.5 GB more VRAM with the vector.
3. Restart the tray and confirm six IDs. Model lists now show the Glimmer IDs instead of display names. Alternate requests between both Glimmer IDs and check that the backend process stays the same.
4. Remove `runtimes/qengine-2.7.0-win-x64` after Glimmer, Qwen4 and Swift pass.

### `4af0e05` · Both PCs · Assistant rules and shorter README

Added [AGENTS.md](AGENTS.md) with the standing rules for assistants. The release rules moved from the README to the top of this file, and engine format limits are now only in the profile notes. No migration is needed. Claude Code ignores `AGENTS.md` if the repository or a folder above it has a `CLAUDE.md`.

## 2026-12-30

### `cdffb19` · RTX 4090 · New 24 GB profile

Added `rtx4090-24gb` with the same six model IDs, engines and context sizes as the RTX 3090 and a 350 W limit. The shared [OPTIMIZATION.md](OPTIMIZATION.md) gained selection priorities, speed targets and test planning. Existing RTX 3090 and RTX 5090 installations need no migration.

## 2026-12-31

### `a0d0256` · All PCs · 300 W on the RTX 3090 and new profile notes

- **RTX 3090.** `power_limit_watts` went from 315 to 300. Restart the tray to apply it. To keep the previous limit, set the value back to 315. Models, runtimes and IDs are unchanged.
- **All PCs.** Each profile's notes moved from `OPTIMIZATION.md` to `PROFILE.md` in the same folder and now share one layout. Engine dependencies moved there from the README. Transfer unpushed edits from the old file and update local links or scripts. The shared [OPTIMIZATION.md](OPTIMIZATION.md) in the repository root keeps its name.

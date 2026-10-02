# Local LLM server

Shared Windows launcher and llama-swap router, with model selection, inference backends and tuning chosen separately for each PC.

## Set up another PC

Clone the repo, open it with the assistant, and use this prompt:

> Read README.md. Find, set up and optimize the best local models and runtimes for this PC and my workload. Benchmark suitable candidates and save machine-specific settings and findings under its profile.

Inspect hardware and workload before downloading. Research current primary model cards, quality evaluations, backend compatibility and comparable hardware reports. Choose models for task quality, latency, context and memory headroom; do not assume the current 5090 models, NInfer, NVFP4, 256K or FP8 KV suit every PC. Verify requested tools, vision and reasoning.

Download and verify only the selected artifacts; preserve original filenames and record model revisions/hashes in models/downloads.json and runtime versions/URLs/hashes in runtimes/downloads.json. Use resumable downloads. Keep existing verified weights until replacements pass verification. Model weights and runtime binaries live under the shared root models/ and runtimes/ folders, so multiple profiles can reuse identical artifacts. Keep different runtime versions in distinct directories. The shared launcher uses llama-swap v260 at `runtimes/llama-swap-260-windows-amd64/llama-swap.exe`; its path is defined directly in scripts/Start-Server.ps1.

The tracked manifests in `models/downloads.json` and `runtimes/downloads.json` describe available artifacts, including llama-swap. Download only artifacts selected for this PC. Binary contents remain ignored by Git; manifests are shared so multiple profiles can reuse the same downloads.

## Files and profiles

The root contains generic docs, launcher scripts and shared models/ and runtimes/ artifact folders. These binaries are ignored by Git and downloaded locally; their downloads.json manifests are tracked and profiles can reuse them. Machine-specific configuration and findings belong under `profiles/<pc-or-hardware>/`:

- `llama-swap.yaml`: the single model/backend configuration for this profile, tracked so settings can be synced between PCs. Review profile changes before committing or pulling.
- `OPTIMIZATION.md`: hardware/model-specific tuning methodology and assumptions. The general reference procedure lives in `docs/OPTIMIZATION.md`.
- `power-limit.json`: ignored power settings tied to the actual GPU UUID and tested wattage. Query UUID with `nvidia-smi --query-gpu=name,uuid --format=csv,noheader`. Never inherit another PC's UUID or power/clock settings.
- `testing/`: ignored per-PC test scripts, fixtures, results and experiment backups. Fresh clones create their own tests.
- `logs/`: ignored server logs, dated findings and configuration backups. Keep private prompts and raw request logs here, outside Git.

`profiles/CURRENT` is the machine-local selector: it selects a profile and is ignored by Git. Select a profile using `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/Select-Profile.ps1 -Profile <profile-name>`. Selection writes only this pointer; it does not copy or overwrite model settings. The 5090 profile is a reference, not an automatic choice for another PC.

YAML commands run from the repository root, so use paths such as `./models/<original-filename>` and `./runtimes/<runtime-version>/<executable>`; request logs belong under `./profiles/<profile-name>/logs/`. Each model can use a different compatible backend; confirm API endpoints, health checks and shutdown behavior. llama-swap is the common routing layer.

## Start and stop

Run START.bat. It calls scripts/Start-Server.ps1 in the same CMD window. API: http://127.0.0.1:8080/v1; interface: http://127.0.0.1:8080/ui/. Only one model is loaded at a time in the reference profile. Clients execute tool calls.

Press any key to stop the server and restore configured GPU power limits. Closing the window stops the server; the hidden elevated helper attempts power restoration after owner exit. Restoration requires the helper to remain alive. No power limit is applied without the selected profile's enabled, matching configuration.

## Optimize and sync

Read docs/OPTIMIZATION.md. Benchmark one model at a time; create or adapt local harnesses. Validate runtime flags and YAML, test production routes and required features, near-limit retrieval, sustained generation after long prompts, and model switching. Record repeated-run spread, quality checks, failures, selected arguments and rollback paths under the PC profile. A short retrieval answer is not proof of full-context decode performance. Preserve existing IDs when retaining models; name replacements accurately. Do not alter another PC's active setup.

Commit reusable profiles and shared improvements, then push/pull between PCs. Models, backend installations, power settings, testing and logs remain local. The private remote is https://github.com/nyakaspeter/LLM. Clone with `gh repo clone nyakaspeter/LLM` or `git clone https://github.com/nyakaspeter/LLM.git` using an authorized GitHub account. Runtime/model license terms still apply to downloads and redistribution.

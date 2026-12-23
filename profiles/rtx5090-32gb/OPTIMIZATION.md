# RTX 5090 32 GB profile

This profile uses Qwen3.8 27B QUASAR NVFP4 QAT and Swift 1.5 mixed NVFP4/FP8 through NInfer Windows 0.9.1 and llama-swap v260. The artifact catalogs are models/downloads.json and runtimes/downloads.json at the repository root. This is a hardware-specific operating point, not a recommendation for every PC. Read docs/OPTIMIZATION.md for the general model-selection and tuning procedure.

## Current configuration

| Model | Context / GPU KV capacity | KV | Speculation | Prefill chunk | Optional proposal head |
| --- | ---: | --- | --- | ---: | --- |
| Qwen3.8 27B (QUASAR) | 262144 | FP8 | DFlash2, 11 drafts | 8192 | On |
| Swift 1.5 | 262144 | FP8 | DFlash2, 9 drafts | 4096 | Off |

Both profiles retain vision, tools and reasoning. One generation runs at a time; switching unloads the previous model. Models unload after one hour idle. Default output allowance is 32768 tokens, within the total input/output context. The selected sampling and allocation arguments are authoritative in this profile's llama-swap.yaml.

The GPU was tuned to a 450 W limit. The limit is stored in this profile's tracked power-limit.json and applies to any GPU named NVIDIA GeForce RTX 5090. No undervolting, overclocking or locked clocks were applied. Models and runtime installations are shared root artifacts, while this profile's logs and testing remain local.

## Measured results, 1 October 2026

At 450 W, final two-seed short-prompt code/prose decode averages were 402.94 / 249.37 tok/s for QUASAR and 327.67 / 231.25 for Swift. These small workload-specific comparisons are not universal speed or quality guarantees.

Cold prefill of 78061 tokens took 11.22 s for QUASAR (~6960 tok/s). Swift's three-repeat final median was 13.578 s (~5750 tok/s). These are fresh-prompt measurements, not prefix-cache throughput.

The initial power sweep used three code/prose repeats per operating point and separate cold ~78K retrieval requests. At 450 W, code/prose medians remained within 3.75% of the same-run 600 W reference. At 400 W, Swift code slowed about 20% and QUASAR code/prose about 7%; 450 W was selected because generation mattered more than prefill. Retuning did not find a balanced improvement over the selected draft counts or chunks. The decode means above and initial sweep medians have different sampling; do not combine them as one matched benchmark.

Both models passed retrieval with 254861 prompt tokens at the earlier 600 W operating point. The answer was short (nine tokens), so this establishes retrieval/fit, not sustained full-context decode performance. Later 450 W validation covered arithmetic, image OCR, reasoning/effort options, tools and streaming; it did not repeat the full 254861-token test. Long-session decode can differ substantially from short-prompt results.

## Local evidence and harnesses

Raw results and experiment backups are under this profile's testing/results and testing/reference. Existing model-specific harnesses are under testing/scripts and the vision fixture under testing/fixtures; all are ignored by Git. They were written for particular models, runtime flags, contexts and power experiments. Inspect and adapt before rerunning, especially historical probes for removed models. They do not automatically apply winners. New runs should use dated directories and preserve configuration backups.

The former detailed setup history is under logs/machines/rtx5090-2026-10-01.md. The previous long harness guide is archived at logs/optimization-guide-before-audit.md. Historical reports preserve old paths as records; use the current layout for new work.

From the repository root, validate with:

```powershell
& ./runtimes/llama-swap-260-windows-amd64/llama-swap.exe -config ./profiles/rtx5090-32gb/llama-swap.yaml -validate
```

Select with scripts/Select-Profile.ps1 -Profile rtx5090-32gb, which writes profiles/CURRENT. `LLM Server.exe` reads that selector, uses this profile's YAML and logs, and applies its power limit if the GPU model matches. Choose Exit in the tray menu to stop the server and restore the previous limit. Keep all machine-specific tests and logs under this profile.

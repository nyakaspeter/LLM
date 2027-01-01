# Single RTX 4090 24 GB inference on Windows

This profile runs one backend at a time through llama-swap 286, using the [active presets](llama-swap.yaml). It keeps the six client IDs used by the 5090. It was optimized for PCs with **32 GB of system RAM**.

## Current setup

| Model ID | Runtime | Weights | KV cache | Context | Uncensored add-on |
| --- | --- | --- | --- | ---: | --- |
| `muse-glimmer-1.5-30b` | [QEngine 2.7.2](https://github.com/bpx03/QEngine/releases/tag/v2.7.2) | INT4 | 4-bit | 1,048,576 | Refusal-direction vector |
| `qwen4-35b-a3b` | [seppia 0.7.0](https://github.com/sfumato-ai/seppia/releases/tag/v0.7.0) | UD-IQ4_XS | seal4 | 524,288 | Heretic v3 LoRA |
| `swift-qwen4-35b-a3b` | seppia 0.7.0 | IQ4_XS | seal4 | 524,288 | Swift Heretic LoRA |

Context includes templates, images, reasoning and output.

- **Uncensored variants.** Append `-uncensored` to a model ID. Glimmer switches steering inside one process. Qwen4 and Swift each share base files with their own variant on disk. Switching either pair reloads seppia to apply or remove its LoRA. Allow time for loading.
- **Power.** The launcher requests 350 W while a backend is loaded and restores the previous limit on unload or exit. Allow the Windows elevation prompt for power control. See the [power sweep](#power-sweep).
- **Memory.** All four Qwen IDs passed retrieval at 515,174 input tokens. Leave GPU-heavy applications closed for long sessions. Free VRAM fell to 112 MiB in testing. See the [512K comparison](#higher-context-comparison-2026-12-30) for performance and memory measurements.
- **Idle unloading.** The router unloads idle models after one hour.
- **API.** Use Chat Completions at `http://127.0.0.1:8080/v1`. The web interface is at `http://127.0.0.1:8080/ui/`.

## Reproduce the installation

Follow the [shared setup](../../README.md#set-up-another-pc). Verify [model files](../../models/models.json) and [runtime archives](../../runtimes/runtimes.json) against the catalogs. Use llama-swap 286, the Windows x64 Visual C++ runtime and an NVIDIA driver supporting CUDA 13.4.

- **Glimmer** uses both Meta INT4 directories including the assistant, the alesha-pro vector and [its metadata](glimmer-uncensored.json). Use QEngine's bundled Python. The GPU pool is 6 GB with up to 9 GB of host memory for idle chats and eight slots.
- **Qwen4 and Swift** use both GGUF shards and the matching BF16 projector from each of the unsloth and ukisai repositories. Keep the shared RadixArk DFlash 2 drafter and both OS-Software LoRAs referenced in the YAML. Use the Windows cu134 build of seppia 0.7.0.

### Runtime dependencies

| Runtime | Windows requirements | Additional dependencies |
| --- | --- | --- |
| QEngine 2.7.2 | NVIDIA driver with CUDA 13.1 or newer, Visual C++ x64 Redistributable | Python is bundled. AV1 video needs FFmpeg |
| seppia 0.7.0 | NVIDIA driver with CUDA 13, Visual C++ x64 Redistributable | None |

The [shared requirements](../../README.md#runtime-dependencies) also apply.

## Earlier measurements (2026-12-29)

These trials included a previous Basalt-Ada configuration. The active runtime table above supersedes the earlier selections.

POSEIDON ran Windows 11 Pro build 26300, Ryzen 7 7800X3D, 32 GB RAM (about 24 GiB initially free), CT4000P3PSSD8 NVMe (about 2.46 TiB free), driver 621.47, CUDA driver 13.5, SM 8.9, 24,564 MiB VRAM (23,390 MiB free at inventory). The card's 450 W limit was unchanged. Supported range 150–450 W.

The table reports median generated tokens per wall second for code and prose, in that order. Each cell covers three 512-token runs per workload after warmup, alternating order, temperature 0, seed 42, low reasoning on Glimmer and none on Qwen. Timings include prompt work and router overhead. The comparison covers whole presets with different packs and KV formats. File caching, downloads and desktop activity affected load times.

| Runtime and test context | Glimmer | Qwen4 | Swift |
| --- | ---: | ---: | ---: |
| QEngine 2.7.2, 1M | 263 / 165 | — | — |
| Basalt-Ada 0.12.0-ada.1, 512K | 215 / 122 | 502 / 296 | 480 / 302 |
| [Basalt-4090 0.11.0-4090.5](https://github.com/antoinewakim/Basalt-4090/releases/tag/v0.11.0-4090.5), 384K Glimmer, 512K Qwen | 244 / 127 | 490 / 284 | 456 / 293 |
| [Basalt-RTX40 0.3.20](https://github.com/FahadAlAlawi/basalt-RTX40/releases/tag/Basalt-RTX40-v0.3.20), 512K | 202 / 115 | 313 / 226 | 388 / 227 |
| seppia 0.7.0, 512K | — | 647 / 365 | 662 / 349 |
| [seppia 0.8.7](https://github.com/sfumato-ai/seppia/releases/tag/v0.8.7), 512K | — | 186 / 107 | 230 / 103 |
| seppia 0.8.7, limited to one slot and 2500M host experts, 512M VRAM reserve | — | 625 / 343 | — |

Glimmer's QEngine range was 239–283 for code and 163–169 for prose. It served the 120K retrieval in 21.3 s versus 33.8 s on Basalt-Ada, 35.3 s on Basalt-4090 and 69.7 s on RTX40. Basalt-4090 needed the cache interval flag removed and failed at 512K. Its release also rejected the paired adapter syntax.

### Capacity and tradeoffs

Three codes were embedded at about 5%, 50% and 95% of random filler. The stock retrieval requests below recovered all three. Follow-ups edited the final instruction, which can require prefix reprocessing. Each depth is a single trial.

- **Glimmer** read 1,020,208 tokens at 2,604 tokens/s, generated 512 at 113.2 tokens/s and finished in 397.9 s. The follow-up reused 1,020,205 tokens and took 2.51 s. Minimum free VRAM was 1,431 MiB.
- **Basalt-Ada** finished Qwen4 at 1,020,090 tokens in 171.8 s but reported CUDA allocation failures. A follow-up took 165 s. At 507,090 tokens both models took about 78 s and Qwen4 still reported allocation failures. At 254,090 tokens Qwen4 took 12.84 s, generated at 284 tokens/s and kept 1,256 MiB VRAM free. The first 256K trial ranged from 335–522 for code and 278–314 for prose. The reduced window avoids the larger allocation and retains the 5090's NVFP4 KV format.
- **[Seppia 0.7.0](https://github.com/sfumato-ai/seppia/releases/tag/v0.7.0)** was benchmarked with IQ4_XS, seal4 KV, DFlash 2 and vision. Switching Qwen4 variants reloaded the weights in 27.3 s and the run left as little as 3,055 MiB of RAM available. Retrieval at 382,090 tokens took 28.25 s on Qwen4, with 1,010 MiB minimum VRAM free across the run. Code ranged from 592–711 and prose 365–382. Version 0.8.7 used memory mapping for the n-gram table by default. Tuning restored pinned reads and a 0.41 s follow-up at 120K, but the tuned build rejected 507K when its KV pool could not grow.
- **Windows memory** changed during these tests. Windows expanded its commit limit automatically. Free commit sometimes fell below 500 MiB even with ample physical RAM. Basalt reported disabling parked conversations and seppia reduced its host cache. Expect some prompt rereads. Keep the system-managed page file available and close memory-heavy programs if loading fails. No OS settings were changed.

### Final checks

| Preset | Code median (range) | Prose median (range) | Retrieval wall time |
| --- | ---: | ---: | ---: |
| Qwen4 Basalt-Ada | 446 (330–508) | 209 (198–221) | 18.24 s at 254,090 tokens |
| Swift Basalt-Ada | 473 (433–545) | 300 (281–309) | 18.29 s at 254,090 tokens |
| Qwen4 seppia trial | 673 (592–711) | 381 (365–382) | 28.25 s at 382,090 tokens |
| Swift seppia trial | 678 (664–694) | 359 (351–361) | 28.06 s at 382,090 tokens |

- The combined default run left at least 1,188 MiB of VRAM and 9,899 MiB available system RAM. Shared GPU usage peaked at 2,521 MiB. The Swift seppia trial reached 15,078 MiB shared and 962 MiB free VRAM. Shared GPU usage includes mapped host buffers. Measurements used nvidia-smi at 500 ms and Windows counters roughly every 3 s, so shorter peaks can be missed.
- All six default IDs answered 323 for 17 × 19, streamed PARIS, returned JSON with value 51 and called the record tool with 73. PNG, JPEG, GIF and transparent WebP data URLs passed a solid-color check. Switching to each paired ID took about 0.12 s including the reply. Logs showed one backend load per family until explicit unload, then Glimmer reloaded in 52.6 s. The launcher smoke test detected `rtx4090-24gb`.
- On six simple known-answer questions, both Glimmer IDs got 6/6. Both variants of each Qwen family got 5/6. All four missed Python `"planet"[1:5:2]` (expected `ln`). These are smoke checks. They do not establish comparative model quality or adapter effectiveness.
- The router tests used isolated loopback ports, with extra startup time allowed in the harness. Long retrieval was stock only. No full reasoning sweep, refusal-rate comparison, cross-variant cache audit, remote URL, video, power sweep, one-hour timer wait or concurrency stress test was performed. FFmpeg was not installed for Basalt. Local evidence is under `logs/2026-12-29/` and scripts are under `testing/`, both ignored. The baseline was a fresh clone at `2dacf51`. To roll back registration, remove only the 4090 entry from the registry.
- Cleanup removed the unused Basalt-4090, Basalt-RTX40 and seppia 0.8.7 directories, test ZIPs and temporary uv tool and cache. E: free space increased by 5.38 GiB.
- After removing the alternate configuration, the active YAML passed validation. Model benchmarks were not repeated because the active settings were unchanged.

## Higher-context comparison (2026-12-30)

The comparison used isolated test configurations before the selected settings were activated. For 512K, the best sustained decode in this round came from seppia 0.7.0 using the 3090's Qwen definitions with IQ4_XS, seal4, DFlash 2 and vision. All four IDs passed. The tradeoffs are a weight reload between variants, more host memory use and little space for other GPU workloads.

One trial per row, same desktop, unchanged 450 W limit, temperature zero, seed 42, reasoning off. Each fresh prompt placed three codes at 5%, 50% and 95% depth. All runs recovered all three and generated 512 tokens. The next request retained the conversation, appended a simulated tool exchange and asked for the codes and platform number. All returned the correct values. Follow-up time includes the whole reply. Decode rates exclude prefill.

| Runtime and model | Input tokens | Prefill s | Decode tokens/s | Follow-up s |
| --- | ---: | ---: | ---: | ---: |
| seppia Qwen4 | 515,174 | 39.9 | 319 | 0.23 |
| seppia Swift | 515,174 | 38.7 | 276 | 0.25 |
| seppia Qwen4 with LoRA | 515,174 | 40.0 | 254 | 0.25 |
| seppia Swift with LoRA | 515,174 | 39.6 | 316 | 0.27 |
| Basalt-Ada Qwen4 NVFP4, 384K | 382,090 | 17.7 | 239 | 0.25 |
| Basalt-Ada Qwen4 NVFP4, 512K, prefill capped at 8,192 | 515,174 | 58.9 | 83 | 0.57 |
| Basalt-Ada Qwen4 STQ 4.00 bpw, 512K | 515,174 | 38.9 | 181 | 0.57 |
| Basalt-Ada Qwen4 STQ 4.00 bpw, 1M | 1,020,090 | 236.5 | 20 | 2.03 |

- **Caching.** All 512K runs reused 515,685 tokens and processed 86 new tokens. The 1M STQ follow-up reused 1,020,601 tokens. Earlier tests edited the last user prompt. Those rereads do not predict cache reuse when a tool result is appended.
- **Memory.** The stock seppia run reached 112 MiB free VRAM, 617 MiB available RAM and 319 MiB of commit headroom. Windows reported up to 15,118 MiB of shared GPU memory including mapped buffers. Seppia automatically reduced host KV parking to 3,219 MiB. The LoRA run reached 114 MiB free VRAM. Check for memory pressure with other applications open.
- **Basalt-Ada 0.12.0-ada.1.** All tests used NVFP4 KV and direct PLE reads. NVFP4 weights at 384K skipped a draft graph under memory pressure. At 512K the smaller prefill chunks still produced CUDA allocation warnings and left 85 MiB free. The earlier automatic 512K run reached 111 tokens/s on a slightly shorter prompt. The earlier 1M NVFP4 result was 104 tokens/s, so it was not repeated.
- **STQ.** The [stock Qwen4 pack](https://huggingface.co/florian862-art/Qwen4-35B-A3B-STQ-Basalt/tree/58b1cbd6553fa2e92d0413e93529b7b99fc0d3e2) loaded 17.4 GiB of weights on GPU versus 19.1 GiB for NVFP4. At 512K it left at least 944 MiB free and passed 5/6 basic questions by answer content, missing the Python slice. At 1M it hit CUDA allocation warnings and left 98 MiB free. No Swift STQ pack was tested. The 512K STQ adapter was checked only at short context.
- **Scope.** These are single-request screening measurements. No full quality evaluation, concurrent stress test, power tuning or Glimmer retest. The first NVFP4 warmups stopped due to argument splitting and were rerun with explicit arguments. Local harness and evidence are in `testing/context30.py` and `logs/2026-12-30/`, including the verified STQ file metadata in `stq.json`.
- **Image checks.** The first seppia adapter image calls sent malformed message lists. Both LoRA IDs passed the corrected PNG, JPEG, GIF and transparent WebP checks in `media512`. The two STQ IDs also passed the short image checks. All test routers were unloaded and stopped.

## Activation and cleanup (2026-12-30)

Activated the tested seppia 0.7.0 definitions for Qwen4 and Swift at 524,288 tokens. The Glimmer section and steering metadata are unchanged. Removed the superseded 4090 Basalt configs, local Basalt packs, two Basalt-only vectors, the Ada runtime and its private Python installation. Free space on E: increased by 113.1 GiB. Other PCs retain their profile definitions and download catalog entries.

After cleanup the router validated the YAML and the launcher detected the 4090. All six IDs returned 323 for 17 × 19 through an isolated router. Switching from stock to LoRA took 43.2 s for Qwen4 and 43.1 s for Swift, including the reply. Glimmer switched in 0.16 s. Unload succeeded. The identical 512K definitions had already passed the near-limit checks above, so those checks and the unchanged Glimmer benchmarks were not repeated. Local evidence is under `logs/2026-12-30/activation/` and `logs/2026-12-30/active512/`. The prior configuration backup requires downloading the removed Basalt dependencies again to run.

## Glimmer cache and loaded power limit (2026-12-30)

**Decision.** Match the 3090's Glimmer pool, host cache and eight slots. Keep 1,048,576 tokens per conversation. Use 350 W across all six IDs when a backend is loaded. On the three standard models together, the same mix of requests took 79.86 s and 25.78 kJ at 350 W versus 75.90 s and 28.01 kJ at 450 W. That saved 7.9% GPU energy for 5.2% more time. At 300 W the same work took 84.91 s and 24.61 kJ. Glimmer prefill slowed by 25% there, while 350 W kept generation within 1% of stock on each model. Workloads dominated by long new prompts pay the largest time cost.

### Glimmer at 6 GB GPU and 9 GB host

The previous settings were 5 GB GPU and 4 GB host. QEngine reported a 5.97 GB pool with 5,481 pages and 1,372,672 total KV positions including window rings, up from 1,136,128. The host setting is a ceiling for idle chats. The single-chat run did not fill it or exercise eight concurrent slots. At 450 W both IDs passed arithmetic, streaming, JSON schema, tool calls, PNG, JPEG, GIF and transparent WebP. The standard ID passed again after the long request. Minimum free VRAM was 683 MiB versus 1,431 MiB in the earlier smaller-pool test. Windows available memory bottomed at 8,384 MiB and commit headroom at 611 MiB.

The same 1,020,208-token prompt tested retrieval at 5%, 50% and 95% depth. Both runs returned all three codes, generated 512 tokens and then returned the codes plus the correct platform after a tool turn. The follow-up reused 1,020,209 of 1,020,567 input tokens. These are single runs at each limit, sampled every 500 ms.

| Limit | Prefill tok/s | Decode tok/s | Wall s | GPU kJ | Mean W | Peak °C | Free VRAM min MiB | Follow-up s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 450 W | 2616 | 130.0 | 395.36 | 172.95 | 437.4 | 74.8 | 683 | 0.592 |
| 350 W | 2348 | 130.2 | 439.93 | 153.16 | 348.2 | 68.0 | 627 | 0.620 |

The 350 W run saved 11.4% GPU energy and added 44.6 s for the full initial request. The shipping launcher passed profile detection and the router validated the YAML. With the launcher, GPU 0 went from 450 W to 350 W on load, back to 450 W on manual unload, then to 350 W on uncensored reload and 450 W on exit. The other sweep runs used an isolated router and temporary power control.

### Power sweep

GPU 0 supported 150–450 W and started at 450 W. After warmup, each model ran three rounds with forward, reverse and rotated limit order. Each round paired a fresh ~49K-token prefill with a 1,536-token generation on a short prompt. Generation tasks covered a B-tree, travel guide and SQL parser. All caps produced identical text for each matched model and generation task. PP means prefill and TG means generation. Rates are pooled over each phase. Watts and tokens/J use instantaneous GPU samples about every 100 ms integrated over backend phase timings. Time and kJ cover all six requests per row including overhead and short prefill answers, excluding loading, warmup and pauses. Energy estimates cover the GPU alone.

| Model | Limit W | PP tok/s | PP W | PP tok/J | TG tok/s | TG W | TG tok/J | Time s | kJ | Peak °C | Cap active % |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Glimmer | 450 | 7858 | 439.8 | 17.87 | 225 | 348.8 | 0.65 | 40.24 | 15.67 | 70.0 | 48 |
| Glimmer | 400 | 7498 | 392.5 | 19.11 | 225 | 346.9 | 0.65 | 41.13 | 15.10 | 67.5 | 49 |
| Glimmer | 350 | 6949 | 345.0 | 20.14 | 224 | 336.6 | 0.67 | 42.72 | 14.47 | 65.0 | 76 |
| Glimmer | 325 | 6474 | 317.5 | 20.39 | 224 | 317.8 | 0.71 | 44.41 | 14.02 | 63.0 | 93 |
| Glimmer | 300 | 5886 | 297.7 | 19.77 | 222 | 296.5 | 0.75 | 46.82 | 13.82 | 62.6 | 98 |
| Glimmer | 250 | 4616 | 248.1 | 18.61 | 216 | 245.4 | 0.88 | 54.26 | 13.34 | 60.2 | 97 |
| Qwen4 | 450 | 17415 | 420.0 | 41.46 | 500 | 288.1 | 1.74 | 18.04 | 6.28 | 65.0 | 47 |
| Qwen4 | 400 | 16925 | 380.5 | 44.49 | 497 | 284.6 | 1.75 | 18.22 | 5.98 | 62.9 | 47 |
| Qwen4 | 350 | 16420 | 329.7 | 49.81 | 499 | 284.0 | 1.76 | 18.96 | 5.76 | 61.7 | 45 |
| Qwen4 | 325 | 16002 | 313.5 | 51.05 | 500 | 279.9 | 1.79 | 18.75 | 5.52 | 59.7 | 47 |
| Qwen4 | 300 | 15372 | 286.2 | 53.72 | 494 | 285.1 | 1.73 | 19.21 | 5.45 | 58.6 | 51 |
| Qwen4 | 250 | 13202 | 244.1 | 54.08 | 486 | 241.8 | 2.01 | 20.95 | 5.05 | 56.0 | 95 |
| Swift | 450 | 17469 | 414.1 | 42.19 | 520 | 283.8 | 1.83 | 17.62 | 6.06 | 63.5 | 42 |
| Swift | 350 | 16440 | 336.2 | 48.91 | 521 | 281.1 | 1.85 | 18.17 | 5.55 | 60.0 | 46 |
| Swift | 300 | 15521 | 287.2 | 54.05 | 521 | 285.7 | 1.82 | 18.88 | 5.34 | 56.6 | 53 |

The software power cap was active during part of each run. No sampled thermal slowdown or hardware power brake occurred. Swift covered the three common limits. The sweep used standard IDs only. The 512K Qwen retrieval runs were not repeated. The router's unload timeout now matches the 3090 at 10 s. Explicit unload took 0.51–0.98 s across the three models. The one-hour idle timer was unchanged and was not waited out.

**Retrieval caveat.** Each prefill used a different leading letter to avoid prefix reuse. Seven of 45 responses omitted the target identifier (Glimmer 3/18, Qwen4 2/18, Swift 2/9). At 450 W we replayed every miss and all nine 350 W prompts verbatim. All three Glimmer misses and one Swift miss persisted. Both Qwen4 misses and the other Swift miss cleared. For the nine matched inputs, the identifier appeared in 6/9 responses at 350 W and 7/9 on replay at 450 W. The small sample and variable seppia replies do not establish a power effect or quality parity. Different answer lengths also affect elapsed time and total energy slightly.

**Reproduction and rollback.** Ignored evidence is in `logs/2026-12-30-power/` with the original files in `baseline/`. Scripts are under `testing/` (`cache69.py`, `power4090.py`, `energy4090.py`, `native4090.py` and `replay4090.py`). To revert, exit the tray, remove only the 4090's `power_limit_watts`, set `GLIMMER_POOL_GB=5`, `GLIMMER_HOST_GB=4` and `unloadTimeout: 20`, then relaunch. If interrupted, check `nvidia-smi -i 0 --query-gpu=power.limit --format=csv` after closing the launcher. For this card's original 450 W setting, run `nvidia-smi -i 0 -pl 450` as administrator if needed.

## Default reasoning measurements (2026-12-30)

Each standard model ran three rounds through the Windows launcher at 350 W with its default reasoning settings. Each cell shows median tokens/s (min–max). Decode measures all generated tokens, including reasoning.

| Model | Fresh prefill | Code decode | Prose decode | Visible answers on decode tasks |
| --- | ---: | ---: | ---: | ---: |
| Glimmer 1.5 | 5,901 (5,884–5,913) | 267.3 (263.8–267.9) | 185.8 (184.4–186.9) | 6/6 partial |
| Qwen4 | 15,222 (15,194–15,245) | 486.5 (485.0–490.3) | 361.1 (360.4–362.4) | 0/6 |
| Swift Qwen4 | 15,123 (13,926–15,239) | 615.2 (606.8–618.9) | 353.2 (352.9–353.8) | 0/6 |

**Interpretation.** All 18 decode requests reached the 2,048-token limit. QEngine reported 1,527 reasoning tokens in each. Both seppia models spent all 2,048 on reasoning in every trial. Their rates measure reasoning throughput on these prompts. No complete code or prose answer was scored. QEngine times all 2,048 tokens. The seppia rate matches 2,047 intervals after the first token divided by reported generation time.

- Each round started with a fresh process and discarded arithmetic warmup. Temperature 0, top_p 1, seed 42, no reasoning overrides. Glimmer's template defaults to xhigh. Both seppia models reported reasoning tokens but the responses did not name the effort level. Full decode message hashes matched across rounds for each model and task.
- All nine retrieval answers were ZINC. The three prompt hashes matched across models and rounds. Glimmer processed 131,091 fresh tokens after 149 cached template tokens. Both seppia models processed 131,111 with no reuse. Swift's third prefill fell to 13,926 tok/s and is included.
- Measured requests held the configured cap. Peak sampled temperature was 63.7 °C with no thermal or power-brake events. Minimum free VRAM was 521 MiB during measured requests. Available RAM fell to 2,889 MiB during the run. All six seppia loads reduced automatic host KV parking to fit memory. The launcher restored 450 W on every unload and exit.
- Local evidence and machine inventory are in `logs/2026-12-30-standard-default/`. Use `testing/standard-default.py` and `testing/score-default.py` for the request and scoring logic. The interrupted run with an explicit reasoning override was excluded. No changes to the runtime profile, capacity retest, variant tests or cross-PC ranking.

## Model IDs as labels (2027-01-01)

Use model IDs as labels for all presets. In a temporary config, llama-swap 286 applied one Glimmer display name to both variants. We removed the Qwen4 and Swift display names for consistency. The router validated the YAML and an isolated `/v1/models` check returned all six existing IDs without custom names. We skipped model loads and inference benchmarks because only labels changed.

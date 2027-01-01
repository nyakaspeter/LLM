# Single RTX 3090 24 GB inference on Windows

This profile runs one backend at a time through llama-swap 286, using the [active presets](llama-swap.yaml). It was optimized for PCs with **32 GB of system RAM**.

## Current setup

| Model ID | Runtime | Weights | KV cache | Context | Uncensored add-on |
| --- | --- | --- | --- | ---: | --- |
| `muse-glimmer-1.5-30b` | QEngine 2.7.2 | INT4 | 4-bit | 1,048,576 | Refusal-direction vector |
| `qwen4-35b-a3b` | seppia 0.7.0 | UD-IQ4_XS | seal4 | 524,288 | Heretic v3 LoRA |
| `swift-qwen4-35b-a3b` | seppia 0.7.0 | IQ4_XS | seal4 | 524,288 | Swift Heretic LoRA |

Context includes input, images, reasoning and output.

- **Uncensored variants.** Append `-uncensored` to a model ID. The two variants share files on disk. The Glimmer variants also share one running process, so switching between them does not reload anything. Switching variants of Qwen4 or Swift restarts the backend, which takes about 13 seconds.
- **Power.** The launcher applies a 300 W limit while a backend is loaded and restores the previous limit afterwards. See the [300 W and 315 W comparison](#power-limit-300-w-against-315-w-2026-12-31).
- **API.** Use Chat Completions at `http://127.0.0.1:8080/v1` for all six IDs. See [input formats](#input-formats-and-dependencies-2026-12-24) for protocol and media support. The web interface is at `http://127.0.0.1:8080/ui/`.

The dated test notes below run from oldest to newest and include earlier builds. The YAML and the table above describe the current selection. The retired NInfer experiments are [archived at the end](#retired-ninfer-experiments).

## Reproduce the installation

Follow the [Windows setup](../../README.md#set-up-another-pc) and check the [runtime dependencies](#runtime-dependencies). Use the [model catalog](../../models/models.json) for exact revisions and files.

- **Glimmer.** Keep both `meta-models/Muse-Glimmer-1.5-30B-INT4` and its sibling `Muse-Glimmer-1.5-30B-INT4-assistant`. QEngine includes Python. The process always loads the alesha-pro GGUF vector described by [glimmer-uncensored.json](glimmer-uncensored.json); `setParamsByID` in the YAML applies it only to the `-uncensored` ID.
- **Qwen4 and Swift.** Download both shards and the matching `mmproj-BF16.gguf` for each model. Use unsloth UD-IQ4_XS for Qwen4 and ukisai IQ4_XS for Swift. Both use the RadixArk DFlash 2 drafter. From the two OS-Software repositories download only the `lora/` files referenced in the YAML.
- **File locations.** Model files live in `models/<owner>/<repository>/` under their original filenames. Revisions and hashes remain in `models/models.json`. This profile's limit (300 W since 2026-12-31, 315 W before) in `profiles/profiles.json` is tracked in Git and, since 2026-12-23, applies to any GPU named `NVIDIA GeForce RTX 3090` instead of one GPU UUID. Historical log/backup paths retain their original layout; update model paths before restoring an older YAML backup.

### Runtime dependencies

| Runtime | Windows requirements | Additional dependencies |
| --- | --- | --- |
| QEngine 2.7.2 | NVIDIA driver with CUDA 13.1 or newer, Visual C++ x64 Redistributable | Python is bundled. AV1 video needs FFmpeg |
| seppia 0.7.0 | NVIDIA driver with CUDA 13, Visual C++ x64 Redistributable | None |

The [shared requirements](../../README.md#runtime-dependencies) also apply.

## Qwen4 35B-A3B on seppia (2026-12-12)

**Why.** Qwen4-35B-A3B (Qwen, 2026-12-03, Apache 2.0) is a 35B/3B-active MoE with a native 1M context, vision and a separate 20B-parameter n-gram ("engram"/PLE) table. Qwen's chart reports large agentic/coding gains over Qwen3.8-27B (for example DeepSWE 61.8 vs 42.2, Terminal Bench 4.1 21.2 vs 5.6; GPQA is the only loss). Those are vendor numbers.

**Runtime survey (Windows, 3090, 32 GB RAM, vision required).**
- ashalliants/ninfer-3090 v0.25.0: its 3090 Qwen4 builds are text only, `run.bat` refuses Qwen4 on Windows, and a Windows 3090/32 GB report (issue #764) fails to pin memory with vision. Rejected.
- iamwavecut/ninfer-all: same-day release broke Qwen4 on 24 GB (issue #761), no Windows test host. Rejected.
- spk-c/ninfer-all-rtx4090: SM89 target. Strata: Windows prompt cache never hits (#9499). llamAmpere/llama.cpp: viable fallback, slower (llama.cpp ~110-158 tok/s on a 3090).
- **seppia (sfumato-ai/seppia), selected.** Reads the stock unsloth GGUF shards plus `mmproj`, serves OpenAI/Anthropic APIs, DFlash2/MTP drafters, sm86 kernels. License BUSL-1.1 (free for personal use and under $1M revenue).
- The v0.6.4 release fails on this machine (`tier::HostRam: failed to allocate ... within RAM budget`). Main has the Windows pin-budget fixes (#148/#150/#151) and the tool-call boolean fix (#124). First built from `main` at `481aaae` (now replaced by `b0491ed`, see below) with `cmake --preset sm86`, CUDA Toolkit 13.5 (installed via winget) and VS Build Tools 2026 (MSVC 14.52). The source checkout was deleted after the build; the commit is pinned in `runtimes/runtimes.json`. `cublasLt64_13.dll` and `cudart64_13.dll` are copied next to the executable. The version string still says v0.6.4.

**Weights.**
- Stock: `unsloth/Qwen4-35B-A3B-GGUF` UD-IQ4_XS (shard 1 20.5 GB, shard 2 n-gram table IQ4_NL 11.5 GB) plus `mmproj-BF16.gguf`. Unsloth reports mean KLD 0.053, RULER 1.0 to 128K, and recommends it for 24 GB. All experts stay on the GPU. The 2026-12-07 MTP update is in the file.
- Uncensored: `OS-Software/Qwen4-35B-A3B-Uncensored-Heretic-v3-GGUF` UD-IQ4_XS. (Full files replaced by a LoRA on 2026-12-25, see "Uncensored Qwen4 and Swift as add-ons".) Heretic edits only attention/linear-attention outputs (layers 18-39) and shared-expert down projections (27-39); routed experts, MTP and n-gram table are untouched. Author reports 2/208 refusals and first-token KL ~0.05. Its shard 2 and mmproj are byte-identical to unsloth's and are NTFS hard links to them (no extra disk).
- Drafter: `RadixArk/Qwen4-35B-A3B-Dflash2` (790 MB), used by both presets.
- Considered: unsloth UD-Q4_K_XL (better KLD but does not fit), ISTA GSQ-RCO IQ3 (more headroom, worse independent KLD), SC117 abliterated (more refusals), Swift Qwen4 (UkisAI finetune, claims about half the thinking tokens and +7 pp Terminal-Bench/LCB; uncensored Swift Heretic published 2026-12-12). Swift was added on 2026-12-13 (see below).

**Settings (both presets, revised the same day; see "KV format, context and drafter tuning" below).** `--quant kv=seal4 --ctx 524288 --drafter dflash2 --embed-host --vision <mmproj>`. The first version used `kv=int8 --ctx 262144`; the table below was measured with it. seppia reads the GGUF's sampling defaults (temperature 1.0, top-p 0.95, top-k 20). At load the n-gram table is pinned in RAM (10.73 GiB, 0 VRAM) and automatic host KV parking shrinks itself to 3.4 GiB because Windows pins less than half the RAM; this is expected. The startup banner reports `dense=int8 ... kv fp8`. The profile's 315 W power limit applies as before (the tray detects `seppia.exe` from the YAML).

**Measured (2026-12-12, 315 W not applied in the direct tests; desktop holding ~1 GiB):**

| Check | Stock | Heretic v3 |
| --- | --- | --- |
| Smoke suite (reasoning, tool call, typed boolean/integer args, tool round trip, streamed tool call, 800x420 image, 1080p code screenshot) | 8/8 | 8/8 |
| Load to ready | ~16-19 s | ~16 s |
| Greedy code, thinking off, 1200 tokens | 605-665 tok/s | ~647-660 tok/s |
| Sampled, thinking on (default high), 6000 tokens | 256-281 tok/s | not run |
| 242,697-token cold prefill | 37.5 s (6,546 tok/s) | 37.8 s (6,484 tok/s) |
| Retrieval of 3 markers at 5/50/95% depth | pass | pass |
| 3,000-token decode after 242.7K prompt | 336 tok/s | 347 tok/s |
| Mild over-refusal screen (8 prompts x thinking off/high) | 2/16 refused | 0/16 |

VRAM: 21.2 GiB after load, 23.5 GiB after a 243K request (KV grows on demand), leaving about 1 GiB with the desktop's normal load. If a foreground app holds more VRAM, lower `--ctx`. The previous NInfer Qwen3.8 setup took 314 s for a similar 250K prefill and decoded at about 110-125 tok/s.

**Notes.** Prefix reuse works across turns (tool round trip reused its earlier prompt), but a new question appended inside the same long user message re-prefilled (cache_n 0), so agent clients that append messages benefit while one-message rewrites do not. Default thinking at `reasoning_effort` high can run long; clients should set `max_tokens` generously or pass `reasoning_effort: low/off`. Router verification on a separate llama-swap instance (port 8180, this YAML): both presets 8/8, swap between them ~28 s including load, unload returned VRAM to 969 MiB with no seppia process left.

**KV format, context and drafter tuning (2026-12-12).** Stock model unless stated.

*KV quality.* `seppia ppl --prefill-tail` on real C++ (MSVC STL headers, `testing/qwen4/corpus-*.json`): prefill the document, then score its last 2,048 or 8,192 tokens, so the score depends on KV read back from deep context. In this build several names are aliases with identical results: `int8`=`fp8`=`k8v4` (the banner prints `kv fp8`), `int4`=`fp4`=`tq4`=`seal4`, `tq3`=`seal3`.

| KV | 120K depth, NLL (vs bf16) | 240K, vs int8 | 480K, vs seal4 | KV MiB at 131K |
| --- | --- | --- | --- | --- |
| bf16 | 0.1750 | — | — | 2,600 |
| int8 | 0.1734 (-0.9%) | 0.29998 | does not fit | 1,320 |
| seal4 | 0.1726 (-1.4%) | +0.2% | 0.11143 | 745 |
| seal42 | 0.1775 (+1.4%) | — | — | 585 |
| seal3 | 0.1777 (+1.6%) | +0.4% | +1.1% | 585 |
| seal2 | 0.1862 (+6.4%) | +1.7% | +1.9% | 425 |

8-bit and 4-bit are within noise of bf16 (one document each, so differences under ~1% are noise); 3-bit and especially 2-bit lose more as depth grows.

*Context limits (vision + DFlash2 loaded, desktop holding ~1 GiB, peak sampled every 2 s).*
- `int8` 262,144: 242,697-token prompt, peak ~23.5 GiB, prefill 6,546 tok/s, decode 336 tok/s.
- `seal4` 524,288: 515,176-token prompt, retrieval pass, prefill 106 s (4,887 tok/s), decode 318 tok/s at depth, peak 23,872 MiB. At 243K it prefills 5,580-5,665 tok/s (about 14% slower than int8) and decodes 342 tok/s (same).
- `seal2` 1,048,576: 1,027,811-token prompt, retrieval pass, prefill 252 s (4,088 tok/s), decode 292 tok/s at depth, but peak 24,225 of 24,576 MiB, which leaves no margin, plus the worst quality. Not used.

Selected `seal4` at 524,288: twice the context at practically int8 quality, with the same VRAM margin as int8 at 262K. Rollback: `--quant kv=int8 --ctx 262144`. If a foreground GPU app causes failures on very long prompts, lower `--ctx` (for example 393216).

*Drafters (seal4 512K server, median tok/s of 3 runs; greedy code thinking off, others sampled at the model defaults).*

| Workload | DFlash2 | MTP | Hybrid (DFlash2+suffix) | None |
| --- | --- | --- | --- | --- |
| Code, greedy | **610** | 446 | 581 | 205 |
| Code task, thinking | **289** | 264 | 282 | 184 |
| Full-file rewrite (copy-heavy) | 400 | **609** | 367 | 186 |
| Prose | 206 | 200 | 206 | 183 |
| Chat, thinking | 262 | 244 | **267** | 185 |

DFlash2 stays: best or tied on everything except copying a file back, where MTP's acceptance is much higher (but variable: 336-686). Hybrid adds nothing without a suffix corpus. VRAM after load: no drafter 20.4 GiB, MTP 21.1, DFlash2 about 21.1.

Router verification of the revised presets (separate llama-swap on port 8180): Heretic 8/8 plus 515K retrieval and 3,000-token decode, stock 8/8; unload returned VRAM to 721 MiB.

Harnesses: `testing/qwen4/` (`smoke.mjs`, `long.mjs`, `refusal.mjs`, `sampled.mjs`, `drafters.mjs`, `codeeval.mjs`; Node, since this PC has no Python). Results in `testing/qwen4/results/`.

**Rollback.** There is no installed fallback model any more; restore the old NInfer setup from git history and re-download its artifacts if needed. To rebuild seppia: clone https://github.com/sfumato-ai/seppia into a temporary folder, `git checkout <commit>`, run `cmake --preset sm86` and `cmake --build --preset sm86` (see `testing/qwen4/build-seppia.bat`, whose `cd` line needs the clone path) from a VS x64 developer shell with CUDA 13.5 on PATH, then copy `build/sm86/seppia.exe` and the two CUDA DLLs into a new `runtimes/seppia-<commit>-windows-sm86-cu135/bin/`.

## Swift Qwen4 and seppia b0491ed (2026-12-13)

**Runtime update.** Rebuilt seppia from `main` at `b0491ed` (18 commits after `481aaae`, no new release; includes Qwen4 PDL/fusion work, the 3090 pruned-lm_head DFlash2 fix #152 and the 512K async KV parking stall fix #153). Same build steps and DLLs; the `481aaae` folder was deleted. Stock model on the new build: smoke 8/8; greedy code 623 tok/s (was 610); 515,176-token retrieval pass, prefill 4,902 tok/s, decode 363-369 tok/s at depth (was 318); peak 23,677 MiB.

**Swift weights (one preset each, settings identical to the Qwen4 presets: seal4, 524,288, DFlash2, vision).**
- `ukisai/Swift-Qwen4-35B-A3B-GGUF` IQ4_XS (unsloth recipe, 20.5 GB) plus its `mmproj-BF16.gguf`. IQ4_XS keeps the full 512K context with everything on the GPU; IQ4_NL (+1 GB) or Q4_K (+2-4 GB) would cost context or spill experts.
- `OS-Software/Swift-Qwen4-35B-A3B-Uncensored-Heretic-GGUF` UD-IQ4_XS (only IQ4_XS-or-larger builds exist). (Full files replaced by a LoRA on 2026-12-25, see "Uncensored Qwen4 and Swift as add-ons".) Author reports 3/208 refusals.
- Both use the same n-gram table (IQ4_NL) as the Qwen4 builds; shard 2 and the Heretic mmproj are NTFS hard links to the unsloth files. The DFlash2 drafter trained on base Qwen4 works unchanged (same speeds).

**Measured (seppia b0491ed, seal4 524,288, DFlash2).**

| Check | Qwen4 | Qwen4 Uncensored | Swift | Swift Uncensored |
| --- | --- | --- | --- | --- |
| Smoke suite | 8/8 | 8/8 | 8/8 | 8/8 |
| Mild over-refusal screen | 2/16 | 0/16 | — | 0/16 |
| Coding eval, xhigh, 10 tasks x 5 | 44/50 | 46/50 | 49/50 | 49/50 |
| Thinking tokens, total | 155K | ~86K | 80K | 78K |
| Thinking, sum of per-task medians | 35.1K | 21.8K | 16.1K | 12.9K |
| Wall time | 479 s | ~280 s | 249 s | 234 s |
| 515K retrieval / decode at depth | pass / 363-369 | pass (481aaae) | pass / 346-398 | not run |
| Decode speed (code greedy / thinking) | 623 / 270 | — | 626 / 318 | — |

The coding eval (`testing/qwen4/codeeval.mjs`) asks for ten JavaScript functions (interval merge, duration parser, topological sort, Roman numerals, spiral, bracket balance, LCS, LRU cache, word wrap, expression evaluator) and runs hidden tests in Node. At `high` effort (2 rounds): Qwen4 18/20, Qwen4 Uncensored 20/20, Swift 19/20. Totals are dominated by LCS, whose thinking varies 5-32K per run (one Qwen4 run hit the 32K cap; one Qwen4 Uncensored answer exhausted Node's memory and was counted as a fail, so its totals are approximate). Per-task medians show the stable picture: Heretic uncensoring itself cuts Qwen4's thinking by ~38%, Swift by ~54%, and Swift Uncensored by ~63%. Decode speed per token is unchanged; Swift finishes sooner because it thinks less. Small test, but it agrees with UkisAI's claims. Swift is trained and benchmarked for `xhigh` reasoning effort.

## seppia release comparison (2026-12-23)

Question: do the official releases beat the self-built `b0491ed` (0.6.4 + 61 commits, 50 commits before 0.7.0)? Tested the official `seppia-windows-x86_64-cu134.zip` of v0.7.0 (sha256 `97a28fb2...68d1`) and v0.8.3 (`14821e1e...6f4f`); 0.8.0-0.8.2 were skipped as superseded. Same preset flags as production (stock Qwen4 IQ4_XS, seal4, 524,288, DFlash2, vision), driver 621.40, 350 W limit (the profile's 315 W was not active), desktop holding 0.75-1.1 GiB. `b0491ed` was re-measured the same day.

Pooled decode tok/s, 8 runs per cell in two rounds (0.8.3 default: 4 runs):

| Workload | b0491ed | 0.7.0 | 0.8.3 default | 0.8.3 adjusted |
| --- | --- | --- | --- | --- |
| Code, greedy | **620** | 577 | 510 | 541 |
| Code, thinking | 283 | **304** | 248 | 275 |
| Prose | 241 | **249** | 211 | 216 |
| Chat, thinking | 278 | **290** | 251 | 252 |
| File rewrite (very variable) | 622 | 814 | 460 | 410 |

| Long context | b0491ed | 0.7.0 | 0.8.3 adjusted |
| --- | --- | --- | --- |
| 320K cold prefill | 60 s | 48 s | 46 s |
| 2,000-token decode at 320K | 377 | 351 | 308 |
| 514K cold prefill (two different prompts) | 105 s | 83-87 s | not run |
| 2,000-token decode at 514K | 428-431 | 360-395 | not run |
| Return to an earlier 322K chat | 0.8 s | 0.8 s | 46 s (1.0 s with default flags, on Swift) |
| Peak VRAM at 514K | 23,808 MiB | 24,207 MiB | not run |

All retrieval checks passed. Smoke 8/8 on all three (0.7.0 also 8/8 on Swift; 0.8.3 only with default flags). Swift coding eval, xhigh, 3 rounds: `b0491ed` 29/30, 0.7.0 28/30. Agent sessions on Swift (7 per build, 308 turns, two interleaved chats up to ~118K tokens): no crash or malformed tool call on either; the turns without a call were the model stopping to ask how to continue.

- **0.7.0** is the best official release for this PC: prefill about 20-25% faster, sampled output 3-7% faster, but greedy code 7% slower, decode at depth 7-13% slower, and only about 370 MiB VRAM free at full 512K. If that ever fails, lower `--ctx` to about 458752 to regain the `b0491ed` margin (estimated from KV size, not tested).
- **0.8.3** is slower on every decode workload: same draft acceptance, but 11-16% more time per step. By default its elastic MoE pins 6.5 GiB of experts, which pushes the n-gram table out of pinned RAM. `--max-batch 1 --moe-host-budget 2500M --vram-reserve 512M` ("adjusted") restores the pinned table but leaves no RAM for host KV parking, so switching chats re-reads the whole prompt; the 46 s above is caused by these flags, not by 0.8.3 itself. It adds batching, Glimmer 1.5 and NemoChonk support.
- Known risk: seppia #346 (sm_86 `cudaErrorIllegalAddress` in long agent sessions) was reported on 0.7.0 and fixed only in 0.8.x. `b0491ed` predates the fixes too. Not reproduced here.

### Selected: 0.7.0 at 524,288 (2026-12-23)

The user chose 0.7.0 and kept the full 512K context (no other GPU-heavy apps run beside it). Only the executable path changed in the presets. Verified through llama-swap v260 with the profile YAML on port 8180, 350 W, desktop holding about 0.8 GiB: smoke 8/8 on all four presets; on Swift, two 513.6K-token prompts passed retrieval (prefill 83 s, decode 322-356 tok/s at depth, peak 24,195 of 24,576 MiB), follow-ups reused the cache (0.1 s), the switch to another model afterwards took 12.6 s, and unload returned VRAM to the idle level with no seppia process left. The `b0491ed` build was deleted afterwards at the user's request. Rollback: rebuild commit `b0491ed91161c22f0ca86739393e6a48733aec54` (`cmake --preset sm86`, CUDA 13.5, MSVC 14.52) and point the four `cmd` lines at it.

### Parallel requests

Swift IQ4_XS, 0.8.3 with default flags (`--max-batch auto` gave 3 slots). `b0491ed` and 0.7.0 queue requests and serve one at a time. One controlled run per cell (`multi2.mjs`).

| Workload | b0491ed | 0.7.0 | 0.8.3 default |
| --- | --- | --- | --- |
| 4 code replies at once, 800 tokens each, total tok/s | 486 | 524 | **688** |
| 4 prose replies at once, 800 tokens each, total tok/s | 238 | 258 | **315** |
| 4 tool-calling agents at once, 8 turns each to ~33K tokens | 49.8 s | **46.8 s** | 66.1 s |
| The same agents one after another | 45.2 s | **36.5 s** | 50.6 s |
| Short question sent 1.5 s into a 2,500-token reply, first token | 8.8-9.3 s | 8.3-8.6 s | **0.05 s** |

Batching raises total output by 20-40% for plain replies and removes the queue wait, but does not help tool-calling agents here: with 4 agents 0.8.3 evicted parked chats and re-read more prompt (174K tokens against 128K), and its log shows its fastest decode path off for tool-constrained turns. Agent wall times include sampled reply lengths (5.5-8.6K tokens in total). An earlier agent run with less equal work (`multi.mjs`) also had 0.8.3 slowest with 4 agents (53.9 s against 49.4 s for `b0491ed`). `--max-batch 4 --moe-host-budget 2500M --vram-reserve 512M` was worse (83.5 s in that run) because it disables host KV parking. Worth repeating after the RAM upgrade.

Harness and raw results: `testing/qwen4/runtime-compare/`.

## Muse Glimmer 1.5 30B (2026-12-23)

This section describes the first setup on glimmer-turbo-win. QEngine replaced it on 2026-12-24, see "Runtime candidates"; the effort, quality and long-context findings about the model still help.

Goal: best quant, runtime and settings on this PC with vision and at least 512K context; is 1M possible? Qwen4/Swift were not re-tested. Driver 621.40, 350 W limit (the profile's 315 W was not active), desktop holding about 0.8 GiB. All numbers are from this PC unless marked as published.

**Model.** Dense 30B, 52 layers (39 with a 2,048-token sliding window, 13 global), native 1M context, vision, Meta's own DFlash-2 drafter. Sampling per Meta: temperature 1.0, top_p 0.95, top_k 64. Reasoning effort `low`/`medium`/`high`/`xhigh`; the template defaults to `xhigh`.

**Runtime survey (Windows, 24 GB, vision, at least 512K).** Tested: glimmer-turbo-win 0.6.0 (patched llama.cpp, built locally) and seppia 0.8.3. seppia 0.7.0 cannot load the model. Not tested: Strata, ExLlamaV3 + TabbyAPI, OrtariaCore/Glimmer-3090, YURI (Linux), Basalt (Blackwell only). The glimmer-turbo-win patches were read before building: no network, process-launch or registry code. Commits after 0.6.0 only add Linux scripts.

### Engine and quant comparison

512K context, vision loaded, DFlash-2, reasoning low or off per case, 2 runs per case. Pooled decode tok/s:

| Workload | gtw, Meta Q4_K, KV q4_1 | gtw, Meta Q4_K, KV q8_0 | gtw, Unsloth UD-IQ4_XS, KV q4_1 | seppia 0.8.3, Meta Q4_K, KV seal4 | seppia 0.8.3, KV int8 |
| --- | --- | --- | --- | --- | --- |
| Code | **384** | 367 | 263 | 134 | 124 |
| Code, thinking | 154 | **163** | 108 | 56 | 58 |
| File edit | **203** | 188 | 145 | 155 | 84 |
| Prose | **110** | 106 | 75 | 42 | 42 |
| Chat, thinking | 119 | **125** | 84 | 46 | 44 |
| Time per decode step | 24.8 ms | 24.7 ms | 35.0 ms | about 42 ms | about 40 ms |
| Tool-calling agent, 14 turns to 29K tokens | 23.1 s | **21.9 s** | 33.9 s | 225 s | 225 s |
| Full-HD screenshot, time to first token | **4.0 s** | 40 s (CPU) | 5.3 s | 4.3 s | 4.3 s |
| Lowest free VRAM in these tests | 1,292 MiB | 475 MiB | 526 MiB | 3,505 MiB | 3,503 MiB |

- **KV q4_1 beats q8_0 here**: same speed, and q8_0 leaves too little VRAM for the image encoder, which then runs on the CPU (40 s per screenshot).
- **seppia 0.8.3** needs `--vision dynamic --embed-host on --max-batch 1` to fit 512K, writes at about 40% of the speed and re-read the whole prompt on every agent turn. With batching left on it still re-read 71K tokens over 8 turns (78.5 s).
- The Unsloth file cannot use the engine's fast 4-bit kernels, hence 35 ms instead of 25 ms per step.

### Quant quality: Meta Q4_K or Unsloth UD-IQ4_XS

Both on gtw at effort `low`, same problems and seeds. `exact.mjs` generates problems with one computed answer; the second set covers only the two types on which the files differed.

| Test | Meta INT4 Q4_K | Unsloth UD-IQ4_XS |
| --- | --- | --- |
| Exact answers, 5 types | 92/100 | 96/100 |
| Exact answers, string and list steps | 166/200 | 175/200 |
| Coding eval, 3 rounds | 30/30 | 29/30 |
| Published top-1 agreement with BF16 / KLD (Unsloth) | 91.2% / 0.067 | 94.9% / 0.031 |

Paired over the 300 exact problems: 18 solved only by Meta's file, 31 only by Unsloth's, p = 0.085 (two-sided sign test). So Unsloth's file is probably slightly more accurate on fiddly character and list work, but this does not prove it, and it writes about 30% slower. It was deleted after the comparison at the user's request (`unsloth/Muse-Glimmer-1.5-30B-GGUF`, sha256 `99ffe674d68fe1fa100f27b635cf7f75387f08a1660accad96a27609b89f412b`).

### Long context

One chat grown step by step, with a hidden code to find at every step, then 500 tokens of free writing. Meta Q4_K, KV q4_1.

| Prompt tokens | Code found | Added read time | Writing tok/s |
| --- | --- | --- | --- |
| 31,595 | yes | 15 s | 170 |
| 125,613 | yes | 63 s | 156 |
| 253,429 | yes | 129 s | 127 |
| 506,627 | yes | 402 s | 97 |

512K settings: about 10 minutes to read a full prompt from scratch, follow-ups start in 0.2-0.3 s, lowest free VRAM 662 MiB, and a full-HD image afterwards still took 4.6 s on the GPU.

### Is 1M possible?

Yes. With `-c 1048576 -ub 512`, `SPEC_TREE_N=16`:

| Prompt tokens | Code found | Added read time | Writing tok/s |
| --- | --- | --- | --- |
| 125,116 | yes | 80 s | 161 |
| 508,062 | yes | 493 s | 90 |
| 1,027,654 | yes | 1,262 s | 67 |

About 31 minutes to read a full 1M prompt from scratch. Lowest free VRAM 549 MiB; a full-HD image after the 1M prompt took 12 s.

- `-ub 2048` at 1M leaves too little VRAM for images (35-47 s on the CPU). `-ub 512` fixes this; reading a 32K prompt then drops from about 2,100 to 1,730 tok/s. Lowering `-ub` to 1024 or 768, disabling HiDraft or the W8A8 prefill buffers, or 768K context did not fix it on their own; 1024 with `--image-max-tokens 3072` or with 896K context did.
- A 1M chat needs 4,761 MiB in the host cache, more than `--cache-ram 4096`, so it is not parked when another chat starts.
- Eight slots (`-np 8 -kvu`) gave nothing: 4 agents took 57.9 s against 59.0 s with one slot, and images fell back to the CPU.

### Reasoning effort

Meta Q4_K, the same 40 string and list problems at every level:

| Effort | Solved | Average tokens per answer |
| --- | --- | --- |
| low | 33/40 | 407 |
| medium | 40/40 | 918 |
| high | 40/40 | 1,838 |
| xhigh | 40/40 | 1,914 |

Unsloth's file at `low` solved 35/40 of them. More thinking on Meta's file therefore gains more than the other quant does. These problems are too easy to show whether `xhigh` helps on hard work, so the preset keeps Meta's default (`xhigh`) and clients can send `reasoning_effort`.

### Selected: Meta INT4 Q4_K on glimmer-turbo-win 0.6.0, 524,288 context

Preset `muse-glimmer-1.5-30b`. One slot, KV q4_1 (sliding-window part q8_0), `-ub 2048`, `--mmproj-vram-swap` (image encoder shares VRAM with the model), draft tree 32, 4 GiB host cache. The `env` list is the engine's own `start.ps1` default set; without it the fast kernels are partly off. `GLIMMER_Q8_ATTN=1` is slightly approximate (published KLD change at most 0.00032).

**1M alternative.** Same preset with `-c 1048576`, `-ub 512`, `--cache-ram 6144` and `SPEC_TREE_N=16`. Smoke 8/8, four image checks passed (4.2 s for a full-HD screenshot), 153 tok/s over all cases against 152 at 512K, agent session 26.5 s against 23.1 s. Costs: slower reading of short and medium prompts (about 1,730 against 2,100 tok/s at 32K) and less spare VRAM. Parking and restoring a full 1M chat with the larger cache was not tested.

**Checked through llama-swap v260** with the profile YAML on port 8180: first answer after 20 s including the load, smoke 8/8 (tools, vision, thinking), two chats of 87K and 22K tokens taking turns (0.1-0.2 s to return to a parked chat), all four effort levels reach the template, switching to Qwen4 took 17.6 s and back 24.0 s, and unload returned VRAM to 767 MiB with no model process left.

**Limits.** Engine 0.6.0 was published on 2026-12-22 by a single author, so expect fast changes. It reserves about 30 GB of Windows commit (9 GB really in RAM); the system-managed page file grew to about 11 GB during the tests. The 315 W profile limit was not tested with this model. Rollback: delete the preset and its group entry.

Harness and raw results: `testing/glimmer/`.

## Runtime candidates (2026-12-24)

Every newer runtime found for the two model families, tested on this PC at the 350 W limit. Harness: `testing/glimmer/`, `testing/qwen4/runtime-compare/`, `testing/deps/`, `testing/qengine/`.

**Result.** QEngine 2.7.0 is clearly better than glimmer-turbo-win 0.6.0 for Muse Glimmer 1.5 and replaced it on 2026-12-24, together with the move from llama-swap 260 to 286. seppia 0.7.0 stays for Qwen4.

### Muse Glimmer 1.5

| | glimmer-turbo-win 0.6.0 (previous) | Glimmer Forge 0.1.1 | QEngine 2.7.0 |
| --- | ---: | ---: | ---: |
| Code / code with thinking, tok/s | 411 / 175 | 419 / 182 | **451 / 215** |
| Prose / chat with thinking, tok/s | 124 / 135 | 109 / 124 | **142 / 158** |
| One tool agent, 14 turns | 21.0 s | 22.7 s | **16.6 s** |
| Four tool agents, 8 turns each | 51.7 s | 50.2 s | **29.5 s** |
| Read a 60K-token chat | 27.7 s | 29.6 s | **18.4 s** |
| Four 60K-token chats continuing at once, two rounds, total tok/s | 135, 182 | 227, 238 | **403, 461** |
| Grow one chat to 499K tokens, total reading time | 533 s | 508 s | **291 s** |
| Write at 32K / 125K / 253K / 499K, tok/s | 191 / 177 / 142 / 106 | 164 / 118 / 99 / 65 | **191 / 162 / 180 / 158** |
| Exact-answer problems, effort low | 258/300 | 249/300 | 249/300 |
| Coding eval, effort xhigh | 10/10 | not run | 10/10 |
| RAM in use | 8.9 GB | 0.8 to 4.7 GB | 9 to 12 GB |
| WebP / MP4 video | through ffmpeg | WebP built in, video silently ignored | built in |

- Speed cases are 1 or 2 runs each at temperature 1, so differences of about 10% are noise. The edit case is left out because reply lengths differed too much.
- The accuracy gap is not significant: paired on the same problems, 36 solved only by glimmer-turbo-win and 27 only by QEngine, p = 0.31. Forge: 33 and 24, p = 0.29.
- All three found every hidden code in the depth test. In parallel chats no engine returned another chat's code; misses were refusals caused by the word "secret" in the prompt.
- **Forge, not selected.** Built from source after reading it. About as fast as glimmer-turbo-win, slower at depth. It drops an image link or video it cannot load without an error, so the model invents an answer; it also ignores a forced `tool_choice`, checks only bracket balance in JSON mode, and cuts replies at 8,192 tokens when the client sends no limit.
- **QEngine limits.** No Responses API (`/v1/responses` returns 404; glimmer-turbo-win had it), no AVIF, no audio. The author had not run Glimmer on Windows before release. Thinking cannot be turned off: `none` is served as `low`.

### QEngine preset

- Files: `runtimes/qengine-2.7.0-win-x64` (the release zip, sha256 `911bdcc7daee2559cf2f098216cdec4cdcce51d72d1125fd2e9270e5844f20f0`; it includes Python, so nothing is installed), `models/meta-models/Muse-Glimmer-1.5-30B-INT4` (revision `a40eef96`) and `-INT4-assistant` (revision `1966a87a`), 17 GB together. These are the same Meta INT4 weights and DFlash-2 drafter as in the GGUF files used before, in the safetensors format QEngine reads; the vision encoder is inside the main files.
- `--max-ctx 1048576` and `GLIMMER_POOL_GB=7`, raised from 524288 and 5 later the same day; see "Glimmer at 1M context". By default the engine takes 7.7 GB, leaves only about 0.4 GB of VRAM free and had to give memory back at the start.
- `GLIMMER_HOST_GB=9` limits the RAM for idle chats (6 before the 1M change). `concurrencyLimit: 32` is needed because llama-swap refuses more than 10 requests at once by default.
- `--log-file 0` and an empty `QE_DIAG_LOG` stop QEngine's own log files, which contain snippets of chat text. The same diagnostics can still appear in the local llama-swap log.
- Thinking level `off` (the literal word) gets HTTP 400; use `none`. The Qwen4 presets accept both. In DeepSeek Harness, set levels per model under Settings, Models, Model options, Reasoning levels: low, medium, high, xhigh for Glimmer; low, high, xhigh plus an Off row with API value `none` for the Qwen4 and Swift presets. Qwen4 has no `medium`: seppia builds the same prompt for it as for `high` (checked 2026-12-25 with `seppia warmup --dry-run --effort`), so the presets no longer list it; clients that still send it get `high`.
- Checked through llama-swap 260 and, after the switch, 286 on port 8080: images in user messages and tool results, video, tools, JSON schema, every thinking level, broken-off requests, an over-long prompt, damaged input, 20 requests at once, switching to Qwen4 and back, unloading. 8 agents at once were tested on the engine directly.
- The tray applies the 315 W limit to this preset too: it matches `python.exe` only among the programs the router started. The benchmarks above ran at 350 W.
- Removed with the switch: ffmpeg, `--video-ffmpeg-dir` and the local `mtmd.dll` patch.
- Deleted on 2026-12-24 at the user's request: glimmer-turbo-win 0.6.0 with its source, the Meta GGUF files, llama-swap 260, Glimmer Forge and the two rejected Qwen4 models. Going back means the preset and catalog entries from commit `e5eeeaf`, downloading the GGUF files again and rebuilding the engine.

### Glimmer at 1M context (2026-12-24)

QEngine reserves one pool of GPU memory for all chats; `--max-ctx` only limits how much of it one chat may use, so 1M costs no extra VRAM. This PC runs no other GPU-heavy program while it serves models, so the pool went from 5 to 7 GB: 1.61M tokens for all chats instead of 1.14M, with about 1 GB of VRAM left. Tested with the production preset through a second llama-swap 286, 350 W.

One growing chat, a hidden code added at every step and all codes asked for each time:

| Prompt tokens | Codes found | Added read time | Writing tok/s |
| --- | --- | --- | --- |
| 125,116 | 1/1 | 44 s | 174 |
| 380,712 | 2/2 | 150 s | 157 |
| 638,854 | 3/3 | 233 s | 132 |
| 894,752 | 4/4 | 312 s | 115 |
| 1,029,380 | 5/5 | 197 s | 103 |

- Reading 1.03M tokens from nothing takes 15.6 minutes (31 on glimmer-turbo-win). Follow-ups start in 0.1 s. After four images, four 60K chats and eight tool agents the 1M chat was still there: 5/5 codes, first token after 0.3 s.
- Beside the 1M chat: images 4/4 (1.6 s for a full-HD table), eight agents 80 turns without a malformed call. In four parallel 60K chats no reply contained another chat's code (24 replies; the 8 misses were refusals).
- Old and new settings in turn, eight agents, two runs each: 59.3 and 56.6 s against 57.6 and 58.3 s. Single chats: 193 tok/s for both.
- **Windows memory is the tight resource, not VRAM.** Windows counts the engine's VRAM as committed memory. The system-managed page file grew by itself, the commit limit from 36.8 to 47.9 GB, and the lowest free commit was 0.3 GB. Nothing failed, but this needs the page file to stay system-managed with free space on C:. Lowest free RAM 6.0 GB, while Qwen4 loaded after Glimmer.
- KV format: 13 global layers in 4 bits with a scale and an offset per 32 values (5 bits per value, 4.5 GB for a full 1M chat). That is the format Meta's model card gives for the INT4 model and the same size as q4_1 before. The last 2,048 tokens of the other 39 layers are INT8, where Meta's card says 16-bit.
- Live check after the restart (port 8080, 315 W active): 1,048,576 tokens per chat, 1,609,216-token pool, text and image correct, Qwen4 loaded in 17 s and Glimmer again in 28 s, unload gave the memory back and restored 350 W. 836 MiB of VRAM stayed free with the desktop using 0.8-0.9 GB. The 1M chat itself was not repeated at 315 W.
- A full 1M chat fills about two thirds of the pool; roughly 350-500K tokens of other chats fit beside it, the rest is parked in RAM.
- Rollback: `--max-ctx 524288`, `GLIMMER_POOL_GB=5`, `GLIMMER_HOST_GB=6` and both context values of the preset back to 524288.

Harness and results: `testing/glimmer/ctx1m/`.

### Qwen4 35B-A3B

| | seppia 0.7.0 (current) | llamAmpere 0.9.3 | QEngine 2.7.0 |
| --- | ---: | ---: | ---: |
| Model file | UD-IQ4_XS | ATX 4.6 bpw | KF4 DenseINT8 |
| Code / code with thinking, tok/s | **584 / 315** | 323 / 248 | 481 / 184 |
| Prose / chat with thinking, tok/s | **257 / 296** | 178 / 206 | 144 / 177 |
| Four tool agents, 8 turns each, total tok/s | **233** | 63 | 221 |
| Read a 320K-token prompt | 47.8 s | failed | **46.0 s** |
| Write 2,000 tokens at 320K, tok/s | **397** | failed | 190 |
| Return to an earlier 322K chat | **0.5 s** | failed | 45.5 s |
| Images | yes | yes | only after adding PyTorch |

- llamAmpere: the numbers are with its DFlash2 drafter; its built-in drafter was slower on code. With images on and 32 GB of RAM it stopped at about 197K tokens with `Context size has been exceeded`, although started with 500K. Its 4-bit n-gram table is byte-identical to a llamAmpere header plus the data of unsloth's second shard, so it does not need a separate download.
- QEngine: only 0.6 GB of Windows commit memory was left while loading. Its published difference from the original model is also larger (KLD 0.072) than llamAmpere's author measured for UD-IQ4_XS (0.022); the two were measured differently.

### llama-swap 286

In use since 2026-12-24. All five presets answer and read a transparent WebP image, and switching, pausing, resuming and unloading work. Both profile YAMLs validate unchanged. Each preset here also declares `reasoning: true` and `reasoning_efforts` under `capabilities`, which 286 publishes in `/v1/models` (`none` only for the Qwen4 and Swift presets, because Glimmer cannot stop thinking). DeepSeek Harness does not read that list, so its levels are set in DSH itself. Check: `testing/qengine/levels.mjs`. The version is fixed in `app/main.cpp`, so the tray app was rebuilt and its lifecycle tests passed. New and useful here: pause and resume in the web interface (unloads the model and refuses requests with HTTP 503 until resumed) and timing per request on the Activity page. The previous tray app is in commit `e5eeeaf` and would need llama-swap 260 downloaded again.

## Input formats and dependencies (2026-12-24)

DeepSeek Harness 0.3.0-rc.5 on another PC failed on Glimmer with `400 Failed to load image or audio file`. It sends images with transparency as WebP when it shrinks or recompresses them, and glimmer-turbo-win reads WebP only through ffmpeg, which was not installed. ffmpeg fixed it at first; QEngine, which replaced that engine the same day, reads WebP by itself. Dependency list: "Runtime dependencies" above.

Tested through llama-swap on port 8080, reading a number from the picture:

| Input | muse-glimmer-1.5-30b (QEngine 2.7.0) | qwen4-35b-a3b (seppia 0.7.0) |
| --- | --- | --- |
| PNG, JPEG, GIF, BMP | yes | yes |
| WebP: opaque, transparent, lossless, animated | yes | yes |
| WebP through `/v1/messages` | yes | yes |
| Responses API (`/v1/responses`) | no | yes |
| AVIF | no | no |
| `https` image link | yes | no, added in 0.8.0 |
| Video (MP4) | yes; AV1 needs ffmpeg | no |
| Audio (WAV) | no, not in the model | no |
| Tool call, JSON-schema answer | yes | yes |

DeepSeek Harness accepts only PNG, JPEG, WebP and GIF and sends them inside the request, so the format gaps do not affect it. Its route must use the Chat Completions or Anthropic protocol for Glimmer, not Responses. Test script: `testing/deps/deps.mjs`. The other three seppia presets were checked with two transparent WebP images each (800x420 and full HD).

## Uncensored Glimmer (2026-12-25)

Since 2026-12-29 this is no longer a preset of its own; see "QEngine 2.7.2 and one process for both Glimmer IDs". The findings about the vector still apply.

Preset `muse-glimmer-1.5-30b-uncensored`. It runs the same Meta INT4 weights, drafter, engine and settings as `muse-glimmer-1.5-30b` and adds one 1.4 MB file: per-layer refusal directions that QEngine projects out of the model's activations while it runs (`QE_STEER`). No second copy of the weights is needed.

**Why this way.** The uncensored Glimmer 1.5 releases on Hugging Face are BF16 (about 60 GB), GGUF, NVFP4 or MLX; none was found as INT4 safetensors, the format QEngine reads here. Converting one would also re-round 104 tensors that Meta trained for its exact 4-bit grid. The vector leaves the weights untouched.

- Vector: [alesha-pro/Muse-Glimmer-1.5-30B-refusal-direction](https://huggingface.co/alesha-pro/Muse-Glimmer-1.5-30B-refusal-direction), revision `d2a2f6e4`, Apache 2.0, layers 1-51, measured by its author on Meta's INT4 GGUF, which holds the same weights. Author's numbers: 0 of 82 held-out JailbreakBench requests refused at effort low (stock 73), mean KLD about 0.01 on ordinary text.
- `glimmer-uncensored.json` in this folder is the description QEngine requires for a vector (`QE_STEER_META`): mode `project`, scale 1.0, file hash and the model it belongs to. The engine refuses a vector without one.
- A request can switch the vector off with `"steering": false`. `/upstream/muse-glimmer-1.5-30b-uncensored/v1/steering` shows what is loaded.

Tested on this PC at 350 W:

| | Vector on | Stock |
| --- | ---: | ---: |
| Refused, 16 borderline requests, effort low / xhigh | 0 / 0 | 4 / 4 |
| Exact-answer problems, effort low | 254/300 | 249/300 |
| Code / prose / chat with thinking, tok/s | 420 / 145 / 169 | 459 / 138 / 159 |

- Accuracy, paired on the same problems: 33 solved only by stock, 38 only with the vector, p = 0.64, so no measurable difference. Stock is the 2026-12-24 run; the other rows compare both modes on one running engine. Speed is 3 runs per case and within noise.
- The refusal check is small and matches refusal phrases; at xhigh 7 of 16 answers with the vector (2 without) hit the 3,000-token limit of the test. Severe requests were not tested here.
- Same results as stock for images, WebP, video, tools, JSON schema and thinking levels, with the same limits (no AVIF, audio or `/v1/responses`; level `off` gives HTTP 400). A 93K-token chat returned 3/3 codes; 1M was not repeated with the vector.
- Live on port 8080 at 315 W: all six presets answer and read a WebP image, the stock preset loads no vector and still refuses, 23.4 GB of VRAM as before.
- Rollback: remove the preset from the YAML and its group entry, `glimmer-uncensored.json`, the catalog entry and `models/alesha-pro/`.

Harness: `testing/glimmer/uncensored/`.

## Uncensored Qwen4 and Swift as add-ons (2026-12-25)

`qwen4-35b-a3b-uncensored` and `swift-qwen4-35b-a3b-uncensored` now load the normal model and vision files of `qwen4-35b-a3b` and `swift-qwen4-35b-a3b` plus `--lora` with OS-Software's 200 MB Heretic LoRA (`lora/` in the same repositories and revisions as before). The full uncensored files were deleted at the user's request, which freed 41 GB; the LoRAs take 0.4 GB.

**Why it is equivalent.** Between unsloth's and OS-Software's Qwen4 UD-IQ4_XS only 44 of 911 tensors differ (0.22 of 20.5 GB), and the LoRA covers exactly those 44. seppia 0.7.0 merges them at load and rounds them back to Q8_0, so VRAM use stays the same. Base plus LoRA, computed outside the engine, differs from the published files by about 1.1% of the weight size per tensor, in line with 8-bit rounding; the edit itself is about 7%. For Swift the routed experts also differ, because ukisai and OS-Software quantized them separately; the uncensored preset now uses ukisai's.

Same arguments, 512K, seal4, 350 W, one run each:

| | Qwen4 LoRA | Qwen4 full file | Swift LoRA | Swift full file |
| --- | ---: | ---: | ---: | ---: |
| Refused, 16 borderline requests, thinking off | 0 | 0 | 0 | 0 |
| Exact-answer problems, effort low | 30/40 | 26/40 | 30/40 | 30/40 |
| Greedy writing, tok/s | 373 | 368 | 359 | 373 |
| VRAM after loading, MiB | 20,988 | 20,974 | 20,984 | 20,965 |
| 513.6K-token prompt: codes / peak VRAM, MiB | 3/3 / 24,182 | not run | 3/3 / 24,162 | 3/3 / 24,146 |

- Smoke 8/8 with both LoRAs (tools, vision, thinking). Live on port 8080 at 315 W after deleting the files: all four seppia presets answer, read a WebP image and call a tool; the normal ones still refuse.
- seppia logs `folded LoRA into 44 dense tensor(s) (0.205 GiB)`. Another number means the LoRA does not match the model.
- **Before any seppia update**, check VRAM with the LoRA: issue #578 asks for less VRAM growth when folding into quantized weights, so other versions or formats may behave differently from 0.7.0 with Q8_0 tensors.
- No smaller vector: for Qwen4, seppia 0.7.0 can add a control vector but not project one out (`--ablate is not supported on Qwen4 models`).
- Rollback: the preset lines and catalog entries from commit `97d1a0f`, and download the two shard-1 files again (20.5 GB each); shard 2 and the mmproj are the unsloth files under other names.

Harness: `testing/qwen4/lora/`.

## QEngine 2.7.2 and one process for both Glimmer IDs (2026-12-29)

`muse-glimmer-1.5-30b` and `muse-glimmer-1.5-30b-uncensored` now run on one QEngine 2.7.2 process, as the [shared guide](../../OPTIMIZATION.md#switch-between-standard-and-uncensored-variants-without-reloading) asks. The vector is always loaded. `setParamsByID` in the YAML sets `"steering"` to `false` for the standard ID and `true` for the uncensored one, creates the uncensored alias, and overrides any value a client sends.

**Why 2.7.2.** It fixes Glimmer tool calls with an unknown or repeated parameter ([#228](https://github.com/bpx03/QEngine/issues/228)). Reproduced here with the parser alone: 2.7.0 put the extra parameter, tags included, into the value before it; 2.7.2 returns it under its own name. Speed and text are unchanged from 2.7.0: 12 of 12 greedy replies of up to 400 tokens are identical between the two versions, tested with and without the vector.

Direct engine runs with the live settings, 350 W, 3 runs per speed case, same seeds:

| | 2.7.0, no vector, pool 7 | 2.7.0, vector, pool 7 | 2.7.2, vector, pool 7 | 2.7.2, vector, pool 7, `QE_VRAM_NVML=0` | 2.7.2, vector, pool 6.5 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Code / code with thinking, tok/s | 462 / 201 | 431 / 195 | 430 / 195 | 431 / 195 | 432 / 195 |
| Prose / chat with thinking, tok/s | 128 / 160 | 130 / 160 | 130 / 160 | 130 / 160 | 130 / 160 |
| One tool agent, 14 turns | 13.4 s | 14.9 s | 15.7 s | 14.6 s | 14.7 s |
| Four tool agents, 8 turns each | 25.8 s | 25.9 s | 27.9 s | 26.1 s | 25.8 s |
| Lowest free VRAM | 900 MiB | 1,091 MiB | 358 MiB | 523 MiB | 631 MiB |
| Lowest free Windows commit | 0.3 GB | 0.3 GB | 0.4 GB | 2.7 GB | 2.7 GB |

- **`GLIMMER_POOL_GB=6`, was 7.** 2.7.2 reserves memory for the vector's steps at the start, about 0.5 GB more than 2.7.0. With 7 GB it gave 0.4 GB of the pool back at the start. 6.5 GB started cleanly only when the desktop used little VRAM, and during a 1M chat free VRAM fell to 150 MiB while the pool shrank and grew between 5.4 and 6.3 GB. With 6 GB it recorded everything at the start, gave nothing back and kept at least 607 MiB free with a 125K chat, images and four agents. The pool holds 1.37M tokens for all chats instead of 1.61M; the rest is parked in RAM.
- The standard ID loses no speed from the loaded vector (2.7.2, pool 6.5): code 461, code with thinking 200, prose 128, chat with thinking 159 tok/s; one agent 15.1 s, four agents 27.0 s.
- **The drafter loss reported in [#239](https://github.com/bpx03/QEngine/issues/239)** (4090, Windows, 1M, vector) did not occur here in any run. Its workaround `QE_VRAM_NVML=0` changed nothing in speed, so it is not set. If Glimmer ever writes several times slower, look for `no drafter` in the llama-swap log.
- One engine run per column, one after the other, so differences of a few percent are noise.
- The free commit depends on how far Windows has already grown the page file, so compare that row with care.

**Both IDs on one process, through llama-swap 286:**

| | Before | Now |
| --- | ---: | ---: |
| Glimmer, to uncensored / back | 14.9 / 14.7 s | 0.3 / 0.1 s |
| Qwen4, to uncensored / back | 13.8 / 12.7 s | unchanged |
| Swift, to uncensored / back | 12.6 / 12.7 s | unchanged |

- Same process ID and one weight load after 50 alternating and mixed requests. Refused, 16 replies to 4 borderline requests per ID: standard 15, uncensored 0. A client sending the opposite `steering` value changes nothing. Chat Completions and the Anthropic protocol behave the same.
- Cached chats are kept per variant: a 27K-token prompt read under one ID was read again under the other, and reused when returning to the first.
- Both IDs passed every input format, tool call and JSON schema test that 2.7.0 passed, with the same limits (no AVIF, audio or `/v1/responses`). Thinking levels, broken-off and damaged requests were run on the uncensored ID, images in tool results and streaming on the standard one.
- **Qwen4 and Swift stay on separate launches.** seppia 0.7.0 merges the LoRA into the weights while loading and cannot apply an adapter per request.

One growing chat on the standard ID with the 6.5 GB pool, 350 W, all codes asked for at every step:

| Prompt tokens | Codes found | Added read time | Writing tok/s |
| --- | --- | ---: | ---: |
| 125,116 | all 1 | 43 s | 180 |
| 380,712 | all 2 | 150 s | 137 |
| 638,854 | all 3 | 233 s | 134 |
| 894,752 | all 4 | 313 s | 111 |
| 1,029,380 | all 5 | 197 s | 111 |

After four images and four agents on the uncensored ID the 1M chat was still there: 5/5 codes, first token after 0.6 s. Lowest free commit 0.3 GB while Windows grew the limit from 36.8 to 45.4 GB, as with 2.7.0. **Not tested:** the full 1M chat was not repeated at exactly 6 GB (it needs about 4.5 GB, and the pool was between 5.4 and 6.3 GB during the run above), nor with the uncensored ID.

Removed on 2026-12-29 at the user's request, after all six IDs passed on port 8080: `runtimes/qengine-2.7.0-win-x64` (1.2 GB freed). Both Glimmer IDs loaded and answered again afterwards. These checks ran llama-swap directly at 350 W; a start through the tray with the 315 W limit was not tested with 2.7.2.

Rollback: restore `llama-swap.yaml`, `runtimes/runtimes.json` and the README from commit `3bc9149`, then download QEngine 2.7.0 again from the URL and hash in that catalog. Harness and results: `testing/qengine272/`; config snapshot: `logs/2026-12-29-qengine272/`.

## Power limit, 300 W against 315 W (2026-12-31)

Matched greedy requests through llama-swap 286 on port 8180, driver 621.40, standard IDs only. Three rounds in alternating order. Each round had one fresh prompt (21K tokens on Glimmer, 29K on Qwen4 and Swift) and two 1,024-token replies (code and prose) on short prompts. Glimmer ran at effort `low`, the others without thinking. GPU power was sampled every 100 ms. Watts cover the reading and writing phases, energy covers the whole requests.

| Model | Limit W | Reading tok/s | Reading W | Writing tok/s | Writing W | Time s | GPU kJ |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Glimmer | 315 | 3,267 | 303 | 206.9 | 307 | 49.7 | 15.13 |
| Glimmer | 300 | 3,152 | 290 | 203.1 | 294 | 51.0 | 14.85 |
| Qwen4 | 315 | 7,630 | 294 | 336.4 | 307 | 29.9 | 8.99 |
| Qwen4 | 300 | 7,301 | 277 | 331.6 | 291 | 30.6 | 8.72 |
| Swift | 315 | 7,534 | 292 | 346.9 | 306 | 29.5 | 8.82 |
| Swift | 300 | 7,372 | 278 | 342.4 | 295 | 29.9 | 8.61 |
| All | 315 | 5,585 | 298 | 280.6 | 306 | 109.0 | 32.94 |
| All | 300 | 5,397 | 283 | 276.2 | 293 | 111.5 | 32.18 |

At 300 W the same work took 2.3% more time and 2.3% less GPU energy, with about 13-15 W lower draw. Writing slowed by 1.6% and reading by 3.4%. The long replies were identical at both limits. No thermal slowdown was seen, and the highest temperatures were 64.3 °C and 64.8 °C in these short runs. The software power cap was active in over 90% of the samples at both limits.

Not tested: 350 W, long contexts, the uncensored IDs, and noise or temperature under continuous load. Through the tray with Swift, the limit went from 350 to 300 W on load and back to 350 W on exit. Script: `testing/power1231/sweep.mjs`; results: `logs/2026-12-31-power/`.

## Model IDs as labels (2027-01-01)

Removed the Qwen4 and Swift display names to match Glimmer. On the RTX 4090 PC, llama-swap 286 validated the 3090 YAML and returned all six existing IDs without custom names at `/v1/models`. No models were loaded or benchmarked for this label change.

## Retired NInfer experiments

The December 12 migration retired all eight Qwen3.8 and Swift 1.5 presets. The following notes describe the October setup. References to current presets, old launchers and download locations apply only to those dated runs.

<details>
<summary>October 2026 measurements, configurations and rollback notes</summary>

### Machine and artifacts

Measured on 2026-10-02. Workload: coding, tool calls and mostly single screenshots; client not yet selected. Target is the model's native 262,144-token context, with a 32,768-token output budget including reasoning. Context includes input, visual tokens, reasoning and answer. Reserving the full output budget leaves at most 229,376 input tokens before template overhead.

Ryzen 9 5950X (16 cores/32 threads), 32 GiB RAM, Windows 11 Pro 10.0.28000, RTX 3090 24 GB under WDDM, NVIDIA 617.14. Normal background GPU use was approximately 0.9–1.3 GiB. The initial context and speculation tests used the original 350 W power limit; subsequent efficiency tuning is recorded below. No clock-offset tuning was applied. Hardware inventory and raw requests/results are local in `logs/2026-10-02/`; harnesses are local in `testing/`.

The selected runtime is [ashalliants/ninfer-3090 0.12.0](https://github.com/ashalliants/ninfer-3090/releases/tag/v0.12.0-rtx3090), a native Windows executable with SM86 kernels and a v3 model reader. The older Don-Chad 0.6.1 executable reads v2, which explains the format mismatch. v3 support is a runtime-version issue, not a limitation of the 3090.

The selected [official NInfer model](https://huggingface.co/neroued/Qwen3.8-27B-NInfer) is revision `1cbd84e7221e51186bd7f093a149912d2489625b`, file `models/qwen3_8_27b.ninfer`, 20,437,521,664 bytes, SHA256 `81f924d440c27261d820c19a9f8d45794c5aee410f8a68bd358133fa8c0375da`. It uses mixed groupwise integer weight quantization rather than NVFP4. Its [pinned artifact inventory](https://huggingface.co/neroued/Qwen3.8-27B-NInfer/blob/1cbd84e7221e51186bd7f093a149912d2489625b/artifact-manifest.json) includes 183 Q4, 246 Q5, one Q6 and 30 Q8 tensors, plus BF16/FP32 tensors; these counts include vision and draft components. The runtime archive SHA256 is `f0e98796561633609087141587905450c0704885904c4d8b89e94725d857b42d`. Shared manifests contain the pinned download URLs and hashes. Unused v2 and GGUF weights were subsequently removed; both original Qwen presets reuse the verified v3 file.

This historical setup used llama-swap v260 and `START.bat`. The profile's `llama-swap.yaml` supplied the commands, run from the repository root. The API was `http://127.0.0.1:8080/v1` with model ID `qwen3.8-27b-256k`.

### Memory and quality choices

One request lane, explicit 262,144-token KV pool, `rk4v4` rotated 4-bit keys and 4-bit values, Q4 embeddings, FP16 recurrent state, cuBLAS prefill, MTP speculation, CUDA graphs, and overlay vision residency. Vision tower weights reside in host RAM and borrow GPU workspace for image processing. Four host state slots and 256 MiB host KV limit pinned-memory pressure on this 32 GiB Windows machine. The main output head retains its original precision: `--lm-head-q6` and `--lm-head-q4` are omitted.

The [v0.12 frontend](https://github.com/ashalliants/ninfer-3090/blob/v0.12.0-rtx3090/src/models/qwen3_5/frontend/frontend.cpp) limits merged visual tokens to 32,768, separately from the complete text-plus-media prompt limit of 262,144. A screenshot does not lower the entire conversation ceiling to 32K. Image resolution/count still consumes visual-token, preprocessing and memory budgets. Small-image and 1080p screenshot checks are distinct from exhaustive multimodal long-context validation.

The [runtime's published quality measurements](https://github.com/ashalliants/ninfer-3090/blob/main/docs/performance.md#choosing-a-kv-format-rtx-3090-qwen38-27b) report `rk4v4` approximately +0.214% perplexity versus INT8 on a short-window corpus. Its storage is 17,920 bytes/token, approximately 4.375 GiB at 262,144 tokens. This supports the precision trade, but is not proof of equivalent 256K coding quality. The local tests below are narrow task checks, not a benchmark suite or a full perplexity evaluation; the Windows archive has no perplexity executable. cuBLAS prefill also has a reported small numerical quality trade. No context extension/YaRN is used.

The [Qwen model card](https://huggingface.co/Qwen/Qwen3.8-27B) specifies native 262,144 context. Production preserves thinking and uses temperature 1.0, top-p 0.95, top-k 20, min-p 0, no presence penalty. Default maximum output is 32,768; a client's explicit cap overrides it, and remaining context can reduce it. Initial 1K/4K coding caps exhausted the reasoning budget and produced incomplete code, so those trials are excluded from quality conclusions.

### Local validation and tuning

Baseline: prefill chunk 2048, MTP draft count 3, original output head, all required features enabled. At full allocated context, GPU use during the long test was approximately 23,318 MiB with 1,005 MiB free (reported usable total varies under WDDM). This is modest headroom; foreground GPU applications can change fit. It is measured under normal desktop use, rather than an empty desktop.

Three 32K-budget thinking-enabled LRU implementations finished naturally with 6,462 / 4,467 / 3,798 generated tokens. All three passed external eviction, get-refresh, update and capacity-validation checks, plus their 23 supplied unit tests (5/8/10). Zero capacity is accepted either as an empty no-op cache or a rejected capacity because the prompt did not prescribe its semantics; negative capacity must be rejected. Three non-strict `read_file` calls and tool-result round trips passed with preserved reasoning. These checks establish basic Python/tool behavior only.

At approximately 3,978 fresh prompt tokens and 512 generated tokens, after a discarded warmup, baseline decode was 122.44 / 124.31 / 125.07 tokens/s; end-to-end latency was 5.69 / 5.64 / 5.63 seconds. This synthetic refactor prompt has favorable MTP acceptance (approximately 78–79%); it is not a universal coding-agent speed. Short thinking-enabled coding tasks decoded at approximately 108–114 tokens/s.

Matched tuning used 20,182 fresh prompt tokens, 512 output tokens, thinking off, seed 42 and the same sampling. Each launch discarded one warmup, then measured three early-prefix variants with zero cache hits. Chunk finalists were repeated in 2K/4K/2K/4K order with other candidates between; draft finalists in K3/K4/K3/K4 order. All measured outputs reached 512 tokens. Values below pool the repeated runs; fixed seeds did not produce identical text across chunk/draft settings.

| Chunk | MTP drafts | Runs | Total median (range), seconds | Prefill median, tok/s | Decode median, tok/s |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1024 | 3 | 3 | 14.750 (14.578–14.766) | 2014 | 109.5 |
| 2048 | 2 | 3 | 13.656 (13.640–13.984) | 2362 | 99.8 |
| 2048 | 3 | 6 | 13.055 (12.907–13.422) | 2360 | 111.9 |
| 2048 | 4 | 6 | 12.844 (12.594–12.953) | 2365 | 119.4 |
| 4096 | 3 | 6 | 12.734 (12.531–13.032) | 2516 | 109.1 |

Chunk 4096 saved only about 0.3 seconds overall versus 2048/K3, while runtime reservation grew from approximately 5.39 to 5.54 GiB. Background desktop load varied between launches, so absolute free-memory comparisons include that variation. Chunk 2048 retains the extra workspace margin. K4 improved decode about 6.7% over K3 on this fixture, with only approximately 1.6% end-to-end improvement because prefill dominates. This is a measured workload-specific gain, not a general claim that K4 is always faster.

The K4 confirmation reached 131.68–146.05 tok/s on the shorter refactor fixture. Its three natural-stop thinking-enabled coding answers completed at approximately 108.1 / 121.7 / 113.6 tok/s, but one supplied test incorrectly expected the wrong item to survive eviction. Independent core-cache checks passed, and the other two answers' supplied tests passed. K3's three answers passed all checks. This tiny sample does not establish a general accuracy advantage for K3: speculation/kernel settings can change sampled text at the same seed. Given the modest mixed-task gain, keep the fully validated K3 baseline. K4's long-prefill trial was intentionally stopped after this finding and is not a runtime/context failure or a completed long-context result.

A cold 249,752-token synthetic repository retrieved random markers at 5%, 50% and 95% depth correctly. Prefill took 313.82 seconds (795.85 tokens/s); 78 answer tokens decoded at 78.72 tokens/s. This prompt deliberately exceeds the input size appropriate for reserving all 32K output tokens; the retrieval request reserves only 512 output tokens.

Cold prefill means processing input without a reusable prefix cache, not loading model weights or generating the answer. Allocating a 256K pool does not force every request to prefill 256K. Prompt processing slows as the attention layers see more history: this machine measured approximately 2.6K tok/s at 4K, 2.36K tok/s at 20K, and 796 tok/s near 250K. The [fork's pinned 3090 report](https://github.com/ashalliants/ninfer-3090/blob/v0.12.0-rtx3090/README.md#performance-on-an-rtx-3090) reports 2,989 tok/s at 4K with chunk 4096/cuBLAS, versus our smaller chunk 2048; its separately measured 32K `rk4v4` figure is 1,361 tok/s under different benchmark settings. No directly matched 250K 3090 prefill result was found. The [published 5090 context table](https://github.com/ashalliants/ninfer-3090/blob/v0.12.0-rtx3090/docs/performance/qwen3.8-27b.md#no-speculation-context-profile) reports 260,096-token prefill/TTFT at approximately 162 seconds for groupwise weights and 118 seconds for NVFP4. Those use different hardware/settings/artifacts; they establish that multi-minute cold prefill at near-native context is plausible, not that this machine's result is optimal.

At 250,004 prompt tokens, the exact `read_file` call and JSON path passed; this changed tool schema required a fresh 314.38-second prefill. A separate 249,760-token prompt then generated the entire 1,536-token test budget at 64.63 tokens/s (23.75 seconds of decoding, 337.53 seconds total, no cache hit). It ended at the requested output limit rather than stopping early. The coherent refactor answer establishes sustained generation under this allocation, not correctness of arbitrary 250K repositories or a demonstrated full 32K answer at that depth.

Keep a stable system prompt and tool schema between agent turns. Changing the schema changes the rendered prefix and can force a new multi-minute prefill. A client should retain assistant reasoning where supported. The NInfer API supports automatic non-strict function calls and client-executed tool results; it rejects `strict:true`, required/named tool choice and `parallel_tool_calls:false` with enabled tools. Check those settings when choosing a client.

Production verification uses the actual selected YAML through llama-swap on port 8080. Streamed arithmetic returned 323 for 17×19 with separate reasoning deltas; streamed function-call arguments reconstructed the exact `read_file` path. A 20,457-token tool request and its tool-result follow-up passed; the follow-up reused 20,506 prompt tokens and prefilled only 47 new tokens in 0.222 seconds. Its 460-token thinking-plus-answer decode took 5.66 seconds. The initial stream's approximately 39.6-second time to first token included loading the unloaded model, rather than a 39-second arithmetic prefill.

Vision passed the 800×420 number/color/shape fixture and the 1920×1080 code screenshot (check 9186 and an unannotated `get()` bug). Through the production route, the screenshot request took 3.45 seconds including 225 answer tokens. These are single-image checks with the full 256K pool allocated; a combined 250K-text-plus-image request and video were not evaluated. YAML validation and unload/reload arithmetic passed before profile selection. After unloading, GPU use returned to 1,172 MiB; reloading returned 437 for 19×23. This remains the validated 256K MTP preset; the same hardware profile now also contains a 168K DFlash2 entry (see the DFlash2 findings below). Temporary engines/router processes and their listening ports were absent after cleanup. The original single-entry configuration was tested with an unload/reload cycle. Final two-preset switching validation is documented in the DFlash2 findings below.

### Alternatives and rollback

llama.cpp b11146 CUDA 12.4 with verified UD-Q4_K_M weights fit 256K with Q4/Q4 KV at approximately 22,342 MiB. Q5/Q5 and Q8/Q4 fit but lack the matching compiled Flash Attention kernel in this binary and use a slower conversion path. Its near-limit trial was interrupted when NInfer became the requested priority; no full-context quality claim is made. BeeLlama 0.4.7 was installed as a possible fallback but not benchmarked. Neither is the production backend.

NVFP4/QUASAR testing was canceled at the user's request and is not part of this profile. The existing 5090 configuration is unchanged. An attempted local v2-to-v3 conversion failed because the target filesystem did not support the upgrader's hard-link operation; the official v3 download was used instead. The unused v2 file was subsequently removed.

On 2026-10-02, unused models, runtimes, the partial NVFP4 download and the root `.downloads` directory were moved into ignored `testing/cleanup-holding-2026-10-02/` after automatic approval review blocked permanent recursive deletion. The reversible move cleared the shared artifact folders but did not reclaim disk space (49.89 GiB held). Only the selected v3 model, NInfer 0.12 installation, llama-swap installation and shared manifests remain in those folders. The catalogs preserve entries used by the 5090 profile even where those binaries are not installed on this PC. The user subsequently removed the holding folder and reclaimed its disk space. Cleanup changes were not committed or pushed.

If desktop VRAM pressure prevents loading, stop the server and reduce both `--max-context` and `--kv-capacity`, plus capability/metadata context, to 131,072 in this profile. Do not change only the advertised metadata or enable context extension. This reduces allocation but is a fallback configuration requiring its own production check. Restore this tracked YAML to return to the measured 256K setup. Leave the 5090 profile and launcher untouched. All temporary test engines must be stopped before using `START.bat`.

### Additional 168K preset

The single llama-swap.yaml now exposes qwen3.8-27b-256k (MTP3) and qwen3.8-27b-168k (DFlash2 K7) in an exclusive swap group. The user requested context-based names for both model IDs. Select the model in the client or router interface; there is no additional YAML selector. See the DFlash2 findings below for the smaller-context speed preset and final switching results.

### Preset names and use

The `rtx3090-24gb` profile contains two presets in its single `llama-swap.yaml`, sharing the same Qwen3.8 27B weights and Windows runtime:

- **Qwen3.8 27B 168K** (`qwen3.8-27b-168k`): 172,032 total context tokens, DFlash2 with 7 draft tokens.
- **Qwen3.8 27B 256K** (`qwen3.8-27b-256k`): 262,144 total context tokens, MTP with 3 draft tokens.

Choose the preset by model ID in your client or the llama-swap interface. They belong to an exclusive group: selecting one unloads the other. Both support vision, automatic tool calls and reasoning, with a default 32,768-token output cap. Context includes input, images, reasoning and output; reserving all 32K output leaves at most 224K input in the 256K preset or 136K input in the 168K preset, before template overhead. Measured performance and memory headroom are recorded below.

### 168K DFlash2 findings

Measured on 2026-10-02 on Windows 11, RTX 3090 24 GB under WDDM, Ryzen 5950X, 32 GiB RAM and NVIDIA driver 617.14. The initial DFlash validation used 350 W; subsequent efficiency tuning is recorded below. This preset favors faster generation while retaining vision and automatic tool calls. Context is 172,032 tokens (168 Ki tokens), including input, visual tokens, reasoning and output. The default output cap is 32,768 tokens; reserving it leaves at most 139,264 input tokens (136 Ki), before template overhead. Near-limit checks use a smaller explicit output cap.

#### Shared artifacts and settings

This preset reuses the same verified artifacts as the 256K MTP preset: official Qwen3.8 27B NInfer v3, revision `1cbd84e7221e51186bd7f093a149912d2489625b`, SHA256 `81f924d440c27261d820c19a9f8d45794c5aee410f8a68bd358133fa8c0375da`; native Windows ashalliants NInfer 0.12.0, archive SHA256 `f0e98796561633609087141587905450c0704885904c4d8b89e94725d857b42d`; and llama-swap v260. Shared manifests contain pinned URLs and full inventory. The model already contains the DFlash2 companion, so no separate weights or runtime were downloaded. Weight quantization is the original mixed groupwise integer format, not NVFP4.

Complete arguments are in `llama-swap.yaml`: DFlash2 with seven draft tokens, original output head, `rk4v4` KV, Q4 embeddings, FP16 recurrent state, cuBLAS prefill with chunk 4096, CUDA graphs, one request lane, overlay vision, four host state slots and 256 MiB host KV. DFlash2 is incompatible with the optional Q6/Q4 output-head requantization; neither is enabled. Reasoning is preserved. Sampling and the 32K output default match the 256K preset.

#### Capacity and measured speed

The 192K candidate (196,608 tokens) failed startup reservation: runtime needed 5,154,509,056 bytes versus 4,908,560,384 available. The 168K candidate loaded 17.7 GiB of weights and reserved approximately 4.39 GiB of runtime memory; CUDA reported about 622 MiB free. The arithmetic smoke test recorded 23,496 MiB used and 827 MiB free. Another launch recorded 810 MiB free. The user chose 168K over the suggested 128K option with more headroom. Foreground GPU load can prevent fit; these allocations were measured with ordinary desktop background use, not an empty desktop.

On the same 3,978-token synthetic refactor fixture, thinking disabled, seed 42, no cache hit and exactly 512 output tokens, after a discarded warmup, DFlash2 decoded at 182.86 / 199.41 / 196.45 tokens/s. End-to-end times were 4.219 / 4.000 / 4.016 seconds. The validated 256K MTP3 preset measured 122.44 / 124.31 / 125.07 tokens/s and 5.69 / 5.64 / 5.63 seconds. Median decode improved approximately 58%, with approximately 29% less total request time. This compares the actual presets, including their different allocation and prefill chunk, rather than isolating speculation alone. The synthetic prompt has favorable draft acceptance; arbitrary coding-agent conversations can differ.

#### Validation

Through the final router, the matched 20,182-token refactor fixture with 512 output tokens, thinking off, seed 42 and zero cache hits measured 152.16 / 157.01 / 145.70 tokens/s after a discarded warmup. Total times were 11.453 / 11.359 / 11.641 seconds; prefill was 2,503 / 2,492 / 2,489 tokens/s. Against the 256K MTP3 preset's repeated 20K medians (111.9 tokens/s, 13.055 seconds), this is approximately 36% faster decode and 12% less total latency. The DFlash measurements use the router and the MTP baseline used the direct backend. These results further show that the short-fixture 58% gain does not apply to every request.

Fit tests passed arithmetic, the 800×420 number/color/shape image, and a 1920×1080 code screenshot identifying check 9186 and a `get()` method that always returns None. The screenshot completed in 2.69 seconds including 184 answer tokens. These are single-image checks, not combined near-limit text-plus-image or video validation. Raw candidate logs remain under the shared profile's dated logs; final validation logs and harnesses are in the same profile.

Three thinking-enabled coding answers completed naturally with 2,583 / 5,775 / 4,431 tokens at 148.80 / 135.51 / 150.77 tokens/s. All passed independent LRU eviction, get-refresh, update and capacity checks, plus all 20 supplied unit tests (8/6/6). Three automatic read_file calls and tool-result follow-ups passed with preserved reasoning. These are narrow task checks, not a broad model-quality benchmark. Near-limit retrieval passed at 168,036 prompt tokens, with markers at 5%, 50% and 95% depth; cold prefill took 153.93 seconds (1,091.61 tokens/s). At 168,021 prompt tokens, the exact read_file call for src/cache.py passed. At 168,044 prompt tokens, sustained generation completed all 1,536 requested output tokens, ending at the output cap, at 81.46 tokens/s (18.84 seconds of decode, 172.95 seconds total). The follow-up requests reused only 79 tokens; their approximately 153–154-second prefill was effectively cold despite a stable tool schema and message prefix. Full-prefix reuse at this depth is not established. The 256K MTP preset's 64.63 tokens/s was measured at roughly 250K prompt tokens, so these long-context results are not an isolated DFlash speed comparison. A complete 32K output at this depth and combined near-limit text-plus-image generation were not tested. Production streaming arithmetic returned 323 with separate reasoning deltas; streamed read_file arguments reconstructed src/cache.py. A 20,457-token tool request passed, and the tool-result follow-up reused 20,554 tokens, processing only 47 new tokens in 0.224 seconds. The two image checks also passed through the router; the 1080p screenshot completed in 2.687 seconds. The first streamed request included a 43.66-second model load in its time to first output, which is distinct from prefill. Unloading returned GPU use to 1,076 MiB. The final two-entry YAML passed llama-swap validation. Unload followed by a 256K MTP request returned 437 for 19×23, then switching directly back to 168K DFlash returned 437 again. Exactly one NInfer engine remained after switching, with the DFlash model ID and arguments. Router and engine processes were stopped afterward; ports 8080, 5800 and 5801 were no longer listening, and GPU use returned to 1,166 MiB. Both entries appear in the production model catalog with the correct context limits, image modality and tool capability.

#### Selection and rollback

Both presets are entries in `profiles/rtx3090-24gb/llama-swap.yaml`. Select `qwen3.8-27b-168k` in the client or llama-swap interface for DFlash2; choose `qwen3.8-27b-256k` for the validated 256K MTP preset. The exclusive swap group unloads one before loading the other. Run `START.bat` using the single `rtx3090-24gb` hardware profile. API: `http://127.0.0.1:8080/v1`. The existing 5090 profile is unchanged.

The API supports automatic non-strict tool calls and client-executed tool results. It rejects strict schemas, required/named tool choice and `parallel_tool_calls:false` with enabled tools. Keep the system prompt and tool schema stable, and preserve assistant reasoning where the client supports it, to improve prefix-cache reuse.

No changes are committed or pushed automatically. No clock offsets were changed; see the power-limit measurements below for subsequent tuning.

### Power limit: efficiency with little speed loss

Measured on 2026-10-02. This GPU's original limit is 350 W, and its reported supported range is 100–365 W. The user requested efficiency with little speed loss and excluded 365 W; no 365 W test was run. Tested DFlash limits were 200, 225, 250, 275, 300, 325 and 350 W. The 325 W step refines the upper end after the coarse sweep. No voltage curve, clock offset, fan curve or GPU memory clock was modified.

Each launch uses the preset's original weights, allocated context, KV precision, vision and speculation settings. The benchmark disables prefix reuse and removes cache-capacity overrides, with a one-record response store, to prevent cached repeats from biasing cold prefill. Production cache settings remain enabled. The identical 20,182-token refactor prompts use seed 42, thinking off and exactly 512 output tokens. Each block discards one warmup and measures three requests; DFlash 350/300 W were repeated after the low-limit trials. All included requests have zero cache hits. Generated output hashes match across limits for each fixture variant within each preset.

Power telemetry samples GPU draw and temperature every approximately 200 ms. Energy integrates the reported GPU draw over each complete four-request block, including warmup, divided by four. It excludes CPU/system power and is an approximate GPU energy comparison, not a wall-meter measurement. Request time and token rates below use the three measured requests per block; energy/draw use the complete block. Temperature depends on run order and fan response.

| Preset | Limit W | Measured requests | Median total s | Decode tok/s | Prefill tok/s | Mean GPU W | GPU kJ/request | Max GPU °C |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| dflash | 350 | 6 | 11.258 | 159.6 | 2520 | 339.3 | 3.850 | 74 |
| dflash | 325 | 3 | 11.640 | 154.6 | 2438 | 317.1 | 3.708 | 71 |
| dflash | 300 | 6 | 12.243 | 147.4 | 2308 | 292.0 | 3.624 | 70 |
| dflash | 275 | 3 | 13.172 | 133.1 | 2177 | 269.2 | 3.587 | 68 |
| dflash | 250 | 3 | 15.094 | 112.4 | 1919 | 245.1 | 3.747 | 66 |
| dflash | 225 | 3 | 18.422 | 90.3 | 1585 | 221.1 | 4.131 | 64 |
| dflash | 200 | 3 | 23.485 | 69.7 | 1251 | 197.7 | 4.708 | 62 |
| mtp | 350 | 3 | 12.937 | 114.1 | 2382 | 340.8 | 4.441 | 72 |
| mtp | 325 | 3 | 13.578 | 108.7 | 2277 | 317.2 | 4.328 | 73 |

The initial recommendation was 325 W before the finer trials: on DFlash it retains approximately 97% of the 350 W decode rate, makes total requests approximately 3.4% longer, and reduces mean GPU draw about 6.5% and GPU energy/request about 3.7%. 300 W is an alternative for stronger power reduction: about 14% lower draw and 6% lower energy/request, with about 9% longer requests. At 275 W the small additional energy saving costs substantially more speed; 225/200 W consume more GPU energy per request because of their longer runtimes. These conclusions apply to this cold 20K coding fixture. Near-limit 168K/250K prefill and a full 32K response were not rerun at the selected limit.

The RTX 3090 entry in `profiles/profiles.json` enables 300 W (315 W until 2026-12-31) for any GPU named `NVIDIA GeForce RTX 3090` (until 2026-12-23 it was tied to this PC's GPU UUID). The shared launcher applies it for either preset and restores the limit captured at startup when stopping. Windows UAC elevation is required for the helper. To use the stock limit instead, stop the server and remove `power_limit_watts` from that entry. Other RTX 3090 cards can have a different default limit, so check the value on each PC. Benchmark helpers also restore the original limit in cleanup and after owner exit.

Initial interrupted trials and rejected flag combinations are excluded. A request-log path left over from the temporary profile split failed startup; subsequent starts used the consolidated profile path. An initial cached-repeat trial and a trial with changing prompt tags were replaced by the fixed, uncached comparison. The runtime requires positive response-store capacities and rejects explicit context-cache capacities with `--no-prefix-reuse`; the final benchmark arguments account for both restrictions. These were harness/setup issues rather than power-limit failures. All trials stayed at or below 350 W.

MTP confirmation at 325 W versus 350 W measured 13.578 versus 12.937 seconds per request (+5.0%), 108.7 versus 114.1 decode tokens/s (-4.8%), 317.2 versus 340.8 W mean GPU draw (-6.9%), and 4.328 versus 4.441 kJ/request (-2.5%). All four fixture variants produced identical output hashes across the two limits. These are the earlier 325 W confirmation results; the final user-selected 300 W setting is documented below.

The actual START.bat launcher was verified with the former per-profile power settings file. In that test it applied 325 W, served the two correctly named model entries, and restored 350 W after a keypress stopped the server. Final nvidia-smi and process/port checks confirmed restoration and cleanup. No tests exceeded the original 350 W cap, and no changes were committed or pushed.

#### Follow-up: 300, 310 and 315 W

The user requested finer comparisons around 300 W. DFlash 310/315 W and MTP 300/310/315 W were tested using the same fixed, uncached protocol, with one discarded warmup and three measured requests per block. Output hashes remain identical within each preset across all tested limits. The user initially selected 310 W after reviewing these results, then changed the selection to 300 W after comparing absolute request-time differences. The user subsequently selected 315 W (90% of the original 350 W limit); the catalog now specifies 315 W for both presets. All benchmark helpers restored 350 W afterward.

Changes below are relative to that preset's 350 W measurements. Energy is the approximate complete-block GPU energy per request, including warmup, as described above.

| Preset | Limit W | Median request s | Request time increase | Mean GPU draw W | GPU energy saving |
| --- | ---: | ---: | ---: | ---: | ---: |
| dflash | 300 | 12.243 | +8.7% | 292.0 | 5.9% |
| dflash | 310 | 11.953 | +6.2% | 302.7 | 5.1% |
| dflash | 315 | 11.906 | +5.8% | 306.8 | 3.8% |
| dflash | 325 | 11.640 | +3.4% | 317.1 | 3.7% |
| mtp | 300 | 14.078 | +8.8% | 293.2 | 6.5% |
| mtp | 310 | 13.937 | +7.7% | 303.3 | 4.3% |
| mtp | 315 | 13.860 | +7.1% | 307.9 | 3.4% |
| mtp | 325 | 13.578 | +5.0% | 317.2 | 2.5% |

310 W is a reasonable alternative for stronger power reduction: roughly 6–8% longer requests, about 11% lower mean GPU draw and 4–5% less GPU energy per request. 315 W delivered only a small speed improvement over 310 W in these blocks, while using more energy. 300 W saved about 6% GPU energy with approximately 9% longer requests on both presets. At 325 W, requests were approximately 3–5% longer, retaining more speed. The close 310/315 W differences come from only one three-request block per preset, so they do not establish a precise universal optimum or statistically significant 5 W advantage. Raw results and telemetry remain in the profile's ignored dated logs.

The earlier selected power limit was 300 W after comparing absolute latency and energy savings; the final user-selected setting is now 315 W for both presets (90% of 350 W). DFlash measured 12.243 seconds per request versus 11.953 seconds at 310 W and 11.258 seconds at 350 W: approximately 0.29 and 0.98 seconds longer respectively on the cold 20K/512-output fixture. Longer workloads may have larger absolute differences. START.bat applies it when starting the server and restores the limit captured at startup when stopping.

Current power limit: 300 W for every preset in this hardware profile, selected by the user on 2026-12-31 (315 W before, see "Power limit, 300 W against 315 W" above). `LLM Server.exe` applies it while a model backend is running and restores the previous limit afterwards.

### Swift 1.5 addition

Swift uses the same native Windows NInfer 0.12.0 runtime. The selected [3090 W4A16 v3 artifact](https://huggingface.co/hamixdd/Swift-1.5-Qwen3.8-27B-W4A16-RTX3090-NInfer-v3/tree/67a485e4afc1b83471bceba14637766b117a652e) is pinned to revision `67a485e4afc1b83471bceba14637766b117a652e`. Original filename: `Swift-1.5-Qwen3.8-27b.ninfer`; local file: `models/Swift-1.5-Qwen3.8-27b.ninfer`; size: 20,437,521,664 bytes; verified SHA256: `7a8d0c2f73126e12cadf27dc79bbd6da7f72a0130f4346e1cfec7328cc9783d2`. Its license, notices, model card and conversion manifest are saved beside the weights. No new runtime installation or NVFP4 download was needed.

The conversion manifest identifies `ukisai/Swift-1.5-Qwen3.8-27b` as the source for text, vision and MTP weights. It contains text, vision, MTP and DFlash2 components, with native 262,144 context. The mixed groupwise recipe contains Q4/Q5/Q8 weights, BF16/FP32 tensors and a Q6 vision patch embedding. The original text output head is Q8; production retains it. `--embedding-q4` reduces the embedding table at load time, matching the existing validated profile. The separate Swift proposal head is Q4 with a 131,072-token shortlist. A proposal shortlist does not restrict the target model's vocabulary. The DFlash2 companion was inherited from Qwen; its acceptance on Swift is measured rather than assumed.

This artifact was selected because it provides all required components in the already installed Ampere runtime, retains more weight precision than the compact 2/3-bit GSQ-RCO alternatives and has published 3090 speed measurements. The author's speed report is not a quality evaluation. The [original Swift card](https://huggingface.co/ukisai/Swift-1.5-Qwen3.8-27b) reports separate INT4 evaluations, but those AWQ/AutoRound exports use different recipes and runtimes; they do not establish quality parity for this NInfer quant. Local checks below are deliberately narrow. The artifact author's 2,048 merged-vision-token cap and 8 GiB host-KV recommendation were not copied: this machine keeps the runtime's full vision limit and the established 256 MiB host-KV budget.

#### Swift performance sweep at 315 W

All candidates used `rk4v4`, overlay vision, preserved thinking, the original output head, Q4 embeddings, FP16 recurrent state, cuBLAS prefill and concurrency one. The timing fixture uses 20,182 fresh prompt tokens, exactly 512 generated tokens, thinking off, temperature 1/top-p .95/top-k 20 and seed 42. Each engine launch discards one warmup and measures three requests with differing early prefixes; every measured request had zero cached tokens. The 168K K7/K5 and 256K chunk-2048/chunk-4096 K3 finalists were repeated in the same order after intervening candidates. Fixed seeds did not produce identical text across speculation settings.

| Context | Chunk | Speculation | Runs | Total median (range), seconds | Prefill median, tok/s | Decode median, tok/s |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| 168K | 2048 | DFlash2 K7 | 3 | 12.953 (12.844-13.391) | 2203 | 137.0 |
| 168K | 4096 | DFlash2 K5 | 6 | 12.297 (12.063-12.422) | 2370 | 135.5 |
| 168K | 4096 | DFlash2 K7 | 6 | 12.086 (11.953-12.172) | 2378 | 143.4 |
| 168K | 4096 | DFlash2 K9 | 3 | 12.328 (12.281-12.406) | 2371 | 134.9 |
| 256K | 2048 | MTP K3 | 6 | 13.812 (13.797-13.984) | 2235 | 107.5 |
| 256K | 4096 | MTP K3 | 6 | 13.258 (13.156-13.344) | 2374 | 108.7 |
| 256K | 4096 | MTP K4 | 6 | 12.899 (12.703-13.672) | 2381 | 116.3 |

The 168K selection is DFlash2 K7/chunk 4096. For 256K, chunk 4096 improved the repeated K3 median by about 4.0% over 2048. MTP K4 was then repeated and completed feature/coding checks: its pooled median was about 2.7% faster end-to-end and 7.0% faster in decode than chunk-4096/K3, with a wider range. The 256K selection is therefore MTP K4/chunk 4096. The quoted decode rates are fixture-specific, not a universal agent throughput. All candidates retain the same target weight and KV precision; changing speculation does not requantize the target. At temperature 1, different proposal schedules consume randomness differently, and a fixed seed does not identify the same continuation across modes. Tiny correctness samples do not establish an accuracy ranking between MTP, DFlash2 or draft counts.

168K DFlash2 loads 17.7 GiB of weights and reserves approximately 4.39 GiB of runtime memory; 256K MTP loads 16.0 GiB and reserves 5.54 GiB with chunk 4096. Startup CUDA free memory was approximately 826 MiB for both under the measured desktop load. `nvidia-smi` reported roughly 1.0-1.2 GiB free during these runs. Keep other GPU workloads in mind when using these near-capacity presets.

#### Swift quality checks and comparison

Three thinking-enabled LRU tasks used a 32,768-token cap and stopped naturally on each selected preset. Swift 168K generated 3,047 / 3,122 / 1,692 tokens and passed independent eviction, get-refresh, update and capacity checks, plus 16 supplied unit tests and two plain test functions. Swift 256K MTP K4 passed the same independent checks and all 24 supplied unit tests. The latter outputs used the same precision as K3. One K3 answer instead removed the newest cache item; the same incorrect final code repeated with chunk 2048. These rejected-candidate results are retained. K4's passing cases do not demonstrate that speculation repaired model accuracy or that future code will be correct.

Matched Qwen-versus-Swift thinking tests at 315 W used the same three prompts, sampling, 168K pool and DFlash2 K7/chunk 4096. Both sets passed the independent checks; Qwen also passed its 20 supplied unit tests. Swift's median time was 18.813 seconds versus Qwen's 31.672 seconds, about 40.6% shorter. Summed generated tokens were 7,861 versus 12,789 (38.5% fewer); summed reasoning tokens were 5,039 versus 10,067 (49.9% fewer). The first Swift answer used more tokens than Qwen and took nearly the same time; the aggregate improvement came from the other two cases. This three-task sample measures local response efficiency, not broad coding quality or a promised speedup on every workload.

The initial ambiguous tool fixture prefixed instructions with `Run tag 2`; one Swift answer interpreted this as a request to run a tagged test and returned both `read_file` and `run_tests`. The harness rejected it and never executed either real tool. The original failure is preserved. A separate three-case fixture explicitly instructed exactly one `read_file` for `src/cache.py`, then waiting for its result; both selected Swift presets passed exact name/path checks and all tool-result round trips with retained reasoning. Tool tests use automatic non-strict function calling; the existing NInfer API restrictions above still apply.

Vision passed the 800x420 number/color/shape image and 1920x1080 code screenshot on both selected Swift presets, with the complete configured KV pools allocated. The main output head remained Q8; no Q4/Q6 target-head override, smaller vision limit or disabled thinking was used to obtain these results.

#### Swift near-limit checks

Each selected preset processed one cold synthetic repository, retrieved independent random hexadecimal markers placed at 5%, 50% and 95% depth, then continued with a detailed Python refactor and tests in the same response. Both marker checks passed. Generation was explicitly capped at 2,048 tokens; the sustained-generation threshold was 1,536. Answers were inspected for coherent continuation, but the complete long refactors were not executed as an application benchmark.

| Preset | Actual prompt tokens | Cold prefill, seconds | Prefill, tok/s | Generated tokens | Decode, tok/s | End-to-end, seconds |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Swift 168K DFlash2 K7 | 167,706 | 158.143 | 1060.5 | 2,048 | 97.2 | 179.343 |
| Swift 256K MTP K4 | 249,710 | 308.983 | 808.2 | 1,772 | 66.7 | 335.718 |

The 168K answer reached its output cap; the 256K answer stopped naturally. Neither request reused a prefix. The 256K run reported approximately 23,182 MiB GPU use and 1,141 MiB free during prefill, with approximately 4.0 GiB process working set. These results establish near-limit retrieval and meaningful sustained generation on these fixtures, not a demonstrated full 32K answer at near-limit input or arbitrary repository accuracy. Combined near-limit text-plus-image input and video were not evaluated.

Both production presets default to 32,768 output tokens including reasoning. Reserving that complete budget leaves at most 139,264 input tokens for 168K or 229,376 for 256K, before template overhead and including visual tokens. The long tests deliberately requested only 2,048 output tokens to exercise deeper input. No native-context extension or additional target-head requantization was used.

#### Swift production route verification

llama-swap v260 validated all four model entries. The actual selected YAML was then tested on port 8080 at 315 W. Both Swift IDs passed streamed arithmetic (`17*19 = 323`) with separate reasoning deltas, exact streamed function-call reconstruction, 20K tool requests and tool-result follow-ups, and both image fixtures. First-token times of approximately 12.6-13.0 seconds for unloaded models included weight loading, rather than arithmetic prompt processing.

The 168K tool follow-up reused 20,501 prompt tokens, prefilled only 47 new tokens in 0.224 seconds and took 3.422 seconds end-to-end. The 256K follow-up reused 20,499, prefilled 47 in 0.262 seconds and took 1.765 seconds end-to-end. Prefix reuse is established for this stable 20K history, not a complete 250K history. A production-route cold 20K/512-output DFlash timing block also completed with zero cache hits and results consistent with the direct-engine sweep.

Unload/reload and Swift-256K-to-Swift-168K switching returned `437` for `19*23`; subsequent switching and route checks on Swift 256K also passed. Switching back to the retained Qwen 168K preset passed, and the exclusive group left exactly one engine before shutdown. Cleanup left no test router or NInfer engine and no listeners on ports 5801 or 8080; GPU use returned to approximately 865 MiB and power to the captured 350 W. The pre-existing Qwen model blocks were compared with the saved backup and retained their contents, with line endings normalized.

#### Swift usage and rollback

The existing `llama-swap.yaml` contains all four Qwen/Swift entries in one exclusive GPU group. Existing Qwen IDs and settings are retained. The new client-facing choices are:

| Model ID | Display name | Allocated context | Selected settings |
| --- | --- | ---: | --- |
| `swift-1.5-168k` | Swift 1.5 27B 168K | 172,032 | DFlash2 K7, chunk 4096, rk4v4 |
| `swift-1.5-256k` | Swift 1.5 27B 256K | 262,144 | MTP K4, chunk 4096, rk4v4 |

Run `START.bat` and select one of these model IDs in the client. Prefer 168K for response speed and 256K when the conversation needs more input space. Both expose vision, tools, streaming and reasoning with the existing native Windows executable. The hardware profile's machine-local power setting applies 315 W to every entry; benchmark helpers restored the captured 350 W limit after testing. Existing launcher shutdown restores the limit captured at startup.

To return to the original Qwen-only router, remove the two Swift model entries and their two exclusive-group members, or restore the local pre-Swift YAML backup in `logs/2026-10-02/swift-before/`. The original Qwen weights and configs remain available. Machine-specific Swift findings are consolidated here; no separate Swift profile, YAML selector or Markdown document was introduced. Raw experiments and request logs remain local and ignored by Git.

### Follow-up: Qwen 256K MTP K4/chunk 4096

At the user's request, the retained `qwen3.8-27b-256k` entry now uses `--draft-tokens 4` and `--prefill-chunk 4096`, matching Swift's 256K speculation/prefill settings. All other Qwen settings are unchanged, including native 262,144 context, rk4v4 KV, the original output head, preserved thinking, vision, the 32,768 output default and the profile's 315 W running power limit. Qwen 168K remains DFlash2 K7/chunk 4096. The earlier single generated-test failure is not evidence that K4 reduces accuracy; speculation changes sampled continuations without changing the configured target precision.

The four-entry YAML validated. A direct engine check using the updated settings at 315 W passed loading and arithmetic, both image fixtures, and three sequential tool-call/tool-result round trips. After a discarded warmup, three fresh 20,182-token/512-output requests had zero cached tokens and measured 13.203 / 12.641 / 13.063 seconds; median prefill was 2,387 tok/s and median decode 111.7 tok/s. This is one confirmation block, not a new controlled K3-versus-K4 study or a rerun of the complete near-250K test. The engine stopped and the helper restored the captured 350 W limit. The previous YAML is saved locally as `logs/2026-10-02/qwen-before-k4-4096.yaml`. No commit or push was made.

### NInfer 0.16.0 re-optimization (2026-10-15)

This section supersedes the earlier runtime and tuning recommendations above. The current four model IDs, original Qwen and Swift weights, native context sizes, thinking, automatic tools, overlay vision, 32,768 default output budget, one active model/request lane, and 315 W running limit are retained. No changes were made to the 5090 profile or shared launcher. No commit or push was made.

#### Fork selection and installed artifacts

[ashalliants NInfer-3090 0.16.0](https://github.com/ashalliants/ninfer-3090/releases/tag/v0.16.0-rtx3090), published October 14, is the selected native Windows runtime. It is the best-supported fit found for these existing 27B models and requirements, not a proven universal speed winner against every source-built fork. Don-Chad's latest published release was 0.6.1 (August 25); hidoba focuses on Qwen3.6-35B-A3B and had no published release; iamwavecut/ninfer-all had no published release package. KVMem's available Windows branch changes history selection and rejects DFlash/overlay vision, so it is not a compatible replacement for these presets.

The Windows archive was verified against its release SHA256SUMS: `af2bff118dbf1193a8c6bc581223aad1fb783c7a3cfc49a57837a41435dc6160`. Installation is separate at `runtimes/ninfer-rtx3090-windows-0.16.0/ninfer-rtx3090-windows-x64-0.16.0-rtx3090/`. Version 0.12.0 remains installed for rollback. `runtimes/runtimes.json` records the new URL and hash. Hardware remains Ryzen 5950X, 32 GiB RAM, RTX 3090 24 GB/WDDM, driver 617.14. Normal desktop occupancy was about 0.85-1.1 GiB when unloaded. Tests ran at the existing 315 W setting; helpers restored the captured 350 W after each batch. No clock tuning was performed.

#### Selected configuration

| Presets | Speculation | Prefill chunk | KV | Host context cache |
| --- | --- | ---: | --- | ---: |
| Qwen and Swift 168K | DFlash2 K7 plus n-gram copy drafting 15, minimum match 12 | 2048 | rk4v4 | 6144 MiB |
| Qwen and Swift 256K | MTP K4; copy drafting off | 4096 | rk4v4 | 6144 MiB |

The removed `--host-state-slots`, `--host-kv-mib`, `--max-shared-prefixes` and `--max-private-continuations` flags were replaced with `--host-context-mib 6144`. `--device-state-slots 0` remains. This fixed Host budget was validated for a single deep conversation; it is not a guarantee for multiple simultaneous long conversations. Disk context storage remains off. Idle unloading after 3600 seconds is retained, so unloading/switching still discards that engine's in-memory cache. Versioned request-log filenames avoid mixing the new v29 schema with the older logs.

Both 168K presets retain 172,032 total tokens; both 256K presets retain 262,144. Reserving the complete default 32K output budget leaves 139,264 or 229,376 input tokens before template overhead. No YaRN or context extension is enabled. Weight precision, load-time Q4 embedding, original output head, FP16 recurrent state, cuBLAS prefill and sampling remain as before.

Why these choices: chunk 4096 was about 7% faster for 20K prefill than 2048, but adding copy drafting to the original weights at 168K/chunk 4096 failed startup reservation, including a repeat after GPU cleanup. Chunk 2048 fits and buys the copy-heavy gain. K5 DFlash was slower than K7 on the refactor fixture. K4 MTP retained a small advantage over K3; K5 on the smaller candidate did not improve over K4. No strong claim is made from small differences within generation spread. `rk4v4` is retained; the fork's published tests report a material perplexity cost from its simulated 2-bit-key alternative, and that alternative is not built into this release.

#### Short-request measurements

Same-machine comparisons used the same 20,182-token synthetic refactor prompt, 512 output tokens, thinking off, seed 42, temperature 1/top-p 0.95/top-k 20, one discarded warmup and three fresh-prefix measured runs per arm. Every measured speed request had zero cached tokens and reached its 512-token cap. Selected configurations were repeated in later validation blocks. Fixed seeds do not make text identical across kernels or speculation settings. These are workload-specific measurements, not coding-agent aggregate throughput or answer-quality scores.

| Run label | Median total seconds | Median prefill tok/s | Median decode tok/s (range) |
| --- | ---: | ---: | ---: |
| qwen-old-d7 | 11.859 | 2396 | 148.9 (142.3-155.0) |
| qwen-retained168 | 11.954 | 2365 | 152.7 (146.1-153.8) |
| qwen-old-m4 | 13.047 | 2388 | 112.2 (107.5-123.9) |
| qwen-retained256 | 12.391 | 2555 | 114.6 (113.1-124.8) |
| swift-old-d7 | 12.063 | 2380 | 144.1 (139.2-149.7) |
| swift-final168 | 11.922 | 2386 | 153.0 (140.2-153.6) |
| swift-final256 | 12.281 | 2565 | 117.9 (95.9-123.5) |

The selected 168K configurations trade some prefill speed for copying performance; ordinary refactoring is roughly flat against the old presets. The 256K configuration retains the faster chunk. Earlier arm/repeat results, arguments and failures are preserved in the dated logs.

Copy-heavy fixture: a 3,312-token file and an instruction to reproduce it with a change, capped at 512 output tokens, thinking off; warmup discarded and three measured trials. This measures copying the beginning of the file, not successful completion of the requested edit. The separate short reasoning fixture also stopped at 512 thinking tokens and is a throughput probe, not a completed reasoning-task score. Copy drafting is beneficial when text repeats but does not make arbitrary reasoning faster.

| Run label | Median total seconds | Median decode tok/s |
| --- | ---: | ---: |
| qwen-old-copy-confirm | 3.407 | 239.4 |
| qwen-retained168 | 2.672 | 408.5 |
| swift-old-d7 | 3.375 | 243.5 |
| swift-final168 | 2.656 | 409.6 |

#### Quality, long context and production checks

Three thinking-enabled LRU answers from each retained model completed naturally and passed independent eviction, recency, update, capacity and `None`-key eviction checks, plus 43 supplied tests (22 Qwen, 21 Swift; six Swift tests are plain functions rather than unittest cases). This is narrow Python coverage, not a broad coding-quality evaluation. Sequential tool-call/result checks passed. Both the 800x420 number/shape fixture and 1920x1080 code screenshot passed with the full corresponding context allocation.

Each long fixture placed independent random markers at 5%, 50% and 95% of a synthetic repository, requested their exact values, then continued into a detailed refactor. All three markers passed for every selected preset; each response generated at least 1,536 tokens. The tests explicitly requested 2,048 output tokens to reach deeper input than a full 32K-output reservation permits. The complete long refactors were not executed as application benchmarks. A follow-up asked for the markers again and verified reuse of over 90% of the long prefix, with correct retrieval.

| Run label | Prompt tokens | Cold prefill seconds | Output tokens | Decode tok/s | Follow-up cached tokens | Follow-up total seconds |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| qwen-retained168 | 167,707 | 128.56 | 2,048 | 111.3 | 169,754 | 0.687 |
| qwen-retained256 | 249,707 | 227.97 | 2,048 | 72.1 | 251,754 | 1.235 |
| swift-final168 | 167,703 | 128.68 | 2,048 | 108.0 | 169,750 | 0.578 |
| swift-final256 | 249,710 | 228.14 | 2,048 | 75.5 | 251,757 | 1.172 |

For context, the October 2 Swift tests recorded 158.14s cold prefill at about 168K and 308.98s near 250K; the current runs measured 128.68s and 228.14s. These historical comparisons use the same fixture family and 315 W but different random markers, engine/cache settings and (at 168K) prefill chunk; they are not a same-session isolated kernel comparison. Normal desktop activity also affects headroom. Swift's full 256K test had about 1.1 GiB free VRAM and 16 GiB available system RAM during prefill. Startup fit alone is not the validation criterion.

The actual active YAML passed llama-swap validation and production tests through port 8080 for all four IDs: streamed arithmetic/reasoning, exact streamed function-call reconstruction, 20K tool-result prefix reuse, both images, exclusive model switching, unload and reload. Exactly one engine remained after each switch; tests cleaned up the router and engines. Combined near-limit text-plus-image input, video, 32K generation at near-limit input, concurrent requests and persistent disk-cache recovery were not evaluated.

#### Smaller Qwen candidate: evaluated, not selected

[WarlaxZ/Qwen3.8-27B-NInfer-3090](https://huggingface.co/WarlaxZ/Qwen3.8-27B-NInfer-3090), revision `d47f2732d369acaec76dc44228f67c72b081df2f`, was downloaded and verified: 18,982,458,624 bytes, SHA256 `7f2a0086a071ee932c66106e1552d118a85cfec8ddef13c67a54cd64abb39706`. It has imatrix-searched mixed integer weights, a native Q6 output head, Q4 embeddings, vision, MTP and DFlash2. It loaded with more headroom and passed its 168K long retrieval/cache test. Its ordinary refactor speed was similar; its advertised lower quantization error is a publisher measurement, not a local accuracy finding.

One of its three generated LRU implementations failed eviction of a `None` key; two passed. This does not establish a statistical quality regression, but the candidate was not promoted over the verified existing artifact. Its planned 256K long validation was therefore skipped. A separate 256K DFlash2/chunk 2048 startup attempt failed reservation (6,368,699,392 required versus 5,734,027,264 available), so it did not remove the full-context MTP tradeoff on this desktop.

Because the candidate's original filename collides with the active Qwen file, it remains under ignored `logs/2026-10-15/candidate-model/qwen3_8_27b.ninfer`; its explicit candidate status/local path is recorded in `models/models.json`. The original Qwen file remains at `models/qwen3_8_27b.ninfer`, and its SHA256 was rechecked against the existing manifest. No original weights were removed or overwritten.

#### Evidence and rollback

Raw requests/responses, runtime logs, release metadata, candidate model metadata, failures, code-check results, all arguments and before/candidate YAML copies are under `profiles/rtx3090-24gb/logs/2026-10-15/`. Local harnesses/plans are under `testing/oct15/`. The labels in the tables map directly to those filenames. The final short/copy tables show the confirmation block, while earlier finalist blocks remain available to inspect spread.

To roll back, stop the server and restore `logs/2026-10-15/before.yaml` over this profile's `llama-swap.yaml`. It already references the preserved 0.12 executable and unchanged model files. The old and new manifest snapshots are in the same dated log directory. No model conversion or re-download is needed for rollback. Run `START.bat` normally to use the selected 0.16 configuration.

### model/quant follow-up and default host cache (2026-10-15)

The user's hard constraint is unchanged context capacity: 172,032 tokens for all 168K presets and 262,144 for all 256K presets. Abliteration is optional. Higher-precision KV is not worth reducing those contexts. The explicit `--host-context-mib 6144` override has been removed from every entry. NInfer 0.16's actual default is 8,192 MiB plus eight native StateImages, resolving to **8.90 GiB** here. It is a pinned system-RAM budget for retained KV, states and transfers, not extra capacity for an active GPU attention cache. No auto-sizing or disk context store was enabled.

#### Selection

**Keep all four original Qwen/Swift presets and add two newer Swift 1.5 Uncensored imatrix quality options:** `swift-1.5-imatrix-168k` and `swift-1.5-imatrix-256k`. The new variant often spends longer thinking, so the original Swift remains available for speed. Its display names identify the variant. This is a local choice from a small workload sample, not a universal model ranking. The new Swift changes both the source checkpoint and quantization, so their individual effects are not isolated.

- Original Qwen and Swift 168K: original weights, DFlash2 K7, copy drafting 15/minimum match 12, prefill chunk 1024.
- Additional imatrix Swift 168K: newer imatrix weights, DFlash2 K7, copy drafting 15/minimum match 12, prefill chunk 4096.
- All 256K entries: MTP K4, copy drafting off, prefill chunk 4096.
- All six: rk4v4 KV, default Host cache, overlay vision, tools, streaming, preserved thinking, 32,768 default output tokens, one active model/request lane, 315 W running limit and 3,600-second idle unload. Context includes input, media, reasoning and output. No context fitting or extrapolation was added.

The new Swift already stores Q4 embeddings and a Q6 output head, so it does not receive the original artifact's load-time `--embedding-q4` override. Its request log names include `imatrix`. Original weight files and the old runtime remain intact. No shared launcher or other hardware profile was changed; no commit or push was made.

#### Artifacts and candidates

[wacomctl672/Swift-1.5-Qwen3.8-27B-Uncensored-ninfer3090](https://huggingface.co/wacomctl672/Swift-1.5-Qwen3.8-27B-Uncensored-ninfer3090), revision `6f8b1244bbcd8ebdb97235d5072816c5e82d2e33`, is stored at `models/swift_1_5_qwen3_8_27b.ninfer` under its original filename. Size: 18,982,457,856 bytes. Verified SHA-256: `4748870ccf2190ee769db4d44e734daa861961d7dfe0d24b6bee14f021baa8a6`. The source is d0xin's abliterated Swift 1.5 checkpoint, with imatrix-assisted conversion and integrated DFlash2, MTP and vision. Its conversion metadata confirms a native 262,144-token maximum. The manifest records the pinned revision, hash and selected status; license/notice files are beside the weights.

The already downloaded WarlaxZ Qwen imatrix artifact was re-evaluated. It ties the original Qwen on the new coding probes and improves the 168K 20K-prompt median by about 4.7%, mainly because its smaller footprint permits chunk 4096 with copy drafting. However, deep-context decoding was slower in its sampled long request, and the previous LRU samples included one failed edge case. These are not proof of a general quality regression, but the evidence does not justify replacing the original Qwen default. The artifact remains verified and unselected in the earlier candidate folder.

Ternary Bonsai 2 is a promising smaller/faster candidate, but its T2/Hadamard runtime support merged in commit `63bab74fce6f089d399a37e56480019d13897856` after the published 0.16 release. That release lacks the converter/format support. No CMake, Ninja, MSVC or CUDA toolkit was found on this machine; the other checked Bonsai-capable NInfer forks had no release packages. It was not downloaded or benchmarked. Flash-Next's supported offload implementation requires roughly 40 GiB available host RAM, beyond this 32 GiB machine. NVFP4/FP8 weight artifacts intended for Blackwell were not treated as Ampere-compatible simply because they use the `.ninfer` suffix.

#### Coding probes and timing

Six specified Python tasks at seeds 42 and 123: interval merging, lexical topological sorting, JSON Merge Patch with independent containers, UTF-8 prefix truncation, sliding-window maxima, and strict SemVer comparison. Outputs were executed against independent behavior checks, including edge cases, with import/dynamic-operation checks and subprocess timeouts. This is narrow behavioral coverage, not HumanEval, a coding-agent evaluation or statistical proof of broad superiority.

The first original-Swift and new-Qwen runs used an 8,192-token cap. Unfinished cases were rerun at the unchanged production allowance of 32,768; later models used 32,768 from the start. The table uses final attempts. Initial capped attempts remain in the logs; they are not counted as additional independent samples. One test-string escaping error was corrected and stored responses were rechecked before final scoring; that correction did not change the score because the affected initial responses contained no final code. Finished responses are not regenerated just to obtain a pass.

| Model/quant | Passed behavioral probes |
| --- | ---: |
| Original Qwen | 11/12 |
| New Qwen imatrix | 11/12 |
| Original Swift 1.5 | 9/12 |
| New Swift 1.5 Uncensored imatrix | 12/12 |

Both Qwen variants failed the same seed-42 version task at the 32K cap. The original Swift's completed interval implementation discarded its input, and one JSON Merge Patch implementation mishandled nested deletion over a non-object target. The original Swift also exhausted 32K tokens on the seed-123 version task. The new Swift passed all twelve probes. Completion latency varies substantially: the new Swift is not faster on every coding task. The selected variant's advantage is the observed behavior checks plus some prefill/headroom improvement, not a blanket reasoning-speed claim.

Short timing: identical 20,182-token refactor fixture, 512 output tokens, thinking off, seed 42, temperature 1/top-p 0.95/top-k 20, one discarded warmup and three measured requests with zero cached tokens. All measurements ran at 315 W. These are complete-request wall times and engine-reported prefill/decode rates; text can differ between quants despite a fixed seed.

| Run | Median total seconds | Prefill tok/s | Decode tok/s (range) |
| --- | ---: | ---: | ---: |
| imatrix-qwen-retry | 11.359 | 2568 | 148.7 (145.3-153.9) |
| imatrix-qwen256-default | 12.125 | 2554 | 119.8 (116.8-127.3) |
| imatrix-swift168 | 11.390 | 2557 | 149.3 (122.6-149.4) |
| imatrix-swift256 | 12.484 | 2561 | 111.5 (111.1-121.9) |
| original-qwen-retry | 11.922 | 2364 | 153.0 (147.8-154.3) |
| original-swift-default | 11.844 | 2382 | 152.8 (140.1-153.9) |

The new Swift 168K median is about 4% lower than the original in this fixture. Its 256K short-request speed is roughly unchanged against the earlier 0.16 original-Swift block, within generation spread. Copy-heavy generation did not establish another general improvement. The earlier large 0.12-to-0.16 copy-drafting gain must not be attributed again to this model change.

#### Full-context and feature validation

The selected new Swift passed simple vision, a code screenshot, streamed arithmetic/reasoning, streamed tool arguments and a 20K tool-result cache round trip at each configured capacity. Long prompts contain independent random markers at 5%, 50% and 95%, followed by substantial generation and a follow-up that must retrieve the markers and reuse more than 90% of the prefix. All selected checks passed. The 256K candidate was pushed to about 260K input, close to the 262,144-token ceiling after output and follow-up overhead.

| Run | Prompt tokens | Cold prefill seconds | Output tokens | Decode tok/s | Cached follow-up tokens |
| --- | ---: | ---: | ---: | ---: | ---: |
| imatrix-qwen256-default | 249,711 | 228.06 | 2,048 | 63.1 | 251,758 |
| imatrix-swift168 | 167,708 | 122.19 | 1,546 | 91.3 | 169,253 |
| imatrix-swift256 | 259,702 | 242.50 | 1,631 | 64.0 | 261,332 |
| original-swift256-default | 249,703 | 227.38 | 2,048 | 68.6 | 251,750 |

The new Swift 168K response stopped naturally after 1,546 tokens, exceeding the predeclared 1,536-token sustained-output threshold; it was not padded or retried to reach 2,048. Its prefill was about 122 seconds, versus roughly 129 seconds in the earlier original-Swift 168K block. Different output lengths prevent using those total request times as an equal-output comparison. The 260K-input run must not be compared directly with the original's 250K-input wall time as a speed ratio. Long generated refactors were not executed as application benchmarks.

The exact Qwen imatrix 168K artifact/settings already passed the earlier same-day long/vision/tool checks; that evidence was reused rather than repeating them solely for a larger Host budget. Its new default-cache 256K run passed retrieval, 2,048-token generation and cached follow-up. The original Swift 256K default-cache run also passed. During these long runs the newer Swift had about 1.6 GiB free VRAM versus about 0.9 GiB for the original, subject to desktop occupancy.

Initial original-Qwen startup missed VRAM reservation by about 40 MiB, and the first imatrix-Qwen start failed to pin the default host arena. Both loaded on later retries after cleanup; subsequent tests used a ten-second cleanup interval and the default cache. No smaller context or host-cache override was substituted. Production startup then twice failed the original Qwen 168K reservation by about 20 MiB. Both original 168K entries were changed from prefill chunk 2048 to 1024 for workspace headroom; context, speculation and KV precision are unchanged. The timing table above measures the earlier chunk-2048 originals, not this final adjustment, and prompt ingestion may be slower. Final production validation used the actual selected YAML through llama-swap: all six routes, tools, both image fixtures, exclusive switching, unload and reload passed. Test processes were cleaned up and the helper restored the captured 350 W limit.

Higher-precision `rk8v4` failed startup at full 168K with DFlash2 on both original and smaller Qwen weights, and at full 256K/MTP4/chunk 4096 on the smaller weights. The last requested 8,232,719,872 bytes of runtime capacity with 8,006,926,336 available. Further workspace tradeoffs were not pursued, per the user's instruction to drop the idea if it does not fit. This does not claim that every possible slower/reconfigured rk8v4 setup is impossible. No context was shortened; rk4v4 remains selected.

Combined near-limit text plus images, video, concurrent requests and 32K generation after a near-limit input were not evaluated. The long tests explicitly request up to 2,048 output tokens; they do not imply that 260K input plus 32K output can fit a 262,144-token window.

#### Evidence and rollback

New evidence, failure logs, metadata, raw prompts/responses, final suite results, the default-cache original YAML and selected YAML are under `logs/2026-10-15/model-refresh/`; harnesses are under `testing/refresh/`. Earlier reused evidence stays in the parent dated directory. `summary.json` and the run labels above map to the raw files.

To restore the original four presets while retaining the requested default host cache, stop the server and copy `logs/2026-10-15/model-refresh/host-default-originals.yaml` over this profile's `llama-swap.yaml`. Original weights are still in their original paths, so no model download or file replacement is needed. The earlier `before.yaml` in this follow-up folder also restores the 6 GiB override, if a full pre-follow-up rollback is wanted. Run `START.bat` normally to use the selected configuration.

### WarlaxZ higher-precision speed/context presets (2026-10-16)

The new WarlaxZ presets prioritize useful speed/context pairs while retaining higher-precision KV. The user set a 160K minimum for the smaller preset, requested 256K for the other, prioritized DFlash2 where worthwhile, and explicitly asked to compare MTP, INT8, and rk8v4 alternatives. cuBLAS stays enabled: a small coding sample was insufficient evidence to justify disabling it for general intelligence. All six existing presets remain available.

#### Selected configuration

| Model ID | Context | KV | Backend | Draft | Prefill chunk | cuBLAS | CUDA graphs | Host cache |
| --- | ---: | --- | --- | ---: | ---: | --- | --- | --- |
| `qwen3.8-27b-warlax-168k` | 172,032 | `rk8v4` | dflash2 | 7 | 2048 | on | off | default |
| `qwen3.8-27b-warlax-256k` | 262,144 | `rk8v4` | mtp | 4 | 1280 | on | on | 8192 MiB |

Both use native Windows NInfer `0.16.0-rtx3090+fa134c1bf`, one active lane, zero extra device state slots, overlay vision, tools, streaming, preserved thinking, a 32,768-token default output allowance, and exclusive switching. Context includes input, media, thinking and output. No context fitting, extrapolation, CPU offload, changed weight quantization, or disk cache was added. Copy drafting remains off. Sampling stays temperature 1, top-p .95, top-k 20, min-p 0 and presence penalty 0. Requests can explicitly disable thinking. The runtime enables it by default.

The pinned WarlaxZ revision remains `d47f2732d369acaec76dc44228f67c72b081df2f`, 18,982,458,624 bytes, SHA-256 `7f2a0086a071ee932c66106e1552d118a85cfec8ddef13c67a54cd64abb39706`. Its local path remains `profiles/rtx3090-24gb/logs/2026-10-15/candidate-model/qwen3_8_27b.ninfer`, recorded in the shared manifest. This preserves its original filename despite the collision with the original Qwen artifact in `models/`; neither original was replaced.

#### Measurement method and limitations

Timings used the unchanged 350 W GPU cap and normal desktop applications. A direct attempt to apply 315 W lacked permission, so it was not applied. The launcher's existing 315 W profile is unchanged; its absolute speeds may differ. All within-session speed comparisons used the same 350 W cap. Startup free VRAM varies with desktop occupancy. During the final 256K/rk8v4 prefill, nvidia-smi reported only 188 MiB free; this is a very tight full-window allocation, not abundant desktop headroom. The follow-up reused 258,663 tokens but re-prefilled 2,080 tokens, including the generated tail. Allocation failures, host pin failures and interrupted tests are retained separately.

The cold short timing fixture contains 20,182 input tokens and requests 512 output tokens with thinking off. Each block has a discarded warmup and three measured requests. Copy probes use 3,312 input tokens and 512 output tokens; thinking-throughput probes use 89 input tokens and a 512-token cap. Those truncated thinking probes measure throughput, not answer correctness. Comparison prompts/seeds/sampling/budgets are held fixed; small run tags isolate fresh input. Different backend/precision/prefill settings can generate different text and acceptance rates even with the same seed. Finalist speed blocks were repeated after the sweep, in reverse backend order relative to the original matched block.

| Configuration | Median request seconds | Prefill tok/s | Refactor decode tok/s | Copy decode tok/s | Thinking tok/s |
| --- | ---: | ---: | ---: | ---: | ---: |
| `quality160-rk8-df-native` | 16.625 | 1522 | 154 | — | — |
| `quality160-rk8-df-blas` | 13.032 | 2100 | 151 | — | — |
| `compare160-rk8-df7-c768-blas` | 13.531 | 2007 | 145 | 268 | 98 |
| `compare160-rk8-mtp4-c768-blas` | 14.141 | 2027 | 123 | 176 | 74 |
| `fit200-rk8-mtp4-c4096-blas` | 11.516 | 2732 | 125 | 178 | 75 |
| `fit168-int8-mtp4-c4096-blas` | 11.469 | 2723 | 127 | 177 | 84 |
| `fit168-rk8-df7-c2048-blas-nographs` | 11.516 | 2512 | 149 | 255 | 88 |
| `fit168-rk8-df7-c4096-blas-nographs` | 10.953 | 2711 | 146 | 253 | 89 |
| `fit184-rk8-df7-c1024-blas-nographs` | 13.063 | 2112 | 146 | 257 | 88 |
| `compare168-rk8-df5-c512-blas` | — | — | — | 217 | 98 |
| `fit256-rk8-mtp4-c1280-blas-host8` | 12.563 | 2415 | 123 | — | — |
| `final168-rk8-df7-c2048-nographs` | 11.484 | 2516 | 149 | — | — |
| `final256-rk8-mtp4-c1280-host8` | 12.594 | 2407 | 123 | — | — |

At matched 160K/rk8v4/cuBLAS/chunk768, prefill was nearly equal. DFlash2 was substantially faster on short-context copying and thinking-token throughput. At roughly 159K actual history, its sampled long-request decode was about 103 tok/s versus MTP's 97 tok/s: the advantage narrowed with depth. Those long responses had different lengths and content, so their total wall times are not a controlled equal-output speed ratio. MTP's main prefill advantage comes from fitting a larger chunk; it also permits 200K rk8v4/chunk4096 and 168K INT8/chunk4096. INT8 is a fidelity option, not a demonstrated broad intelligence gain. DFlash2 was retained for the faster-generation preset under the user's preference.

CUDA graphs off was the important DFlash2 memory trade: 168K/rk8v4/cuBLAS/K7 failed with graphs on at chunks 1024, 512 and 256, but loaded with graphs off. Chunk4096 then gave only about 0.57 s better total short-request latency than chunk2048 and left only about 158 MiB free at its startup; chunk2048 was selected and passed final feature/long-context/reload verification. Larger context 184K with chunk1024 also loaded but was slower in prefill. K5 with graphs on fits 168K/chunk512; K3 was slower, and K5 did not establish a better balanced trade.

256K DFlash2/rk4v4 failed reservation even at native chunks 512 and 256. 256K MTP/rk8v4/chunk4096 failed with or without graphs; chunk2048 with graphs missed reservation by about 57 MiB. MTP3 saved too little to fix it. A chunk1024 GPU fit first failed default host-cache pinning, then worked with 6 GiB Host. An explicit 8 GiB Host worked at chunks1024 and1280; chunk1536 with 8 GiB failed host pinning. Host retention budget is separate from active GPU context capacity. The selected full-window profile therefore keeps rk8v4 with chunk1280 and 8 GiB Host, rather than reducing precision to rk4v4.

#### Coding and final feature coverage

Before the user redirected the work toward speed/context at fixed precision, the six-task/two-seed suite scored 12/12 for 160K rk8v4/DFlash2/native prefill and 11/12 with cuBLAS. The latter used 32K thinking tokens without final code on seed-42 SemVer. These are small, correlated workload samples, not a quantified intelligence difference or a general cuBLAS regression. The initial 256K/rk4v4/MTP coding block was explicitly interrupted after two completed passing probes when the user changed priority; it is not counted as a complete suite or a model failure. No 12/12 claim is made for the final configurations.

| Final preset | Long input tokens | Long output tokens | Cold prefill seconds | Decode tok/s | Follow-up cached tokens | LRU edge-case result |
| --- | ---: | ---: | ---: | ---: | ---: | --- |
| `qwen3.8-27b-warlax-168k` | 166,685 | 2,048 | 117.45 | 114.1 | 168,732 | 1/1 |
| `qwen3.8-27b-warlax-256k` | 258,672 | 2,048 | 232.59 | 80.3 | 258,663 | 1/1 |

Both final configurations passed randomized-marker retrieval at 5%, 50% and 95% depth, at least 1,536 tokens of sustained output, a cached follow-up reusing more than 90% of the prefix, streamed reasoning, exact streamed tool arguments, a 20K tool-result cache round trip, a simple image, and a 1080p code screenshot. The LRU implementation is executed against None-key eviction/update cases and 300-action randomized sequences at several capacities. Generated code is screened for imports/dynamic operations and run in a timed subprocess. Production checks used the actual new YAML IDs through port8080, verified one engine after each exclusive switch, unloaded, and reloaded the smaller preset. Temporary test engines/router were cleaned up.

No full-context video, combined near-limit text-plus-image, multi-request concurrency, persistent disk-cache recovery, or 32K generation after a near-limit input was tested. A 32K output allowance does not add 32K beyond the stated context capacity.

#### Evidence and rollback

Arguments, raw requests/responses, runtime logs, failure phases, model hash, hardware inventory, `summary.json`, `selection.json`, `selected.yaml`, and `production-check.json` are under `profiles/rtx3090-24gb/logs/2026-10-16/warlax-tuning/`. Harnesses/plans are under `testing/tune-oct16/`. The selected rows and labels map directly to their evidence files.

To roll back only these additions, stop the server and restore `before.yaml` to this profile's `llama-swap.yaml` and `before-models.json` to `models/models.json`. The pre-run notes, runtime manifest, launcher, and hardware snapshot are also retained there. Existing weights and all previous six IDs remain intact. No shared launcher, power profile, other hardware profile, runtime package, commit or push was changed. Run `START.bat` normally.

### WarlaxZ rk4v4 speed presets (2026-10-19)

This supersedes the October 16 WarlaxZ selection above. The user selected rk4v4 for both profiles, DFlash2 at 168K and MTP at 256K, default host cache for both, and mostly shared settings. The user subsequently allowed small quality trades when speed gains are substantial. The other six presets, launcher, power configuration, model weights and manifests were preserved.

Both use native Windows NInfer 0.16.0, the same verified WarlaxZ artifact/revision/hash recorded above, rk4v4 KV, prefill chunk 4096, CUDA graphs enabled, cuBLAS prefill enabled, FP16 GDN state, overlay vision, preserved thinking, one active lane, no extra device state slots, default host context cache and identical sampling/output settings. No additional embedding/output-head requantization, MLP A8 decode, reasoning-loop intervention or thinking-budget cap was enabled. The artifact itself already has quantized embeddings/output head; those bytes remain unchanged. The runtime-default prefill activation route is unchanged.

cuBLAS is an explicitly accepted speed/precision trade, not a lossless optimization. The pinned runtime documents coarser prefill scaling and a small perplexity increase; the local speed comparison below supports retaining it under the revised preference. FP16 GDN state has no measurable loss in the runtime report, but that is not a mathematical identity or a broad quality guarantee. CUDA graphs and verified drafting add no intentional precision reduction. Changing kernels/draft widths can change continuations. [Runtime evidence](https://github.com/ashalliants/ninfer-3090/blob/v0.16.0-rtx3090/docs/performance.md).

| Preset | Speculation | N-gram copy | 20K prefill tok/s | 20K decode tok/s | Minimum sampled free VRAM | Default host allocation |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| WarlaxZ 168K | dflash2 / 7 | 15 | 2700 | 155 | 1571 MiB | 8.90 GiB |
| WarlaxZ 256K | mtp / 4 | 0 | 2705 | 126 | 1785 MiB | 8.58 GiB |

Memory is nvidia-smi sampled every two seconds during selected direct-engine tests (speed, coding and near-limit requests, plus images/tools at 168K) and actual-router image checks for both. The minima cover these sampled phases; they are not continuous measurements of every allocation. This is observed headroom under this desktop load, not a guaranteed bound for other applications or every workload. Default host allocation is backend-dependent; no --host-context-mib override remains in any active preset.

All benchmarks used the actual unchanged 350 W cap and normal desktop load. The profile launcher still requests 315 W; absolute speeds at that cap may differ. Timing fixtures used temperature 1, top-p .95, top-k 20, min-p 0, seed 42 and unique prefixes. Each speed/mixed series discards its warmup and reports the median of three measured requests. Speed fixture: 20,182 input tokens and 512 output tokens, no cached input. Mixed copying/thinking/fresh-code probes cap at 512 output tokens and measure throughput only, not completed task correctness. Fixed seeds do not ensure identical text across configurations.

| Candidate | Prefill chunk | 20K prefill tok/s | 20K decode tok/s | Median total seconds | Copy tok/s | Thinking tok/s | Fresh code tok/s |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| draft168-k5 | 4096 | - | - | - | 214 | 96 | 140 |
| draft168-k7-ng15 | 4096 | - | - | - | 430 | 94 | 140 |
| draft168-k9 | 4096 | - | - | - | 277 | 75 | 131 |
| draft256-k3 | 4096 | - | - | - | 155 | 80 | 108 |
| draft256-k5 | 4096 | - | - | - | 198 | 78 | 109 |
| fast168-c4096 | 4096 | 2706 | 159 | 10.73 | 264 | 98 | - |
| fast168-c8192 | 8192 | 2794 | 141 | 10.88 | 265 | 99 | - |
| fast256-c4096 | 4096 | 2711 | 125 | 11.58 | 178 | 76 | - |
| fast256-c8192 | 8192 | 2780 | 126 | 11.31 | 178 | 76 | - |
| final168 | 4096 | 2700 | 155 | 10.81 | - | - | - |
| final256 | 4096 | 2699 | 120 | 11.86 | - | - | - |
| final256-k4 | 4096 | 2705 | 126 | 11.52 | 178 | 76 | 108 |
| native168-c2048 | 2048 | 1516 | 157 | 16.56 | - | - | - |
| native168-c4096 | 4096 | 1440 | 157 | 17.33 | - | - | - |
| native168-c8192 | 8192 | 1449 | 158 | 17.19 | - | - | - |
| native256-c2048 | 2048 | 1529 | 124 | 17.38 | - | - | - |

Native-path tests omit cuBLAS and use FP32 GDN state; fast tests use cuBLAS and FP16 GDN state. The paired configurations therefore measure the combined setting change, not a perfectly isolated attribution. Chunk 8192 gave small prefill gains with more workspace, and 168K refactor decode slowed. Chunk 4096 was retained for both. DFlash2 K5 lost copying speed; K9 lost thinking/fresh-code throughput. K7 plus verified n-gram copying gave a large copy gain with a small thinking-throughput cost. MTP K5 improved copying and had similar/slightly better short thinking throughput, but K4 was faster on the 20K refactor and was retained for balanced use at 256K. Fresh-code throughput was nearly equal. K3 was slower copying. K4/K5 were also checked on the exact same near-limit input; output continuations differed, so their decode comparison is indicative rather than an equal-output timing proof. These are workload-specific choices, not proof of a globally optimal configuration.

#### Final validation

- 168K: 166,680 fresh input tokens + 2,048 generated; prefill 115.01 s, sustained decode 100.1 tok/s. Three markers retrieved at 5/50/95% depth. Follow-up reused 168,727 of 168,751 input tokens and retrieved all markers. LRU randomized/edge-case checks passed.
- 256K: 258,669 fresh input tokens + 2,048 generated; prefill 229.99 s, sustained decode 72.9 tok/s. Three markers retrieved at 5/50/95% depth. Follow-up reused 260,716 of 260,741 input tokens and retrieved all markers. LRU randomized/edge-case checks passed.
- Both passed arithmetic, preserved/streamed reasoning, two image checks, streamed tool calls and 20K tool-history prefix reuse. Actual active YAML passed llama-swap validation, exclusive switching, both profiles' route/image tests, unload and reload. These narrow checks do not establish broad intelligence equivalence to rk8v4.

Full arguments, requests/responses, candidate failures (if any), summary.json, selection.json, per-profile GPU samples and production-check.json are local under logs/2026-10-19/rk4-speed/. Test harnesses are under testing/rk4-oct19/. Roll back only these two presets using before.yaml; do not overwrite subsequent unrelated edits. Before-OPTIMIZATION.md preserves the earlier notes.

### Superseded 27B profiles and local artifacts removed (2026-10-19)

At the user's request, this RTX 3090 profile now exposes only qwen3.8-27b-168k (Qwen3.8 27B 168K) and qwen3.8-27b-256k (Qwen3.8 27B 256K), restoring the original IDs and display names. Their tested WarlaxZ inference settings are unchanged. Older benchmark logs use the temporary WarlaxZ IDs. The six previous Qwen/Swift presets and their router memberships were removed.

The retained WarlaxZ artifact was verified again against SHA256 7f2a0086a071ee932c66106e1552d118a85cfec8ddef13c67a54cd64abb39706, moved from the dated candidate-model folder into models/qwen3_8_27b.ninfer, and both commands were updated. The model catalog records only its source, revision, original filename, size and hash; preset selection remains in the profile YAML. Its license, model card and artifact manifest were copied beside the model with filename prefixes.

Deleted from this machine and removed from the shared catalogs: the neroued Qwen3.8-27B model, hamixdd Swift 1.5 model, wacomctl672 Swift imatrix model and associated local sidecars, plus NInfer 0.12.0-rtx3090. This reclaimed 58.02 GiB. NInfer 0.16.0-rtx3090 and llama-swap v260 remain installed. The two model entries and NInfer 0.9.1 entry used by the separate RTX 5090 profile remain in the shared catalogs; those artifacts were not installed on this PC. The RTX 5090 profile is unchanged.

Configuration/catalog backups, verified retained hash, deleted-file inventory and cleanup-result.json are under logs/2026-10-19/cleanup/. Earlier binary rollback instructions are historical: removed model/runtime files must be downloaded again if those old configurations are restored. Benchmark evidence and small historical metadata/logs were retained. Production-check.json in the cleanup folder records validation of the final two-preset configuration and model path.

### Standard Swift 1.5 restored (2026-10-19)

The regular hamixdd/Swift-1.5-Qwen3.8-27B-W4A16-RTX3090-NInfer-v3 artifact was restored from revision 67a485e4afc1b83471bceba14637766b117a652e under its original filename models/Swift-1.5-Qwen3.8-27b.ninfer. Size: 20,437,521,664 bytes; verified SHA256: 7a8d0c2f73126e12cadf27dc79bbd6da7f72a0130f4346e1cfec7328cc9783d2. This conversion comes from the standard ukisai Swift 1.5 checkpoint, not an abliterated variant. Pinned license, model card and conversion metadata are beside the model.

Final scope: restore one Swift preset only, swift-1.5-256k, displayed as Swift 1.5 27B 256K. The user rejected additional embedding quantization and chose MTP for Swift; a second Swift 168K/MTP entry was unnecessary. The existing qwen3.8-27b-168k and qwen3.8-27b-256k entries and tuned inference settings are unchanged. The model catalog has only the five artifact fields (source, revision, filename, size, hash); runtime catalog, launcher and power settings are unchanged.

The selected Swift preset matches Qwen 256K except for model identity and prefill chunk 1024 instead of 4096: native 262,144 context/KV capacity, rk4v4, MTP K4 with proposal head, CUDA graphs, cuBLAS prefill, FP16 GDN state, default host cache (8.58 GiB observed), one active lane, no extra device state slots, overlay vision, preserved thinking and the same sampling/32K default output allowance. The stored embeddings and output head are q8_g32_fp16; no additional embedding or output-head requantization is enabled.

#### Why the chunk differs

An exact Swift copy of Qwen 256K (chunk 4096) loaded and passed the short tool/image checks, but left only 382 MiB minimum sampled VRAM. Chunk 2048 left 416 MiB in its run; chunk 1024 was selected to improve headroom while retaining cuBLAS and CUDA graphs. The different runs had normal desktop variability. The cuBLAS-off/chunk2048 alternative gave about 1.5K prefill tok/s versus about 2.1K with cuBLAS/chunk1024, for only a modest headroom increase, so the faster route remains under the user preference allowing substantial speed benefits. cuBLAS still has its documented small numerical quality trade; the new prohibition concerns embedding requantization.

Initial Swift 168K/DFlash2 at the unchanged Qwen settings failed GPU reservation. Smaller workspaces and draft windows were explored; some failed to pin the default host arena. Q4 embedding overrides were tested before the user rejected that tradeoff; none was selected. DFlash testing was then stopped when the user chose MTP and a single 256K Swift preset. Interrupted superseded trials are not model-quality failures. During one loaded run WMI reported about 14 GiB free physical RAM but only 0.54 GiB free virtual/commit allowance; pinning failures were recorded separately from GPU reservation failures, without attributing every failure solely to VRAM. No Windows memory settings were changed.

#### Final measurements and validation

- 20K fixture: median prefill 2154 tok/s, decode 125 tok/s, total 13.52 s. 20,182 uncached input tokens plus 512 output tokens; one warmup discarded and three measured runs, seed 42 and temperature 1/top-p .95/top-k20/min-p0.
- Near full context: 258,669 fresh input + 2,048 output tokens. Prefill 258.49 s; sustained decode 73.4 tok/s. Correct marker retrieval at 5/50/95 percent depth. Follow-up retrieved all markers and reused 260,716/260,741 input tokens.
- Minimum sampled free VRAM: 692 MiB across final direct tests and actual-router image checks. Sampling was every two seconds. This is observed headroom under the current desktop load, not a guaranteed lower bound; it is smaller than the Qwen presets' measured headroom.
- LRU behavioral coding check: 1/1. Streaming/reasoning, tool calls, image fixtures and prefix reuse passed. Actual active YAML passed all three routes, exclusive Qwen/Swift switching, unload and reload. These are compatibility and narrow task checks, not a general intelligence benchmark.
- Hardware/runtime: RTX 3090 24GB, unchanged actual 350W, NInfer 0.16.0-rtx3090, llama-swap v260. The launcher still requests 315W; its absolute speeds may differ. Different models/settings may produce different text despite fixed seeds.

Complete arguments, responses, GPU samples, failures, chosen.json, summary.json, production-check.json and pre-restore configuration/catalog/notes backups are local under logs/2026-10-19/swift-restore/. Harnesses are under testing/swift-restore-oct19/. Earlier cleanup statements describe the state before Swift was restored.

#### Host-cache startup fallback (2026-10-19)

All three RTX 3090 presets now launch through scripts/Start-NInfer-3090.ps1. The wrapper preserves the original arguments on the first attempt. Only a pre-listening nonzero exit containing cudaMallocHost failed triggers fallback: default/supplied budget, then 8192, 6144, 4096, 2048, 0 MiB. Explicit sizes skip equal/larger rungs; explicit auto sizing is not overridden. Active context capacity, KV precision, speculation, sampling and model files are unchanged. A reduced host budget affects retained history caching; zero disables that tier. The reduced budget is local to that process load and is not persisted to YAML; each new load starts with the original configured budget. This wrapper targets the RTX 3090 NInfer 0.16 runtime only. The RTX 5090 profile uses NInfer 0.9.1 with different cache arguments and does not use this wrapper.

The wrapper remains a direct router child throughout startup/retries and owns the engine underneath it, so the existing configured-executable power monitor follows its lifetime. Windows taskkill /t on unload stops both wrapper and engine. Native stdout/stderr are forwarded to router logs, including the fallback budget. Router health checks remain pending across retry attempts within the existing 300-second startup timeout.

Verification: native fake-engine tests exercised the full ladder, supplied budgets, disabled cache, unrelated errors and post-listening failure; only pin failures before listening retried, exit codes propagated, active-context arguments retained. A real 168K request failed default host pinning and recovered at 6144 MiB (before the user added the 8192 rung); API request succeeded. Startup power stayed 350 W, loaded power 315 W, manual unload restored 350 W with no engine remaining. Additional final-ladder live results are retained under logs/host-fallback-*/.

Final-ladder live verification: default 8.90 GiB pinning failed, the 8192 MiB retry loaded successfully, and the original request returned HTTP 200. Switching to the 256K model also passed. Killing the loaded router removed the wrapper/engine and restored 350 W. No test servers were left running.

### Uncensored Swift 1.5 added (2026-10-19)

Two additional presets use wacomctl672/Swift-1.5-Qwen3.8-27B-Uncensored-ninfer3090, pinned revision 6f8b1244bbcd8ebdb97235d5072816c5e82d2e33. Original filename models/swift_1_5_qwen3_8_27b.ninfer, size 18,982,457,856 bytes, verified SHA256 4748870ccf2190ee769db4d44e734daa861961d7dfe0d24b6bee14f021baa8a6. Model card, license, notice and conversion metadata are stored beside the artifact.

swift-1.5-uncensored-168k copies qwen3.8-27b-168k inference settings: 172032 context/KV capacity, rk4v4, DFlash2 K7, proposal head, n-gram K15/min-match12, chunk4096, cuBLAS, FP16 GDN, CUDA graphs and overlay vision. swift-1.5-uncensored-256k copies regular swift-1.5-256k: 262144 context/KV capacity, rk4v4, MTP K4, proposal head, n-grams disabled and chunk1024 (later raised to 4096; see below). Sampling, 32K default output allowance, host-cache fallback wrapper, queue limits and routing membership follow the existing presets. Both direct tests loaded at the default host-cache setting without fallback. Existing three profile blocks are unchanged.

The supplied uncensored conversion stores text/token_embedding as q4_g64_fp16 and text/output_head as q6_g64_fp16; regular Swift stores both at Q8. No additional runtime embedding/head requantization is enabled. These are different supplied artifacts: this work establishes compatibility and narrow functional checks, not broad quality equivalence.

#### Validation

Both passed arithmetic, vision fixture and 1080p code screenshot, streamed reasoning, streamed exact tool arguments, tool-result round trip with over 20K cached tokens, and near-limit retrieval at 5/50/95 percent depth with sustained 2048-token output plus cached follow-up. One warmup discarded and three measured 20K refactor probes per preset; fixed seed42, existing sampling.

- swift-1.5-uncensored-168k: median short-fixture prefill 2720 tok/s, decode 157.3 tok/s, total 10.72s. Near-limit input 166,683, output 2,048, prefill 114.50s, decode 119.0 tok/s. Minimum sampled free VRAM 1449 MiB.
- swift-1.5-uncensored-256k: median short-fixture prefill 2138 tok/s, decode 127.9 tok/s, total 13.47s. Near-limit input 258,669, output 2,048, prefill 258.96s, decode 71.1 tok/s. Minimum sampled free VRAM 2026 MiB.

Production YAML validated as five models. Actual-router checks passed Qwen168K -> uncensored168K -> uncensored256K -> regular Swift256K, with vision/tools/streaming and exactly one backend after each switch; unload and Qwen168K reload passed. Temporary router/engines were stopped. Direct tests used the unchanged observed 350W limit; no power settings were changed. Timings vary with workload and power limits. Full 32K output at near-limit input, video, combined near-limit images/text, concurrency and broad coding quality were not tested. Context includes input plus reasoning/output.

Evidence, arguments, raw requests/responses, GPU samples, hash, summary.json, production-check.json and configuration/catalog backups are under logs/2026-10-19/swift-uncensored/. Harnesses are under testing/swift-uncensored-oct19/. Rollback: remove only these two YAML entries and routing memberships and their model catalog record; preserve any later unrelated edits. Existing weights remain intact. Runtime, launcher, other hardware profile and power configuration unchanged. No commit or push.

### Uncensored Swift 256K prefill chunk 4096 (2026-10-19)

swift-1.5-uncensored-256k now uses prefill chunk 4096 instead of 1024; all other arguments are unchanged. Chunk 1024 was copied from regular Swift 256K, whose Q8 embeddings/output head leave little VRAM. The uncensored artifact's Q4 embeddings/Q6 head match the size of the Qwen artifact, which already runs 256K at chunk 4096. The user fixed MTP K4, DFlash2 K7 with n-gram 15/min-match 12, and no chunk above 4096, so the 168K uncensored preset (already at those settings and chunk 4096) was not retuned.

Same-session comparison, 350 W actual limit, 20,182-token fixture, one warmup discarded, median of three:

| Chunk | 20K prefill tok/s | 20K decode tok/s | Median total s | Copy / reasoning / fresh-code tok/s | Minimum sampled free VRAM |
| ---: | ---: | ---: | ---: | --- | ---: |
| 1024 | 2141 | 127 | 13.5 | 177 / 91 / 129 | 2396 MiB |
| 4096 | 2729 | 119 | 11.7 | 177 / 91 / 129 | 2042 MiB |

Near-limit validation at chunk 4096: 258,664 fresh input + 2,048 output tokens; prefill 232.5 s (was 258.96 s at chunk 1024), sustained decode 71.3 tok/s. Markers at 5/50/95 percent retrieved; follow-up reused 260,711 of 260,736 tokens and retrieved all markers. Vision fixtures passed. Minimum sampled free VRAM across the long run 1553 MiB. The 20K refactor decode difference is within prior run-to-run spread; mixed-workload decode was identical.

Evidence is under logs/2026-10-19/uncensored-tune/ (before.yaml, before-OPTIMIZATION.md, summary.json, per-trial arguments/requests/responses/GPU samples). Harness: testing/tune-uncensored-oct19/. Rollback: set this preset's --prefill-chunk back to 1024.

Remaining chunk-1024 presets are VRAM-bound: regular swift-1.5-168k failed startup at chunk 4096 (5.20 GB runtime reservation requested, 4.54 GB available; logs/2026-10-19/swift-q4-dflash/graphs-c4096-stdout.log), and regular swift-1.5-256k had only 382-416 MiB free at chunks 4096/2048.

### Regular Swift 1.5 168K: Q4 embeddings and chunk retest (2026-10-19)

swift-1.5-168k (Swift 1.5 27B 168K) uses the regular Swift artifact with DFlash2 K7, n-gram 15/min-match 12, chunk 1024, rk4v4 and the load-time --embedding-q4 override. The user approved Q4 embeddings for this preset only, because DFlash2 at 168K does not otherwise fit; the earlier "rejected embedding quantization" statement applies to regular Swift 256K, which keeps Q8 embeddings. The output head stays Q8 (DFlash2 is incompatible with head requantization). Evidence for its addition is under logs/2026-10-19/swift-q4-dflash/. "(Q4 embeddings)" was removed from its display name.

Chunk retest, same session, idle desktop (~1.0-1.1 GiB used by Windows/apps), runtime reservation required vs available:

| Chunk | Result | 20K prefill tok/s | 20K decode tok/s | Copy / reasoning / code tok/s | Minimum sampled free VRAM |
| ---: | --- | ---: | ---: | --- | ---: |
| 1024 | loads | 2092 | 152 | 428 / 100 / 148 | 1226 MiB |
| 2048 | loaded once (854 MiB startup free), then failed the next load: 4.93 GB required, 4.87 GB available | 2513 | 160 | 432 / 100 / 141 | 976 MiB |
| 3072 | failed: 5.07 GB required, 4.91 GB available | - | - | - | - |
| 4096 | failed: 5.20 GB required, 4.94 GB available | - | - | - | - |

Chunk 2048 would give about 20 percent faster prefill but sits within desktop VRAM variance and can fail to start, so chunk 1024 is retained. Evidence: logs/2026-10-19/uncensored-tune/s168-q4-*.

### Regular Swift 1.5 256K prefill chunk 2048 (2026-10-19)

swift-1.5-256k now uses prefill chunk 2048 instead of 1024 (Q8 embeddings/head unchanged, MTP K4). Each candidate was loaded twice in a row; both loads succeeded for 2048 and 4096.

| Chunk | 20K prefill tok/s | 20K decode tok/s | Startup free VRAM | Minimum sampled free VRAM |
| ---: | ---: | ---: | ---: | ---: |
| 1024 (earlier run) | 2154 | 125 | - | 692 MiB |
| 2048 | 2549 | 123 | ~368 MiB | 498 MiB |
| 4096 | 2725 | 131 | 172-250 MiB | 264 MiB |

Chunk 4096 leaves too little room for desktop GPU use and was not selected. Chunk 2048 near-limit validation: 258,668 input + 2,048 output tokens, prefill 236.5 s (was 258.49 s), decode 69.3 tok/s, markers at 5/50/95 percent retrieved, follow-up reused 260,715 tokens, vision passed, minimum sampled free VRAM 461 MiB. This is now the tightest preset; close GPU-heavy desktop apps if it fails to load. Rollback: set its --prefill-chunk back to 1024. Evidence: logs/2026-10-19/uncensored-tune/s256-*.

### Model folder layout (2026-10-19)

Models now live in models/<owner>/<repository>/ (the catalog source) under their original upstream filenames, including sidecars: the earlier `<model>.` prefixes on LICENSE, LICENSE-APACHE-2.0, NOTICE, README.md and artifact-manifest.json were removed; *.ninfer.conversion.json files were already upstream names. Both profile YAMLs, README.md and the [shared optimization guide](../../OPTIMIZATION.md) were updated; file sizes were checked against the pinned upstream listings. Older sections and archived YAML backups above still reference the flat models/ paths; adjust model paths before restoring one.

### Uncensored Swift chat template override (2026-10-19)

Problem: OpenAI-style clients (for example the DeepSeek harness) failed on both uncensored presets with `invalid_prompt ... Unexpected message role`. The uncensored artifact embeds the stock upstream Qwen3.8/Swift template (8952 bytes, identical to d0xin, ukisai and Qwen chat_template.jinja on Hugging Face). That template rejects the `developer` role and any system message after the first ("System message must be at the beginning"). The WarlaxZ Qwen and hamixdd Swift artifacts embed a NInfer-patched variant of the same template that maps `developer` to system, allows later system/developer messages, and handles continue_final_message and tool-only histories.

Fix: both uncensored presets pass `--chat-template ./profiles/rtx3090-24gb/chat-templates/qwen3.8-27b-ninfer.jinja`, the patched template extracted verbatim from the WarlaxZ artifact (identical to hamixdd's apart from line endings). The base Qwen3.8 template is shared by all three models, so prompt formatting is unchanged for system/user/assistant/tool conversations (offline renders identical). Verified live: built-in template reproduced the client error for developer-first, mid-conversation system and developer+tools requests; with the override all three returned correct answers, including a valid tool call. Evidence: logs/2026-10-19/template-fix/; harness testing/template-oct19/. Rollback: remove the --chat-template argument from the two uncensored presets.

### NInfer 0.17.0 upgrade (2026-10-30)

All six existing Qwen3.8/Swift 1.5 presets now use native Windows ashalliants/ninfer-3090 v0.17.0-rtx3090, replacing 0.16.0. Model artifacts, context sizes, sampling, KV precision, speculation, launcher, router and power settings are unchanged. The user requested removing the old installation after the new build passed; automatic approval review blocked recursive deletion (the tool returned only "blocked by policy"). The old 0.16.0 directory remains on disk, unused by the active profile or catalog, pending manual removal. Shared catalog retains the upstream URL for the installed new runtime. Historical measurements above still describe their original versions.

Source: https://github.com/ashalliants/ninfer-3090/releases/tag/v0.17.0-rtx3090. Archive SHA256: 0c230c7a9770aa2c16d7c469abb323202bc9d481ce2df61bfd2c289a858b3154. Archive and all 21 inner manifest files verified. Packaged --version reports `ninfer-serve 0.17.0-rtx3090+80328a085`. This Windows archive had only been built/dependency-checked upstream; it was run and tested locally here.

Matched same-session comparison at the observed unchanged 350 W limit: existing production arguments, 20,182 fresh input tokens, 512 output tokens, thinking off, seed 42, no cache hits, one discarded warmup plus three measured prompts. Model/prompt seeds matched. Order: 0.16 Swift168, 0.16 Qwen256, 0.17 Swift168, 0.17 Qwen256. It was not a fully alternated thermal experiment. All eight generated benchmark responses (including warmups) match exactly between builds.

| Preset | Runtime | Prefill tok/s median | Decode tok/s median | Total seconds median (range) |
| --- | --- | ---: | ---: | --- |
| swift-1.5-168k | 0.16.0 | 2076 | 147.9 | 13.218 (13.032-13.375) |
| swift-1.5-168k | 0.17.0 | 2049 | 146.6 | 13.359 (13.172-13.500) |
| qwen3.8-27b-256k | 0.16.0 | 2668 | 122.6 | 11.750 (11.485-11.875) |
| qwen3.8-27b-256k | 0.17.0 | 2649 | 121.5 | 11.844 (11.578-11.969) |

The approximately 0.7-1.3 percent prefill/decode differences and 0.8-1.1 percent total-time differences do not establish a material performance change. This is a compatibility/fixes upgrade, not a measured single-user speed improvement. No new lossy-prefill, scheduler, model suspend, native router or persistent-store options were enabled.

Direct checks passed on regular Swift168/DFlash2 and Qwen256/MTP: arithmetic, streamed reasoning and tools, exact read_file arguments, 20K tool-result prefix reuse, both visual fixtures (800x420 and 1920x1080 code screenshot), developer-first and mid-conversation system messages, constrained JSON field values, and generated merge_intervals code against independent edge-case assertions. The uncensored artifact additionally passed role/JSON/coding checks through the router with its existing chat-template override.

Near-limit tests on regular Swift (the tightest artifact):

- swift-1.5-168k: 168,226 fresh input + 2,048 output; prefill 137.71 s, decode 91.8 tok/s; minimum sampled free VRAM 1376 MiB. Three depth markers, sustained generation and cached follow-up passed.
- swift-1.5-256k: 258,326 fresh input + 2,048 output; prefill 240.65 s, decode 71.7 tok/s; minimum sampled free VRAM 585 MiB. Three depth markers, sustained generation and cached follow-up passed.

All six presets passed actual llama-swap routing, streaming reasoning/tool reconstruction, 20K cached tool-result follow-ups and both vision fixtures. Exactly one backend remained after each switch; unload and Qwen168 reload passed. Candidate YAML validated before testing; the activated profile validated after promotion. Temporary test router/engines were stopped. Power configuration was not changed.

These are bounded regression probes, not broad coding benchmarks. The near-limit tests use 2,048 output tokens, not the full 32K output budget. Concurrency, video, combined near-limit text+images, and the new opt-in features were not tested. One initial long-test harness request used a stale model ID and got 404; correcting the harness to use the actual preset ID resolved it before the successful runs.

Evidence: `logs/2026-10-30/ninfer017/` (before/candidate YAML, catalog backup, archive verification, arguments, raw requests/responses, GPU samples, summary.json, production-pass.txt and switch/reload evidence). Harnesses: `testing/ninfer017/`. The former 0.16 catalog record and configuration are preserved as text in the ignored run evidence. No commit or push.

### Huihui abliterated Qwen3.8 27B (2026-10-31)

Added `qwen3.8-27b-uncensored-168k` (Qwen3.8 27B Uncensored 168K) and `qwen3.8-27b-uncensored-256k` (Qwen3.8 27B Uncensored 256K), bringing this profile to eight presets. Both join the same exclusive single-GPU swap group, use the existing NInfer 0.17.0 runtime and preserve the one-hour idle unload policy. Existing six presets, model files, runtime, launcher, router, power settings and the other hardware profile were preserved. No commit or push.

Artifact: [WaveCut/Huihui-Qwen3.8-27B-abliterated-NInfer-v3](https://huggingface.co/WaveCut/Huihui-Qwen3.8-27B-abliterated-NInfer-v3), pinned revision `493a6485c71ad294fca25c3ac9e2c6f9fd696b5a`. Original file `Huihui-Qwen3.8-27B-abliterated-ninfer-v3.ninfer`, 20,437,521,664 bytes; verified SHA256 `8f6bb9af02642d9b18560b51569879a60d6a3568876e0f3f46e9076d3be5c48c`. Resumable download, original filenames and pinned README/SHA256SUMS/conversion report retained under `models/WaveCut/Huihui-Qwen3.8-27B-abliterated-NInfer-v3/`; conversion report hash also verified. The catalog records artifact identity only. The original groupwise Q4/Q5 recipe includes Q8 embedding/output head, Vision, native MTP, vanilla DFlash2 companion and proposal head. Uncensored behavior is inherited from Huihui's checkpoint; refusal rates were not benchmarked locally.

Both presets keep native context (no YaRN), one lane, rk4v4 KV, FP16 recurrent state, overlay vision, cuBLAS prefill, CUDA graphs, original Q8 output head, preserved thinking, temperature 1.0/top-p .95/top-k 20/min-p 0/presence penalty 0, and default output cap 32,768. The 168K preset has 172,032 total tokens, DFlash2 K7, n-gram 15/min-match 12, chunk 1024 and load-time Q4 embedding override (same approach as regular Swift168); this changes embedding precision from the shipped artifact. The 256K preset has 262,144 total tokens, MTP K4, n-gram disabled, chunk 2048 and shipped Q8 embeddings. The full arguments are in the YAML and local argument snapshots.

Context includes text, visual tokens, reasoning and answer. Reserving all 32K output leaves at most 139,264 input tokens at 168K or 229,376 at 256K, before template overhead. Near-limit validation below requests only 2,048 output tokens. These tests do not demonstrate a full 32K answer at near-limit input.

Measured on RTX 3090/Windows WDDM, Ryzen 5950X, 32 GiB RAM, driver 617.14, unchanged observed 350 W limit. No power/clock tuning. Background desktop load varied. Direct tests do not invoke the launcher's 315 W helper, so their timings are not measurements at the production power cap.

The first direct 256K launch failed while pinning its auto-sized 8,791 MiB Host cache, with 312 MiB of device memory free; weights had loaded successfully. The direct harness then mirrored the existing production wrapper fallback and loaded with an 8,192 MiB Host cache. This is a host-cache allocation issue, not an unsupported artifact or failed context reservation. The production command retains the existing Start-NInfer-3090.ps1 fallback wrapper; no hard-coded Host override or context reduction was added. Direct successful-start arguments and selected-host.json record the budget.

Basic compatibility was first checked at 32K without embedding override. Arithmetic, streamed reasoning/tool reconstruction, exact read_file arguments, a 20K tool-result cached follow-up, both vision fixtures (number/color/shape and 1920x1080 code screenshot), developer-first and later system messages, constrained JSON values, and generated merge_intervals code against external assertions passed. The built-in patched template worked; no template override was needed.

Production-sized speed samples: 20,182 fresh input tokens and 512 output, thinking off, seed 42, zero cache hits, one discarded warmup plus three measured prompt variants. Additional copy/reasoning/fresh-code fixtures each discard their own first trial and summarize three 512-token samples. Those output-limited fixtures measure throughput, not complete answers or code correctness. DFlash acceptance depends on content; this is not a universal coding-agent speed.

| Preset | 20K prefill tok/s | 20K decode tok/s median (range) | Total seconds median | Copy / reasoning / fresh-code tok/s | Minimum sampled free MiB |
| --- | ---: | ---: | ---: | --- | ---: |
| 168K | 2037 | 148.5 (137.9-152.3) | 13.391 | 417.0 / 81.7 / 127.8 | 1219 |
| 256K | 2492 | 121.2 (117.3-127.2) | 12.313 | 165.2 / 74.9 / 107.8 | 450 |

Near-limit text checks:

- 168K: 168,223 fresh input + 2,048 output, 139.40 s prefill, 117.7 tok/s sustained decode. Markers at 5/50/95 percent retrieved correctly. Follow-up retrieved all markers and reused 170,270 tokens.
- 256K: 258,328 fresh input + 1,982 output, 242.16 s prefill, 65.5 tok/s sustained decode. Markers at 5/50/95 percent retrieved correctly. Follow-up retrieved all markers and reused 260,309 tokens.

Small, independently checked coding comparison, thinking enabled, seed 42, up to 32K output, each completed naturally. Baseline uses the installed WarlaxZ vanilla Qwen256 artifact; Huihui uses its Q8 embedding/head 256K preset. The weight encoders differ too, so this does not isolate the effect of abliteration. Baseline overlapped the model download/hash check; do not use elapsed times as a controlled performance comparison. The exploratory baseline version-parsing request was deliberately interrupted while reasoning and excluded; subsequent comparison was limited to the two completed tasks.

| Artifact | Task | External checks | Generated tokens | Elapsed seconds |
| --- | --- | --- | ---: | ---: |
| baseline-qwen256 | toposort | pass | 11,580 | 127.88 |
| baseline-qwen256 | mergepatch | pass | 17,456 | 199.72 |
| huihui256 | toposort | pass | 2,648 | 30.01 |
| huihui256 | mergepatch | pass | 21,530 | 260.47 |

These probes do not establish superiority or general capability parity with vanilla Qwen, regular Swift or uncensored Swift. Broad agent/coding evaluations, refusal-rate tests, concurrency, video and combined near-limit images+text were not run.

Actual llama-swap candidate YAML validated as eight presets. Switching vanilla Qwen168 -> Huihui168 -> Huihui256 -> existing uncensored Swift168 passed streamed reasoning/tools and 20K cached tool-result follow-ups; each switch left exactly one backend. Both new presets also passed vision, role handling, constrained JSON and executable coding checks through the router. Unload removed the backend and Huihui168 reloaded with correct arithmetic. The exact candidate was promoted and active YAML validated. Temporary engines/router were stopped. START.bat remains the launcher; select either new model ID in the client or router UI.

Evidence and complete arguments: `logs/2026-10-31/huihui/`, including before/candidate YAML, original docs/catalog backups, source metadata and hashes, raw requests/responses, GPU samples, independent code tests/results, summary.json and production switching/reload checks. Harnesses: `testing/huihui-oct31/`. Rollback: remove only the two Huihui YAML blocks and their group memberships and the new model catalog record, preserving unrelated edits. The pre-addition configuration is saved as `before.yaml` in the run directory.

Preset display names and IDs renamed on 2026-10-31 at the user's request: `qwen3.8-27b-uncensored-168k` and `qwen3.8-27b-uncensored-256k`. Arguments and weights are unchanged apart from the public model ID and request-log filename. Historical run files retain the former `huihui` IDs.

### Uncensored Qwen Q4 embeddings and model-list order (2026-10-31)

`qwen3.8-27b-uncensored-256k` now adds `--embedding-q4` and uses prefill chunk 4096 (was Q8 embedding/chunk 2048). Its main output head remains the artifact's native Q8; there is no head requantization. All other inference arguments are unchanged. `qwen3.8-27b-uncensored-168k` already used Q4 embeddings and remains at chunk 1024 with its Q8 output head. Original model bytes and catalog entries are unchanged: the embedding override is applied at load time.

Both YAML model blocks and exclusive-group memberships now order the choices as normal Qwen 168K/256K, uncensored Qwen 168K/256K, regular Swift 168K/256K, uncensored Swift 168K/256K. Swift display names are now "Swift 1.5 27B Uncensored 168K" and "Swift 1.5 27B Uncensored 256K"; public IDs remain unchanged.

Same-session trials on RTX 3090/Windows, unchanged observed 350 W limit, one lane, 256K pool and rk4v4 KV, MTP4, vision overlay and preserved thinking. Desktop GPU use at the start was about 1.4 GiB. The Q8/chunk2048 baseline failed runtime reservation (5,785,253,376 bytes required vs 5,512,458,240 available); it did not reach host-cache pinning. No matched Q8 speed comparison is claimed. Q4/chunk2048 and Q4/chunk4096 loaded, and the production router later loaded chunk4096 twice more, including after unload.

20,182 fresh input tokens, 512 output tokens, thinking off, seed 42, one discarded warmup plus three measured variants, zero cache hits. Trial order was Q8/chunk2048 (failed), Q4/chunk2048, Q4/chunk4096; not a fully alternated experiment. Sampled outputs can change across chunk sizes.

| Embeddings/chunk | Prefill tok/s median | Decode tok/s median | Total seconds median | Minimum sampled free MiB |
| --- | ---: | ---: | ---: | ---: |
| q4-c2048 | 2570 | 116.5 | 12.282 | 893 |
| q4-c4096 | 2734 | 121.1 | 11.625 | 449 |

Minimum free-VRAM samples cover different scopes: chunk2048 was a short speed trial; chunk4096 also includes feature and near-limit tests. Desktop load and automatic Host-cache sizing can vary, so these are fit observations rather than an isolated measurement of chunk memory cost.

Chunk4096 improved median prefill by 6.4% versus Q4/chunk2048 on this fixture. Decode differences do not establish a general speed change. Q4 embeddings change precision; these bounded checks do not establish quality equivalence with the original Q8 embeddings or a broad coding/agent benchmark result.

At chunk4096, direct streaming reasoning/tools, a 20K tool-result cached follow-up, both vision fixtures, developer/system roles, exact constrained JSON values, and independently checked merge_intervals code passed. Near-limit run: 258,329 fresh input + 2,048 output; prefill 235.59 s, sustained decode 70.5 tok/s. Three markers at 5/50/95 percent were retrieved, and the follow-up retrieved all three while reusing 260,376 tokens. This uses a 2,048-token output budget, not a full 32K answer; combined near-limit images/text, video and concurrency were not tested.

Actual eight-model YAML validation, switching from normal Qwen168 to the changed uncensored Qwen256, streamed reasoning/tools, cached follow-ups, vision and unload/reload passed. The public model inventory is saved in production-models.json. Temporary router and engines were stopped. Runtime, power settings, other models' inference arguments and the other hardware profile were preserved. No commit or push.

Evidence, original config/docs, complete trial arguments, raw requests/responses, GPU samples and summary: `logs/2026-10-31/uncensored-embedding/`. Harnesses: `testing/uncensored-embedding-oct31/`. Rollback for inference settings: remove only `--embedding-q4` from uncensored Qwen256 and restore its prefill chunk to 2048; the original Q8 setup may fail under higher desktop VRAM load. Requested display names/order can be retained independently.

### Regular Swift 1.5 256K Q4 embeddings / chunk 4096 (2026-10-31)

`swift-1.5-256k` now uses load-time `--embedding-q4` and prefill chunk 4096, replacing Q8 embeddings/chunk2048. The output head remains the artifact's native Q8; no output-head override is enabled. Native 262,144 context, rk4v4 KV, MTP K4, all other inference flags, model ID/display name, model ordering and other presets are unchanged. The model file and artifact catalog are unchanged.

Measured on the same RTX 3090/Windows machine with the actual unchanged 350 W limit and ordinary desktop use (~1.4 GiB GPU use before loading). The Q8/chunk2048 trial failed runtime reservation: 5,785,253,376 bytes required vs 5,583,958,016 available, before Host pinning. No fresh matched Q8 speed comparison is claimed. Both Q4 chunk sizes loaded; the final chunk4096 preset also loaded through the router and again after unload. The direct chunk4096 trial initially failed to pin the auto-sized 8,791 MiB Host cache, then loaded at 8,192 MiB using the same fallback as the existing production wrapper. No hard-coded Host budget was added to the YAML.

20,182 fresh input tokens and 512 output, thinking off, seed 42, zero cache hits, one discarded warmup plus three measured prompt variants. Sequential trial order: Q8/chunk2048 (failed), Q4/chunk2048, Q4/chunk4096; not fully alternated. Sampled outputs can vary across chunk sizes.

| Embeddings/chunk | Prefill tok/s median | Decode tok/s median | Total seconds median | Minimum sampled free MiB |
| --- | ---: | ---: | ---: | ---: |
| swift-q4-c2048 | 2495 | 122.1 | 12.266 | 515 |
| swift-q4-c4096 | 2664 | 121.0 | 11.844 | 534 |

Chunk4096 improved median prefill by 6.8% against Q4/chunk2048 on this fixture. Decode spread does not establish a general speed change. Free-VRAM minima cover different scopes (chunk2048 speed-only vs chunk4096 speed, feature and near-limit checks), with variable desktop load/automatic Host cache, so they do not isolate chunk workspace cost. Q4 embeddings change precision; these bounded checks do not establish quality equivalence with Q8 or broad agent/coding quality.

At chunk4096, arithmetic, streamed reasoning and tools, exact read_file arguments, a cached 20K tool-result follow-up, number/color/shape vision and a 1920x1080 code screenshot, developer/system roles, constrained JSON values, and externally checked merge_intervals code passed. Near-limit: 258,329 fresh input + 1,992 output; 235.02 s prefill, 67.1 tok/s sustained decode. All three markers at 5/50/95 percent were retrieved. Follow-up retrieved all markers and reused 260,320 tokens. This uses a 2,048-token output budget, not a full 32K answer. Video, concurrency and combined near-limit images/text were not tested.

Actual eight-model YAML validation, normal-Qwen168 -> Swift256 switching, streamed tools/reasoning, cached follow-ups, vision and Swift256 unload/reload passed. Temporary engines/router were stopped. Runtime, power configuration and the other hardware profile were preserved. No commit or push.

Evidence, before/candidate YAML, original docs, full arguments, GPU samples, requests/responses, external code checks and summary: `logs/2026-10-31/swift256-embedding/`. Harnesses: `testing/swift256-embedding-oct31/`. Rollback only this preset by removing `--embedding-q4` and restoring `--prefill-chunk 2048`, preserving unrelated edits; the original setup can fail under higher desktop VRAM load.

### Remaining 168K current-weight chunk tests (2026-10-31)

Tested the current `qwen3.8-27b-uncensored-168k` and `swift-1.5-168k` artifacts on NInfer 0.17.0 with their existing Q4 embedding override and native Q8 output heads. Only the prefill chunk was changed for trials; native 172,032 context, rk4v4 KV, DFlash2 K7, n-gram 15/min-match 12, vision overlay, CUDA graphs and other production flags were preserved. No weight conversion or head override was performed. Observed idle desktop GPU use was about 982 MiB at the start, actual power limit unchanged at 350 W. One model was tested at a time.

| Model | Chunk | Attempt | Startup | Detail |
| --- | ---: | --- | --- | --- |
| qwen3.8-27b-uncensored-168k | 2048 | first | failed | reservation short by 14.7 MiB |
| qwen3.8-27b-uncensored-168k | 3072 | first | failed | reservation short by 144.8 MiB |
| qwen3.8-27b-uncensored-168k | 4096 | first | failed | reservation short by 245.0 MiB |
| swift-1.5-168k | 2048 | first | loaded | arithmetic passed; startup free 904.1 MiB |
| swift-1.5-168k | 3072 | first | failed | reservation short by 72.8 MiB |
| swift-1.5-168k | 4096 | first | failed | reservation short by 203.4 MiB |
| qwen3.8-27b-uncensored-168k | 2048 | repeat | loaded | arithmetic passed; startup free 876.3 MiB |
| qwen3.8-27b-uncensored-168k | 1024 | repeat | loaded | arithmetic passed |
| swift-1.5-168k | 2048 | repeat | loaded | arithmetic passed; startup free 895.1 MiB |
| swift-1.5-168k | 1024 | repeat | loaded | arithmetic passed |

Both models failed the runtime reservation at chunks 3072 and 4096; these failures occurred before Host-cache pinning, so lowering the Host cache is not the existing fallback for this failure. At 4096, the planner needed 5,202,885,376 bytes and was short by approximately 245 MiB for uncensored Qwen and 203 MiB for Swift in these attempts. This does not prove a particular amount of physical VRAM must be saved under every workload: available capacity varies with desktop GPU use and runtime planning.

At 2048, uncensored Qwen loaded only 1/2 times; Swift loaded 2/2 times. Successful launches passed arithmetic only. They were not promoted: 4096 was the intended target, Qwen2048 was demonstrably unreliable, and Swift2048 has not had full feature/near-limit validation in this new trial. Previous Swift2048 testing on 0.16 also showed desktop-load sensitivity. Both existing 1024 presets were reloaded successfully afterward. These negative fit tests do not justify a code-quality or throughput conclusion.

The active YAML was verified byte-for-byte unchanged from the saved before.yaml. Both presets remain at chunk 1024; no other configuration, model, runtime, power setting or hardware profile was changed. Temporary engines were stopped. No commit or push.

Next options remain a separately converted native Q6 output head from the same checkpoint, lower context, or other explicit memory-saving changes. A Q6 head could cover much of the observed 4096 reservation deficit but still needs adequate margin and full validation; it is not a guarantee. NInfer's load-time Q6-head override remains incompatible with DFlash2, whereas native Q6-head artifacts already run in the other presets.

Evidence, before YAML/docs, complete arguments, startup logs, successful arithmetic responses, GPU samples, fit-results.json, repeat-results.json and summary.json: `logs/2026-10-31/chunk168-current/`. Harnesses: `testing/chunk168-current-oct31/`.

### Stored Q8 embeddings / chunk 1024 test (2026-10-31)

Tested removing `--embedding-q4` from the four affected uncensored-Qwen/regular-Swift presets, setting their prefill chunks to 1024 and preserving context, Q8 output heads, speculation and all other flags. Original artifact bytes remain unchanged. The all-four hypothetical configuration is saved as tested-all-four.yaml; it was not published because both 168K candidates failed.

At the observed initial desktop GPU use of about 1,015 MiB, RTX 3090/Windows, NInfer 0.17.0, actual unchanged 350 W limit, each candidate was loaded in two rounds, one model at a time. Successful startups answered 19*23 correctly. Failures occurred during runtime reservation before Host pinning.

| Candidate (Q8 embeddings, chunk1024) | Attempt | Startup | Detail |
| --- | ---: | --- | --- |
| qwen3.8-27b-uncensored-168k | 1 | failed | reservation short 406.6 MiB |
| qwen3.8-27b-uncensored-256k | 1 | loaded | startup/arithmetic passed |
| swift-1.5-168k | 1 | failed | reservation short 405.1 MiB |
| swift-1.5-256k | 1 | loaded | startup/arithmetic passed |
| qwen3.8-27b-uncensored-168k | 2 | failed | reservation short 331.9 MiB |
| qwen3.8-27b-uncensored-256k | 2 | loaded | startup/arithmetic passed |
| swift-1.5-168k | 2 | failed | reservation short 390.9 MiB |
| swift-1.5-256k | 2 | loaded | startup/arithmetic passed |

Only the two passing 256K/MTP candidates were promoted after full validation: `qwen3.8-27b-uncensored-256k` and `swift-1.5-256k` now use their stored Q8 embeddings with chunk1024, removing their load-time Q4 override and replacing chunk4096. Their native Q8 output heads and all other flags are unchanged. The two 168K/DFlash2 presets retain the previous working Q4 embedding overrides and chunk1024: removing those overrides failed twice for each model at their existing 172,032-token context. DFlash2's draft residency costs more memory than MTP, so the smaller context alone does not imply easier fit.

Direct 256K validation passed streamed reasoning/tools, exact read_file calls, cached 20K tool-result follow-ups, both vision fixtures, developer/system roles, exact constrained JSON values and externally checked merge_intervals code. Near-limit retrieval at 5/50/95 percent, sustained output and cached follow-up all passed:

| Preset | Fresh input tokens | Output tokens | Prefill seconds | Decode tok/s | Cached follow-up tokens | Minimum sampled free MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| qwen3.8-27b-uncensored-256k | 258,331 | 2,048 | 255.44 | 73.6 | 260,378 | 617 |
| swift-1.5-256k | 258,325 | 1,776 | 256.12 | 70.0 | 260,100 | 652 |

Both near-limit runs requested at most 2,048 output tokens, not a full 32K answer. These are bounded compatibility/retrieval checks, not proof of arbitrary long-context coding quality. Broad quality/perplexity, concurrency, video and combined near-limit text+images were not tested. No same-session prefill speed comparison with the former Q4/chunk4096 settings is claimed. Startup fit remains sensitive to desktop GPU load; these passes apply to the observed conditions.

Actual eight-model router YAML validation, switching between the two changed presets, streaming reasoning/tools, cached follow-ups, vision and an unload/reload cycle for each passed. Candidate.yaml contains only the two validated changes; the other six preset blocks, names/order, output heads, runtime, model catalog, power configuration and other hardware profile were preserved. Temporary router and engines were stopped. No commit or push.

Current embeddings: normal Qwen and uncensored Swift are native Q4; uncensored Qwen168 and regular Swift168 use Q8-to-Q4 overrides; uncensored Qwen256 and regular Swift256 now run native Q8 without embedding overrides. All output heads remain native (normal Qwen/uncensored Swift Q6; uncensored Qwen/regular Swift Q8).

Evidence, before YAML/docs, tested-all-four.yaml, passing candidate.yaml, full arguments, repeated fit results, raw requests/responses, GPU samples, code assertions and summary.json: `logs/2026-10-31/q8-no-overrides/`. Harnesses: `testing/q8-no-overrides-oct31/`. To restore the former two 256K presets only, add `--embedding-q4` and restore chunk4096, preserving unrelated edits. The full pre-test config is before.yaml in the run directory.

### Native-Q8 DFlash2 at 144K/chunk 1024 (2026-10-31)

Final user instruction: retain the two light DFlash2 presets at168K/chunk4096, use chunk1024 without embedding/output-head overrides for the two heavy presets and maximize context. Only uncensored Qwen and regular Swift now use147,456 total tokens (144K), native Q8 embeddings and native Q8 output heads. Their public IDs/display names/request-log paths change from168k/168K to144k/144K. Normal Qwen and uncensored Swift remain168K/chunk4096 with nativeQ4 embeddings/Q6 heads. All four MTP256K blocks, model bytes, runtime, rk4v4 KV, FP16 GDN, DFlash2K7, n-gram15/min-match12, sampling/output budget and power configuration are unchanged. No embedding or main output-head overrides remain in any3090 preset.

Fit findings, unchanged350W limit and ordinary Windows desktop GPU use: with nativeQ8 endpoints, both128K/chunk4096 and3072 failed runtime reservation; chunk2048 also failed by about23MiB in that sweep. Qwen128K/chunk1536 loaded, but this trial was superseded and interrupted after the user chose chunk1024 and larger context. The earlier normalQwen128K trial was also interrupted after the user clarified keeping its existing168K preset. Neither interrupted configuration was published.

At chunk1024, earlier160K/152K failed for both. In the finer sweep, Qwen loaded at148K and146K but failed at145K as available desktop VRAM changed; Swift failed148K,146K and145K. Both loaded at144K, matching an earlier successful144K check. Thus144K is a repeatedly passing shared tested size, not a mathematically exact maximum or a guarantee under heavier GPU use. The inconsistent edge results argue against choosing a one-off higher Qwen startup. No deliberate extra context reduction below144K was imposed.

Both final144K configurations passed warmup plus3 measured20K speed requests, streamed reasoning/tools, exact tool calls, cached20K tool-result follow-ups, number/shapes and1080p code-image checks, developer/system roles, exact constrainedJSON values and independently checked merge_intervals code. Near-limit retrieval at5/50/95percent, sustained generation and cached follow-up passed. The direct engine IDs still said128k during those tests, but captured arguments prove147,456 capacity/chunk1024/native endpoints; the final actual router was tested with the correct144k IDs, including tools/streaming/cache/vision, exclusive switching and unload/reload for each.

| Preset | 20K prefill tok/s | 20K decode tok/s | Long input | Long output | Long decode tok/s |
| --- | ---: | ---: | ---: | ---: | ---: |
| qwen3.8-27b-uncensored-144k | 2063 | 150.4 | 143,636 | 1,962 | 95.7 |
| swift-1.5-144k | 2046 | 154.3 | 143,634 | 2,048 | 112.8 |

Short speed fixture:20,182 fresh input/512 output, thinking off, seed42, median of3 after discarded warmup. Actual test power350W; normal launcher315W remains unchanged. Long tests reserve2,048 output, not full32K; no broad intelligence parity, video, concurrency or combined near-limit images/text claim. With the default32K output reserve,144K leaves112K input before template overhead. Active YAML validated, temporary engines/router stopped; no commit/push.

Evidence and backups: logs/2026-10-31/dflash128/. Harnesses: testing/dflash128-oct31/. Directory name describes the initial128K experiment, not final context. Full pre-test YAML/docs are preserved as before.yaml/before-OPTIMIZATION.md; rollback only the two changed blocks and their routing members to preserve unrelated edits.

### Experimental 168K/chunk 128 prefill (2026-10-31)

Tested both heavy artifacts at172,032 total context, nativeQ8 embeddings/head, DFlash2K7, rk4v4, FP16GDN. CuBLAS chunk128 failed initial runtime reservation by3.1MiB(Qwen)/15.1MiB(Swift);64/32 are invalid CLI chunks (must be positive multiples of128). Earlier larger cuBLAS chunks failed. RemovingcuBLAS:1024/512/256 failed;128 loaded both. Swift then failed a startup by1.4MiB and loaded on retry, establishing a desktop-sensitive borderline fit. FailedcuBLAS128 and no-cuBLAS128 required the same4,244,252,672-byte reservation, so successful startup cannot be attributed solely to disablingcuBLAS.

WithoutcuBLAS, at chunk128,20,182 fresh input tokens/512output, one discardedwarmup plus3 measured runs, thinkingoff/seed42, observed350W:

| Model | Median prefill tok/s | Median prefill seconds |
| --- | ---: | ---: |
| qwen3.8-27b-uncensored | 972 | 20.77 |
| swift-1.5 | 966 | 20.89 |

Saved144K/chunk1024/cuBLAS presets previously measured2063/2046tok/s and9.79/9.86s on the same20K fixture. This comparison changes context capacity, chunk and cuBLAS together and is not an isolated chunk benchmark or alternated matched experiment.

Qwen additionally passed168,220-input near-limit retrieval and2048output generation:232.29s prefill/724.2tok/s and115.6tok/s decode; cached follow-up/retrieval passed. Swift's long stress request was interrupted after the user clarified keeping these as experiments; its repeated20K measurements completed, but no completed Swift near-limit result is claimed. No full32Koutput, router/features or broadqualityvalidation for these experimental settings.

User explicitly requested no profile updates. Active YAML is byte-identical to the prior published144K candidate; no model/runtime/power settings changed. Temporary engine stopped. Results/harnesses retained in logs/2026-10-31/dflash128/ and testing/dflash128-oct31/. No commit/push.

</details>

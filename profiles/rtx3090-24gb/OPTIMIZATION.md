# RTX 3090 24 GB: Qwen3.8 27B and Swift 1.5 on Windows

Current Qwen settings: 168K uses DFlash2 K7/chunk 4096; 256K now uses MTP K4/chunk 4096 at the user's request. The K3/chunk-2048 measurements below describe the earlier 256K baseline. Weight/KV precision, context and output budgets remain unchanged.

Model files now live directly in `models/` under their original filenames. Swift's supporting files use the `Swift-1.5-Qwen3.8-27b.ninfer.` prefix. Revisions and hashes remain in `models/downloads.json`. This profile's 315 W `power-limit.json` is tracked in Git and still applies only to its matching GPU UUID. Historical log/backup paths retain their original layout; update model paths before restoring an older YAML backup.

Measured on 2026-10-02. Workload: coding, tool calls and mostly single screenshots; client not yet selected. Target is the model's native 262,144-token context, with a 32,768-token output budget including reasoning. Context includes input, visual tokens, reasoning and answer. Reserving the full output budget leaves at most 229,376 input tokens before template overhead.

## Machine and artifacts

Ryzen 9 5950X (16 cores/32 threads), 32 GiB RAM, Windows 11 Pro 10.0.28000, RTX 3090 24 GB under WDDM, NVIDIA 617.14. Normal background GPU use was approximately 0.9–1.3 GiB. The initial context and speculation tests used the original 350 W power limit; subsequent efficiency tuning is recorded below. No clock-offset tuning was applied. Hardware inventory and raw requests/results are local in `logs/2026-10-02/`; harnesses are local in `testing/`.

The selected runtime is [ashalliants/ninfer-3090 0.12.0](https://github.com/ashalliants/ninfer-3090/releases/tag/v0.12.0-rtx3090), a native Windows executable with SM86 kernels and a v3 model reader. The older Don-Chad 0.6.1 executable reads v2, which explains the format mismatch. v3 support is a runtime-version issue, not a limitation of the 3090.

The selected [official NInfer model](https://huggingface.co/neroued/Qwen3.8-27B-NInfer) is revision `1cbd84e7221e51186bd7f093a149912d2489625b`, file `models/qwen3_8_27b.ninfer`, 20,437,521,664 bytes, SHA256 `81f924d440c27261d820c19a9f8d45794c5aee410f8a68bd358133fa8c0375da`. It uses mixed groupwise integer weight quantization rather than NVFP4. Its [pinned artifact inventory](https://huggingface.co/neroued/Qwen3.8-27B-NInfer/blob/1cbd84e7221e51186bd7f093a149912d2489625b/artifact-manifest.json) includes 183 Q4, 246 Q5, one Q6 and 30 Q8 tensors, plus BF16/FP32 tensors; these counts include vision and draft components. The runtime archive SHA256 is `f0e98796561633609087141587905450c0704885904c4d8b89e94725d857b42d`. Shared manifests contain the pinned download URLs and hashes. Unused v2 and GGUF weights were subsequently removed; both original Qwen presets reuse the verified v3 file.

The common router remains llama-swap v260. The complete executable path and final arguments are in this profile's `llama-swap.yaml`; commands run from the repository root. Select this profile with `scripts/Select-Profile.ps1 -Profile rtx3090-24gb`, then run `START.bat`. Use API `http://127.0.0.1:8080/v1`, model ID `qwen3.8-27b-256k`.

## Memory and quality choices

One request lane, explicit 262,144-token KV pool, `rk4v4` rotated 4-bit keys and 4-bit values, Q4 embeddings, FP16 recurrent state, cuBLAS prefill, MTP speculation, CUDA graphs, and overlay vision residency. Vision tower weights reside in host RAM and borrow GPU workspace for image processing. Four host state slots and 256 MiB host KV limit pinned-memory pressure on this 32 GiB Windows machine. The main output head retains its original precision: `--lm-head-q6` and `--lm-head-q4` are omitted.

The [v0.12 frontend](https://github.com/ashalliants/ninfer-3090/blob/v0.12.0-rtx3090/src/models/qwen3_5/frontend/frontend.cpp) limits merged visual tokens to 32,768, separately from the complete text-plus-media prompt limit of 262,144. A screenshot does not lower the entire conversation ceiling to 32K. Image resolution/count still consumes visual-token, preprocessing and memory budgets. Small-image and 1080p screenshot checks are distinct from exhaustive multimodal long-context validation.

The [runtime's published quality measurements](https://github.com/ashalliants/ninfer-3090/blob/main/docs/performance.md#choosing-a-kv-format-rtx-3090-qwen38-27b) report `rk4v4` approximately +0.214% perplexity versus INT8 on a short-window corpus. Its storage is 17,920 bytes/token, approximately 4.375 GiB at 262,144 tokens. This supports the precision trade, but is not proof of equivalent 256K coding quality. The local tests below are narrow task checks, not a benchmark suite or a full perplexity evaluation; the Windows archive has no perplexity executable. cuBLAS prefill also has a reported small numerical quality trade. No context extension/YaRN is used.

The [Qwen model card](https://huggingface.co/Qwen/Qwen3.8-27B) specifies native 262,144 context. Production preserves thinking and uses temperature 1.0, top-p 0.95, top-k 20, min-p 0, no presence penalty. Default maximum output is 32,768; a client's explicit cap overrides it, and remaining context can reduce it. Initial 1K/4K coding caps exhausted the reasoning budget and produced incomplete code, so those trials are excluded from quality conclusions.

## Local validation and tuning

Baseline: prefill chunk 2048, MTP draft count 3, original output head, all required features enabled. At full allocated context, GPU use during the long test was approximately 23,318 MiB with 1,005 MiB free (reported usable total varies under WDDM). This is modest headroom; foreground GPU applications can change fit. It is measured under normal desktop use, rather than an empty desktop.

Three 32K-budget thinking-enabled LRU implementations finished naturally with 6,462 / 4,467 / 3,798 generated tokens. All three passed external eviction, get-refresh, update and capacity-validation checks, plus their 23 supplied unit tests (5/8/10). Zero capacity is accepted either as an empty no-op cache or a rejected capacity because the prompt did not prescribe its semantics; negative capacity must be rejected. Three non-strict `read_file` calls and tool-result round trips passed with preserved reasoning. These checks establish basic Python/tool behavior only.

At approximately 3,978 fresh prompt tokens and 512 generated tokens, after a discarded warmup, baseline decode was 122.44 / 124.31 / 125.07 tokens/s; end-to-end latency was 5.69 / 5.64 / 5.63 seconds. This synthetic refactor prompt has favorable MTP acceptance (approximately 78–79%); it is not a universal coding-agent speed. Short thinking-enabled coding tasks decoded at approximately 108–114 tokens/s.

Matched tuning used 20,182 fresh prompt tokens, 512 output tokens, thinking off, seed 42 and the same sampling. Each launch discarded one warmup, then measured three early-prefix variants with zero cache hits. Chunk finalists were repeated in 2K/4K/2K/4K order with other candidates between; draft finalists in K3/K4/K3/K4 order. All measured outputs reached 512 tokens. Values below pool the repeated runs; fixed seeds did not produce identical text across chunk/draft settings.

| Chunk | MTP drafts | Runs | Total median (range), seconds | Prefill median, tok/s | Decode median, tok/s |
|---|---:|---:|---:|---:|---:|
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

## Alternatives and rollback

llama.cpp b11146 CUDA 12.4 with verified UD-Q4_K_M weights fit 256K with Q4/Q4 KV at approximately 22,342 MiB. Q5/Q5 and Q8/Q4 fit but lack the matching compiled Flash Attention kernel in this binary and use a slower conversion path. Its near-limit trial was interrupted when NInfer became the requested priority; no full-context quality claim is made. BeeLlama 0.4.7 was installed as a possible fallback but not benchmarked. Neither is the production backend.

NVFP4/QUASAR testing was canceled at the user's request and is not part of this profile. The existing 5090 configuration is unchanged. An attempted local v2-to-v3 conversion failed because the target filesystem did not support the upgrader's hard-link operation; the official v3 download was used instead. The unused v2 file was subsequently removed.

On 2026-10-02, unused models, runtimes, the partial NVFP4 download and the root `.downloads` directory were moved into ignored `testing/cleanup-holding-2026-10-02/` after automatic approval review blocked permanent recursive deletion. The reversible move cleared the shared artifact folders but did not reclaim disk space (49.89 GiB held). Only the selected v3 model, NInfer 0.12 installation, llama-swap installation and shared manifests remain in those folders. The catalogs preserve entries used by the 5090 profile even where those binaries are not installed on this PC. The user subsequently removed the holding folder and reclaimed its disk space. Cleanup changes were not committed or pushed.

If desktop VRAM pressure prevents loading, stop the server and reduce both `--max-context` and `--kv-capacity`, plus capability/metadata context, to 131,072 in this profile. Do not change only the advertised metadata or enable context extension. This reduces allocation but is a fallback configuration requiring its own production check. Restore this tracked YAML to return to the measured 256K setup. Leave the 5090 profile and launcher untouched. All temporary test engines must be stopped before using `START.bat`.

## Additional 168K preset

The single llama-swap.yaml now exposes qwen3.8-27b-256k (MTP3) and qwen3.8-27b-168k (DFlash2 K7) in an exclusive swap group. The user requested context-based names for both model IDs. Select the model in the client or router interface; there is no additional YAML selector. See the DFlash2 findings below for the smaller-context speed preset and final switching results.

## Preset names and use

The `rtx3090-24gb` profile contains two presets in its single `llama-swap.yaml`, sharing the same Qwen3.8 27B weights and Windows runtime:

- **Qwen3.8 27B 168K** (`qwen3.8-27b-168k`): 172,032 total context tokens, DFlash2 with 7 draft tokens.
- **Qwen3.8 27B 256K** (`qwen3.8-27b-256k`): 262,144 total context tokens, MTP with 3 draft tokens.

Choose the preset by model ID in your client or the llama-swap interface. They belong to an exclusive group: selecting one unloads the other. Both support vision, automatic tool calls and reasoning, with a default 32,768-token output cap. Context includes input, images, reasoning and output; reserving all 32K output leaves at most 224K input in the 256K preset or 136K input in the 168K preset, before template overhead. Measured performance and memory headroom are recorded below.


## 168K DFlash2 findings

Measured on 2026-10-02 on Windows 11, RTX 3090 24 GB under WDDM, Ryzen 5950X, 32 GiB RAM and NVIDIA driver 617.14. The initial DFlash validation used 350 W; subsequent efficiency tuning is recorded below. This preset favors faster generation while retaining vision and automatic tool calls. Context is 172,032 tokens (168 Ki tokens), including input, visual tokens, reasoning and output. The default output cap is 32,768 tokens; reserving it leaves at most 139,264 input tokens (136 Ki), before template overhead. Near-limit checks use a smaller explicit output cap.

### Shared artifacts and settings

This preset reuses the same verified artifacts as the 256K MTP preset: official Qwen3.8 27B NInfer v3, revision `1cbd84e7221e51186bd7f093a149912d2489625b`, SHA256 `81f924d440c27261d820c19a9f8d45794c5aee410f8a68bd358133fa8c0375da`; native Windows ashalliants NInfer 0.12.0, archive SHA256 `f0e98796561633609087141587905450c0704885904c4d8b89e94725d857b42d`; and llama-swap v260. Shared manifests contain pinned URLs and full inventory. The model already contains the DFlash2 companion, so no separate weights or runtime were downloaded. Weight quantization is the original mixed groupwise integer format, not NVFP4.

Complete arguments are in `llama-swap.yaml`: DFlash2 with seven draft tokens, original output head, `rk4v4` KV, Q4 embeddings, FP16 recurrent state, cuBLAS prefill with chunk 4096, CUDA graphs, one request lane, overlay vision, four host state slots and 256 MiB host KV. DFlash2 is incompatible with the optional Q6/Q4 output-head requantization; neither is enabled. Reasoning is preserved. Sampling and the 32K output default match the 256K preset.

### Capacity and measured speed

The 192K candidate (196,608 tokens) failed startup reservation: runtime needed 5,154,509,056 bytes versus 4,908,560,384 available. The 168K candidate loaded 17.7 GiB of weights and reserved approximately 4.39 GiB of runtime memory; CUDA reported about 622 MiB free. The arithmetic smoke test recorded 23,496 MiB used and 827 MiB free. Another launch recorded 810 MiB free. The user chose 168K over the suggested 128K option with more headroom. Foreground GPU load can prevent fit; these allocations were measured with ordinary desktop background use, not an empty desktop.

On the same 3,978-token synthetic refactor fixture, thinking disabled, seed 42, no cache hit and exactly 512 output tokens, after a discarded warmup, DFlash2 decoded at 182.86 / 199.41 / 196.45 tokens/s. End-to-end times were 4.219 / 4.000 / 4.016 seconds. The validated 256K MTP3 preset measured 122.44 / 124.31 / 125.07 tokens/s and 5.69 / 5.64 / 5.63 seconds. Median decode improved approximately 58%, with approximately 29% less total request time. This compares the actual presets, including their different allocation and prefill chunk, rather than isolating speculation alone. The synthetic prompt has favorable draft acceptance; arbitrary coding-agent conversations can differ.

### Validation

Through the final router, the matched 20,182-token refactor fixture with 512 output tokens, thinking off, seed 42 and zero cache hits measured 152.16 / 157.01 / 145.70 tokens/s after a discarded warmup. Total times were 11.453 / 11.359 / 11.641 seconds; prefill was 2,503 / 2,492 / 2,489 tokens/s. Against the 256K MTP3 preset's repeated 20K medians (111.9 tokens/s, 13.055 seconds), this is approximately 36% faster decode and 12% less total latency. The DFlash measurements use the router and the MTP baseline used the direct backend. These results further show that the short-fixture 58% gain does not apply to every request.

Fit tests passed arithmetic, the 800×420 number/color/shape image, and a 1920×1080 code screenshot identifying check 9186 and a `get()` method that always returns None. The screenshot completed in 2.69 seconds including 184 answer tokens. These are single-image checks, not combined near-limit text-plus-image or video validation. Raw candidate logs remain under the shared profile's dated logs; final validation logs and harnesses are in the same profile.

Three thinking-enabled coding answers completed naturally with 2,583 / 5,775 / 4,431 tokens at 148.80 / 135.51 / 150.77 tokens/s. All passed independent LRU eviction, get-refresh, update and capacity checks, plus all 20 supplied unit tests (8/6/6). Three automatic read_file calls and tool-result follow-ups passed with preserved reasoning. These are narrow task checks, not a broad model-quality benchmark. Near-limit retrieval passed at 168,036 prompt tokens, with markers at 5%, 50% and 95% depth; cold prefill took 153.93 seconds (1,091.61 tokens/s). At 168,021 prompt tokens, the exact read_file call for src/cache.py passed. At 168,044 prompt tokens, sustained generation completed all 1,536 requested output tokens, ending at the output cap, at 81.46 tokens/s (18.84 seconds of decode, 172.95 seconds total). The follow-up requests reused only 79 tokens; their approximately 153–154-second prefill was effectively cold despite a stable tool schema and message prefix. Full-prefix reuse at this depth is not established. The 256K MTP preset's 64.63 tokens/s was measured at roughly 250K prompt tokens, so these long-context results are not an isolated DFlash speed comparison. A complete 32K output at this depth and combined near-limit text-plus-image generation were not tested. Production streaming arithmetic returned 323 with separate reasoning deltas; streamed read_file arguments reconstructed src/cache.py. A 20,457-token tool request passed, and the tool-result follow-up reused 20,554 tokens, processing only 47 new tokens in 0.224 seconds. The two image checks also passed through the router; the 1080p screenshot completed in 2.687 seconds. The first streamed request included a 43.66-second model load in its time to first output, which is distinct from prefill. Unloading returned GPU use to 1,076 MiB. The final two-entry YAML passed llama-swap validation. Unload followed by a 256K MTP request returned 437 for 19×23, then switching directly back to 168K DFlash returned 437 again. Exactly one NInfer engine remained after switching, with the DFlash model ID and arguments. Router and engine processes were stopped afterward; ports 8080, 5800 and 5801 were no longer listening, and GPU use returned to 1,166 MiB. Both entries appear in the production model catalog with the correct context limits, image modality and tool capability.

### Selection and rollback

Both presets are entries in `profiles/rtx3090-24gb/llama-swap.yaml`. Select `qwen3.8-27b-168k` in the client or llama-swap interface for DFlash2; choose `qwen3.8-27b-256k` for the validated 256K MTP preset. The exclusive swap group unloads one before loading the other. Run `START.bat` using the single `rtx3090-24gb` hardware profile. API: `http://127.0.0.1:8080/v1`. The existing 5090 profile is unchanged.

The API supports automatic non-strict tool calls and client-executed tool results. It rejects strict schemas, required/named tool choice and `parallel_tool_calls:false` with enabled tools. Keep the system prompt and tool schema stable, and preserve assistant reasoning where the client supports it, to improve prefix-cache reuse.

No changes are committed or pushed automatically. No clock offsets were changed; see the power-limit measurements below for subsequent tuning.

## Power limit: efficiency with little speed loss

Measured on 2026-10-02. This GPU's original limit is 350 W, and its reported supported range is 100–365 W. The user requested efficiency with little speed loss and excluded 365 W; no 365 W test was run. Tested DFlash limits were 200, 225, 250, 275, 300, 325 and 350 W. The 325 W step refines the upper end after the coarse sweep. No voltage curve, clock offset, fan curve or GPU memory clock was modified.

Each launch uses the preset's original weights, allocated context, KV precision, vision and speculation settings. The benchmark disables prefix reuse and removes cache-capacity overrides, with a one-record response store, to prevent cached repeats from biasing cold prefill. Production cache settings remain enabled. The identical 20,182-token refactor prompts use seed 42, thinking off and exactly 512 output tokens. Each block discards one warmup and measures three requests; DFlash 350/300 W were repeated after the low-limit trials. All included requests have zero cache hits. Generated output hashes match across limits for each fixture variant within each preset.

Power telemetry samples GPU draw and temperature every approximately 200 ms. Energy integrates the reported GPU draw over each complete four-request block, including warmup, divided by four. It excludes CPU/system power and is an approximate GPU energy comparison, not a wall-meter measurement. Request time and token rates below use the three measured requests per block; energy/draw use the complete block. Temperature depends on run order and fan response.

| Preset | Limit W | Measured requests | Median total s | Decode tok/s | Prefill tok/s | Mean GPU W | GPU kJ/request | Max GPU °C |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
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

The tracked profile-specific `power-limit.json` enables 315 W only for GPU `GPU-cef0f4c7-457c-dce5-691b-6d6570ec12cc`. The shared launcher applies it for either preset and restores the limit captured at startup when stopping. Windows UAC elevation is required for the helper. To use the stock limit instead, stop the server and set `enabled` to false. Do not copy this GPU UUID to another PC. Benchmark helpers also restore the original limit in cleanup and after owner exit.

Initial interrupted trials and rejected flag combinations are excluded. A request-log path left over from the temporary profile split failed startup; subsequent starts used the consolidated profile path. An initial cached-repeat trial and a trial with changing prompt tags were replaced by the fixed, uncached comparison. The runtime requires positive response-store capacities and rejects explicit context-cache capacities with `--no-prefix-reuse`; the final benchmark arguments account for both restrictions. These were harness/setup issues rather than power-limit failures. All trials stayed at or below 350 W.

MTP confirmation at 325 W versus 350 W measured 13.578 versus 12.937 seconds per request (+5.0%), 108.7 versus 114.1 decode tokens/s (-4.8%), 317.2 versus 340.8 W mean GPU draw (-6.9%), and 4.328 versus 4.441 kJ/request (-2.5%). All four fixture variants produced identical output hashes across the two limits. These are the earlier 325 W confirmation results; the final user-selected 300 W setting is documented below.

The actual START.bat launcher was verified after writing power-limit.json: it applied 325 W, served the two correctly named model entries, and restored 350 W after a keypress stopped the server. Final nvidia-smi and process/port checks confirmed restoration and cleanup. No tests exceeded the original 350 W cap, and no changes were committed or pushed.

### Follow-up: 300, 310 and 315 W

The user requested finer comparisons around 300 W. DFlash 310/315 W and MTP 300/310/315 W were tested using the same fixed, uncached protocol, with one discarded warmup and three measured requests per block. Output hashes remain identical within each preset across all tested limits. The user initially selected 310 W after reviewing these results, then changed the selection to 300 W after comparing absolute request-time differences. The user subsequently selected 315 W (90% of the original 350 W limit); power-limit.json now enables 315 W for both presets. All benchmark helpers restored 350 W afterward.

Changes below are relative to that preset's 350 W measurements. Energy is the approximate complete-block GPU energy per request, including warmup, as described above.

| Preset | Limit W | Median request s | Request time increase | Mean GPU draw W | GPU energy saving |
|---|---:|---:|---:|---:|---:|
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

Current power limit: 315 W for every preset in this hardware profile, explicitly selected by the user. START.bat applies this machine-local setting on startup and restores the limit captured at startup on exit.

## Swift 1.5 addition

Swift uses the same native Windows NInfer 0.12.0 runtime. The selected [3090 W4A16 v3 artifact](https://huggingface.co/hamixdd/Swift-1.5-Qwen3.8-27B-W4A16-RTX3090-NInfer-v3/tree/67a485e4afc1b83471bceba14637766b117a652e) is pinned to revision `67a485e4afc1b83471bceba14637766b117a652e`. Original filename: `Swift-1.5-Qwen3.8-27b.ninfer`; local file: `models/Swift-1.5-Qwen3.8-27b.ninfer`; size: 20,437,521,664 bytes; verified SHA256: `7a8d0c2f73126e12cadf27dc79bbd6da7f72a0130f4346e1cfec7328cc9783d2`. Its license, notices, model card and conversion manifest are saved beside the weights. No new runtime installation or NVFP4 download was needed.

The conversion manifest identifies `ukisai/Swift-1.5-Qwen3.8-27b` as the source for text, vision and MTP weights. It contains text, vision, MTP and DFlash2 components, with native 262,144 context. The mixed groupwise recipe contains Q4/Q5/Q8 weights, BF16/FP32 tensors and a Q6 vision patch embedding. The original text output head is Q8; production retains it. `--embedding-q4` reduces the embedding table at load time, matching the existing validated profile. The separate Swift proposal head is Q4 with a 131,072-token shortlist. A proposal shortlist does not restrict the target model's vocabulary. The DFlash2 companion was inherited from Qwen; its acceptance on Swift is measured rather than assumed.

This artifact was selected because it provides all required components in the already installed Ampere runtime, retains more weight precision than the compact 2/3-bit GSQ-RCO alternatives and has published 3090 speed measurements. The author's speed report is not a quality evaluation. The [original Swift card](https://huggingface.co/ukisai/Swift-1.5-Qwen3.8-27b) reports separate INT4 evaluations, but those AWQ/AutoRound exports use different recipes and runtimes; they do not establish quality parity for this NInfer quant. Local checks below are deliberately narrow. The artifact author's 2,048 merged-vision-token cap and 8 GiB host-KV recommendation were not copied: this machine keeps the runtime's full vision limit and the established 256 MiB host-KV budget.

### Swift performance sweep at 315 W

All candidates used `rk4v4`, overlay vision, preserved thinking, the original output head, Q4 embeddings, FP16 recurrent state, cuBLAS prefill and concurrency one. The timing fixture uses 20,182 fresh prompt tokens, exactly 512 generated tokens, thinking off, temperature 1/top-p .95/top-k 20 and seed 42. Each engine launch discards one warmup and measures three requests with differing early prefixes; every measured request had zero cached tokens. The 168K K7/K5 and 256K chunk-2048/chunk-4096 K3 finalists were repeated in the same order after intervening candidates. Fixed seeds did not produce identical text across speculation settings.

| Context | Chunk | Speculation | Runs | Total median (range), seconds | Prefill median, tok/s | Decode median, tok/s |
|---|---:|---|---:|---:|---:|---:|
| 168K | 2048 | DFlash2 K7 | 3 | 12.953 (12.844-13.391) | 2203 | 137.0 |
| 168K | 4096 | DFlash2 K5 | 6 | 12.297 (12.063-12.422) | 2370 | 135.5 |
| 168K | 4096 | DFlash2 K7 | 6 | 12.086 (11.953-12.172) | 2378 | 143.4 |
| 168K | 4096 | DFlash2 K9 | 3 | 12.328 (12.281-12.406) | 2371 | 134.9 |
| 256K | 2048 | MTP K3 | 6 | 13.812 (13.797-13.984) | 2235 | 107.5 |
| 256K | 4096 | MTP K3 | 6 | 13.258 (13.156-13.344) | 2374 | 108.7 |
| 256K | 4096 | MTP K4 | 6 | 12.899 (12.703-13.672) | 2381 | 116.3 |

The 168K selection is DFlash2 K7/chunk 4096. For 256K, chunk 4096 improved the repeated K3 median by about 4.0% over 2048. MTP K4 was then repeated and completed feature/coding checks: its pooled median was about 2.7% faster end-to-end and 7.0% faster in decode than chunk-4096/K3, with a wider range. The 256K selection is therefore MTP K4/chunk 4096. The quoted decode rates are fixture-specific, not a universal agent throughput. All candidates retain the same target weight and KV precision; changing speculation does not requantize the target. At temperature 1, different proposal schedules consume randomness differently, and a fixed seed does not identify the same continuation across modes. Tiny correctness samples do not establish an accuracy ranking between MTP, DFlash2 or draft counts.

168K DFlash2 loads 17.7 GiB of weights and reserves approximately 4.39 GiB of runtime memory; 256K MTP loads 16.0 GiB and reserves 5.54 GiB with chunk 4096. Startup CUDA free memory was approximately 826 MiB for both under the measured desktop load. `nvidia-smi` reported roughly 1.0-1.2 GiB free during these runs. Keep other GPU workloads in mind when using these near-capacity presets.

### Swift quality checks and comparison

Three thinking-enabled LRU tasks used a 32,768-token cap and stopped naturally on each selected preset. Swift 168K generated 3,047 / 3,122 / 1,692 tokens and passed independent eviction, get-refresh, update and capacity checks, plus 16 supplied unit tests and two plain test functions. Swift 256K MTP K4 passed the same independent checks and all 24 supplied unit tests. The latter outputs used the same precision as K3. One K3 answer instead removed the newest cache item; the same incorrect final code repeated with chunk 2048. These rejected-candidate results are retained. K4's passing cases do not demonstrate that speculation repaired model accuracy or that future code will be correct.

Matched Qwen-versus-Swift thinking tests at 315 W used the same three prompts, sampling, 168K pool and DFlash2 K7/chunk 4096. Both sets passed the independent checks; Qwen also passed its 20 supplied unit tests. Swift's median time was 18.813 seconds versus Qwen's 31.672 seconds, about 40.6% shorter. Summed generated tokens were 7,861 versus 12,789 (38.5% fewer); summed reasoning tokens were 5,039 versus 10,067 (49.9% fewer). The first Swift answer used more tokens than Qwen and took nearly the same time; the aggregate improvement came from the other two cases. This three-task sample measures local response efficiency, not broad coding quality or a promised speedup on every workload.

The initial ambiguous tool fixture prefixed instructions with `Run tag 2`; one Swift answer interpreted this as a request to run a tagged test and returned both `read_file` and `run_tests`. The harness rejected it and never executed either real tool. The original failure is preserved. A separate three-case fixture explicitly instructed exactly one `read_file` for `src/cache.py`, then waiting for its result; both selected Swift presets passed exact name/path checks and all tool-result round trips with retained reasoning. Tool tests use automatic non-strict function calling; the existing NInfer API restrictions above still apply.

Vision passed the 800x420 number/color/shape image and 1920x1080 code screenshot on both selected Swift presets, with the complete configured KV pools allocated. The main output head remained Q8; no Q4/Q6 target-head override, smaller vision limit or disabled thinking was used to obtain these results.

### Swift near-limit checks

Each selected preset processed one cold synthetic repository, retrieved independent random hexadecimal markers placed at 5%, 50% and 95% depth, then continued with a detailed Python refactor and tests in the same response. Both marker checks passed. Generation was explicitly capped at 2,048 tokens; the sustained-generation threshold was 1,536. Answers were inspected for coherent continuation, but the complete long refactors were not executed as an application benchmark.

| Preset | Actual prompt tokens | Cold prefill, seconds | Prefill, tok/s | Generated tokens | Decode, tok/s | End-to-end, seconds |
|---|---:|---:|---:|---:|---:|---:|
| Swift 168K DFlash2 K7 | 167,706 | 158.143 | 1060.5 | 2,048 | 97.2 | 179.343 |
| Swift 256K MTP K4 | 249,710 | 308.983 | 808.2 | 1,772 | 66.7 | 335.718 |

The 168K answer reached its output cap; the 256K answer stopped naturally. Neither request reused a prefix. The 256K run reported approximately 23,182 MiB GPU use and 1,141 MiB free during prefill, with approximately 4.0 GiB process working set. These results establish near-limit retrieval and meaningful sustained generation on these fixtures, not a demonstrated full 32K answer at near-limit input or arbitrary repository accuracy. Combined near-limit text-plus-image input and video were not evaluated.

Both production presets default to 32,768 output tokens including reasoning. Reserving that complete budget leaves at most 139,264 input tokens for 168K or 229,376 for 256K, before template overhead and including visual tokens. The long tests deliberately requested only 2,048 output tokens to exercise deeper input. No native-context extension or additional target-head requantization was used.

### Swift production route verification

llama-swap v260 validated all four model entries. The actual selected YAML was then tested on port 8080 at 315 W. Both Swift IDs passed streamed arithmetic (`17*19 = 323`) with separate reasoning deltas, exact streamed function-call reconstruction, 20K tool requests and tool-result follow-ups, and both image fixtures. First-token times of approximately 12.6-13.0 seconds for unloaded models included weight loading, rather than arithmetic prompt processing.

The 168K tool follow-up reused 20,501 prompt tokens, prefilled only 47 new tokens in 0.224 seconds and took 3.422 seconds end-to-end. The 256K follow-up reused 20,499, prefilled 47 in 0.262 seconds and took 1.765 seconds end-to-end. Prefix reuse is established for this stable 20K history, not a complete 250K history. A production-route cold 20K/512-output DFlash timing block also completed with zero cache hits and results consistent with the direct-engine sweep.

Unload/reload and Swift-256K-to-Swift-168K switching returned `437` for `19*23`; subsequent switching and route checks on Swift 256K also passed. Switching back to the retained Qwen 168K preset passed, and the exclusive group left exactly one engine before shutdown. Cleanup left no test router or NInfer engine and no listeners on ports 5801 or 8080; GPU use returned to approximately 865 MiB and power to the captured 350 W. The pre-existing Qwen model blocks were compared with the saved backup and retained their contents, with line endings normalized.

### Swift usage and rollback

The existing `llama-swap.yaml` contains all four Qwen/Swift entries in one exclusive GPU group. Existing Qwen IDs and settings are retained. The new client-facing choices are:

| Model ID | Display name | Allocated context | Selected settings |
|---|---|---:|---|
| `swift-1.5-168k` | Swift 1.5 27B 168K | 172,032 | DFlash2 K7, chunk 4096, rk4v4 |
| `swift-1.5-256k` | Swift 1.5 27B 256K | 262,144 | MTP K4, chunk 4096, rk4v4 |

Run `START.bat` and select one of these model IDs in the client. Prefer 168K for response speed and 256K when the conversation needs more input space. Both expose vision, tools, streaming and reasoning with the existing native Windows executable. The hardware profile's machine-local power setting applies 315 W to every entry; benchmark helpers restored the captured 350 W limit after testing. Existing launcher shutdown restores the limit captured at startup.

To return to the original Qwen-only router, remove the two Swift model entries and their two exclusive-group members, or restore the local pre-Swift YAML backup in `logs/2026-10-02/swift-before/`. The original Qwen weights and configs remain available. Machine-specific Swift findings are consolidated here; no separate Swift profile, YAML selector or Markdown document was introduced. Raw experiments and request logs remain local and ignored by Git.

## Follow-up: Qwen 256K MTP K4/chunk 4096

At the user's request, the retained `qwen3.8-27b-256k` entry now uses `--draft-tokens 4` and `--prefill-chunk 4096`, matching Swift's 256K speculation/prefill settings. All other Qwen settings are unchanged, including native 262,144 context, rk4v4 KV, the original output head, preserved thinking, vision, the 32,768 output default and the profile's 315 W running power limit. Qwen 168K remains DFlash2 K7/chunk 4096. The earlier single generated-test failure is not evidence that K4 reduces accuracy; speculation changes sampled continuations without changing the configured target precision.

The four-entry YAML validated. A direct engine check using the updated settings at 315 W passed loading and arithmetic, both image fixtures, and three sequential tool-call/tool-result round trips. After a discarded warmup, three fresh 20,182-token/512-output requests had zero cached tokens and measured 13.203 / 12.641 / 13.063 seconds; median prefill was 2,387 tok/s and median decode 111.7 tok/s. This is one confirmation block, not a new controlled K3-versus-K4 study or a rerun of the complete near-250K test. The engine stopped and the helper restored the captured 350 W limit. The previous YAML is saved locally as `logs/2026-10-02/qwen-before-k4-4096.yaml`. No commit or push was made.

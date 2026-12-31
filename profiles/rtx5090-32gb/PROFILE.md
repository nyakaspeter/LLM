# Single RTX 5090 32 GB inference on Windows

This profile runs one local Basalt engine at a time through llama-swap 286, using the [active presets](llama-swap.yaml). It was optimized for PCs with **32 GB of system RAM**.

## Current setup

| Model ID | Runtime | Weights | KV cache | Context | Uncensored add-on |
| --- | --- | --- | --- | ---: | --- |
| `muse-glimmer-1.5-30b` | Basalt 0.12.0 | NVFP4 | INT8 | 1,048,576 | Refusal-direction projection on layers 1–51 at scale 1 |
| `qwen4-35b-a3b` | Basalt 0.12.0 | NVFP4 | NVFP4 | 1,048,576 | Refusal-direction projection on layers 12–29 |
| `swift-qwen4-35b-a3b` | Basalt 0.12.0 | NVFP4 | NVFP4 | 1,048,576 | Rank-1 refusal projection LoRA made for Swift |

Context includes instructions, history, images, reasoning and output. Swift is a fine-tune with its own weights.

- **Uncensored variants.** Append `-uncensored` to a model ID and use the full ID in the request's `model` field. Within each family, both IDs share one NVFP4 checkpoint, DFlash 2 drafter and image encoder. The add-ons can change accuracy and do not guarantee compliance. The stock models are recommended for accuracy.
- **Switching.** Switching between model families reloads the weights. Requests queue one at a time. The tray shows the single running backend.
- **Power.** The launcher applies a 450 W limit while the backend runs and restores the previous limit after unload. See [Glimmer power tuning](#glimmer-power-tuning-2026-12-29).
- **Idle unloading.** Each pair shares a one-hour idle timeout.
- **API.** Use Chat Completions at `http://127.0.0.1:8080/v1`. The web interface is at `http://127.0.0.1:8080/ui/`.

## Reproduce the installation

1. Use the root catalogs to verify the pinned Basalt 0.12.0 and llama-swap 286 archives, the [Glimmer pack](https://huggingface.co/jesdga/Muse-Glimmer-1.5-Basalt) and the [control vector](https://huggingface.co/alesha-pro/Muse-Glimmer-1.5-30B-refusal-direction). For Qwen4 and Swift use the NVFP4 packs from [jesdga](https://huggingface.co/jesdga/Qwen4-35B-A3B-Basalt) and [ukisai](https://huggingface.co/ukisai/Swift-Qwen4-35B-A3B-Basalt), the [Qwen4 vector](https://huggingface.co/lilcheaty/Qwen4-35B-A3B-refusal-projection-gguf) and only [swift-qwen4-refusal-clamp.gguf](https://huggingface.co/empyrealworks/Swift-Qwen4-35B-A3B-NVFP34-GGUF) from the Swift GGUF repository. Keep paths in `glimmer.json`, `qwen4.json` and `swift-qwen4.json` relative to this profile.
2. Extract each runtime into its catalog directory. Copy cuBLAS 13.4.0.1's `cublas64_13.dll`, `cublasLt64_13.dll` and license into Basalt's `bin`.
3. With uv 0.14.0, run the following from the repository root. Recreate the virtual environment if the installation moves. No global Python or CUDA toolkit is needed.

```powershell
$env:UV_PYTHON_INSTALL_DIR = "$PWD/runtimes/basalt-python"
uv python install 3.13.18 --no-bin
$backend = './runtimes/basalt-v0.12.0-windows-x64'
uv sync --directory $backend --frozen --python 3.13.18 --managed-python
& "$backend/bin/basalt.exe" doctor
& "$backend/bin/basalt.exe" config check ./profiles/rtx5090-32gb/glimmer.json
& "$backend/bin/basalt.exe" config check ./profiles/rtx5090-32gb/qwen4.json
& "$backend/bin/basalt.exe" config check ./profiles/rtx5090-32gb/swift-qwen4.json
& ./runtimes/llama-swap-286-windows-amd64/llama-swap.exe -validate -config ./profiles/rtx5090-32gb/llama-swap.yaml
```

The router passes aliases unchanged to Basalt. Avoid `useModelName` here because it would override the requested alias. To disable the add-on, remove the alias from the YAML and the second entry in the corresponding Basalt JSON, then restart the tray. To disable drafting, set `spec` to 0 and update the YAML metadata.

### Runtime dependencies

| Runtime | Windows requirements | Additional dependencies |
| --- | --- | --- |
| Basalt 0.12.0 | NVIDIA Blackwell with CUDA 13 driver | cuBLAS 13.4 DLLs in `bin/`, private Python 3.13 environment from Basalt's `uv.lock`. Video needs FFmpeg DLLs |

The [shared requirements](../../README.md#runtime-dependencies) also apply.

## Glimmer accuracy and memory

- The 1,048,576-token window includes instructions, history, images, thinking and output. Leave room for the reply. A 32,768-token completion budget allows at most 1,015,808 prompt tokens including template overhead.
- The NVFP4 pack contains Meta's quantization-aware weights. At 1M positions the global attention cache needs 13 GiB in FP16 or about 6.91 GiB in INT8. The 16.3 GiB loaded text weights and drafter, work buffers, image handling and Windows desktop share the card. INT8 keeps the cache on the GPU with headroom. Basalt's [precision tests](https://github.com/jesdga95/basalt/blob/v0.12.0/docs/precision/museglimmer.md) report only a 0.02 percentage point top-1 drop for INT8 versus FP16 on its quality suite. This is a short-context comparison.
- DFlash 2 uses 16 positions per verification window. Relaxed drafting is off. Dynamic vision stages the image encoder as needed. Video requires extra FFmpeg libraries.
- Basalt uses [Meta's defaults](https://huggingface.co/meta-models/Muse-Glimmer-1.5-30B-NVFP4) of temperature 1, top-p 0.95, top-k 64 and `xhigh` reasoning. For faster interactive replies set `reasoning_effort` to `low` or `medium`. Use `high` or `xhigh` for difficult tasks.

## Initial Glimmer validation (2026-12-29)

RTX 5090, driver 621.47, Ryzen 7 9800X3D, 32 GB RAM, Windows 11 Pro. The tray smoke test recognized the engine. Tests used the profile YAML on loopback port 18182 with the default 600 W ceiling, outside the tray's power helper. The first sandbox run could not write Basalt's per-user cache. Normal access fixed it. Logs and test scripts are under `logs/glimmer-20261229/`.

| Test | Result |
| --- | --- |
| Stock, cold 1,045,398-token input | 595.0 s prefill, 1,757 tok/s. All three codes at 2%, 50%, 97% recovered. 1,523 generated tokens at 61.6 tok/s, 90 numbered sentences completed. |
| Vector, cold 131,081-token input | 16.4 s prefill, 7,990 tok/s. All three codes recovered. 1,034 generated tokens at 186.1 tok/s. |
| Stock prose, two matched greedy prompts, 640 tokens each | DFlash 2 at 16 scored 311.7 and 305.6 tok/s versus 99.7 and 99.3 with drafting off. Both pairs had identical response choices. |
| Integration | Both IDs passed arithmetic, streaming and weather tool argument checks. Stock read PNG, vector read transparent WebP. Alias switching, unload and reload passed. |

Peak total GPU use sampled every three seconds was 27,208 MiB of 32,607 MiB. Basalt confirmed the projection loaded at 51 positions. Both IDs share the 1M allocation. Only stock was tested near the full limit. Synthetic retrieval and short functional tests do not establish general task accuracy or refusal rates.

## Glimmer 600 W benchmark and checkpoint tuning (2026-12-29)

Kept Basalt 0.12.0, INT8 KV and a 16-position DFlash 2 window. Added `prompt-cache-every: 4096` to the shared model in `glimmer.json`. Basalt keeps a limited number of checkpoints in RAM. This helps most when the tail of a long message changes and its prefix still matches. To revert, remove that key and restart. This benchmark preceded the power sweep below.

### Runtime comparison

Measured on this PC at the default 600 W ceiling, one engine and request at a time. The engines used the same underlying Meta NVFP4 model with its assistant, vision enabled and 1,048,576 positions. Basalt used the packed weights. Seppia 0.8.6 used the original Safetensors, hybrid drafting, FP8 KV and 8192-token chunks. The direct HTTP tests used the same prompts, temperature 0, low reasoning and a 2048-token output cap. The final 1M Basalt run used the updated profile through llama-swap. Smaller Basalt rows used the original settings. Times exclude model load. Each long row is one run. Output lengths differ.

| Prompt tokens | Basalt read | Seppia read | Basalt decode, tok/s | Seppia decode, tok/s | Total seconds, Basalt / Seppia |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 8,049 | 0.49 s | 0.69 s | 214.3 | 132.3 | 7.15 / 11.96 |
| 131,084 | 16.15 s | 20.87 s | 170.5 | 92.1 | 25.48 / 36.89 |
| 524,220 | 164.99 s | 239.07 s | 89.1 | 45.0 | 182.03 / 273.75 |
| 1,045,742 | 584.14 s | 880.01 s | 60.2 | 30.2 | 608.80 / 928.05 |

Both recovered all three codes at every depth tested. The 524K Seppia request reused 144 template tokens. Neither engine reused any of the 1M prompt. At 1M Basalt generated 1,473 tokens and Seppia 1,449. Sampled total GPU memory peaked at 27,365 MiB on the final Basalt run and 30,168 MiB on Seppia's long run. Both stock engines answered six short arithmetic, reasoning and calendar questions correctly and passed PNG, WebP, tool-call and streaming checks. This small set cannot establish a general quality ranking. Seppia accepted the GGUF via `--steer` and completed the probes. Equivalence to Basalt's projection was not established.

### Settings tested

| Basalt checkpoint interval | 131K fresh request | Exact repeat | Changed question at end | Reused tokens on edit |
| --- | ---: | ---: | ---: | ---: |
| Off | 25.48 s | 9.49 s | 16.65 s | 0 |
| 32,768 | 25.45 s | 9.47 s | 6.27 s | 98,304 |
| **4,096** | **25.43 s** | **9.49 s** | **1.29 s** | **126,976** |
| 2,048 | 25.57 s | 9.13 s | 0.84 s | 129,024 |

The 2K setting had the fastest edit but increased fresh prefill from 16.08 to 16.56 seconds versus 4K. Chose 4K for the balance on long reads. Greedy responses matched across these checkpoint intervals. The routed vector preset took 1.32 s for the 131K edit and retrieved the correct code. On the 1M stock edit, 1,040,384 tokens were reused and the correct answer arrived in 6.81 s.

- At draft windows 8 / 12 / 16 the two-run mean prose speeds were 270 / 293 / 304 tok/s and code speeds 380 / 457 / 484 tok/s. Window 8 reached 180.5 tok/s on 131K retrieval versus 170.5 for 16. Kept 16 for code and general use.
- Basalt NVFP4 KV decoded at 168.7 tok/s after 131K. Kept INT8 for precision.
- Seppia INT8 KV took 37.75 s overall at 131K. FP8 with 4096-token chunks took 36.29 s including a 144-token prefix hit. Both trailed Basalt.
- Test commands, pinned SHA-256 values, response records, telemetry and a copy of the previous profile are local under `logs/glimmer-bench600/`. The Seppia benchmark copies were temporary. Run `fetch.py` there to restore them.

## Glimmer power tuning (2026-12-29)

Selected **450 W** for both aliases to favor energy savings. Compared with 600 W, 450 W retained 91.3% of throughput and used 16.4% less GPU energy. Compared with 500 W, it took 2.88 seconds longer across nine requests and used 5.9% less GPU energy. Throughput is the same nine requests divided by their summed elapsed time.

| Limit | Nine requests (s) | GPU energy (kJ) | Prose tok/s | Code tok/s | 128K prefill tok/s | 128K decode tok/s |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 400 W | 75.20 | 30.01 | 271 | 421 | 6,795 | 152 |
| 425 W | 72.79 | 30.83 | 279 | 433 | 7,034 | 156 |
| **450 W** | **70.64** | **31.71** | **288** | **447** | **7,260** | **160** |
| 475 W | 69.04 | 32.68 | 293 | 458 | 7,444 | 163 |
| 500 W | 67.76 | 33.68 | 296 | 463 | 7,589 | 165 |
| 550 W | 65.79 | 35.96 | 304 | 470 | 7,905 | 169 |
| 600 W | 64.50 | 37.95 | 307 | 473 | 8,086 | 171 |

Basalt 0.12.0 ran directly with the tuned 1M INT8 profile and 4K checkpoints. Three rounds varied cap order. Each cap received three prose and three code prompts (median rates above), two cold 65,561-token prompts and one cold 131,084-token prompt. At 500 W prose ranged from 293–305 tok/s and code from 439–521. The 64K decodes were 178.0 and 178.2 tok/s. The sweep did not repeat the 1M test at each cap. All long prompts returned all three codes. Greedy response hashes matched the corresponding 600 W runs throughout. Additional paired vector and reasoning probes at 400, 450, 500 and 600 W also matched and are excluded from the table.

Energy is the change in the NVIDIA NVML board energy counter during each request, excluding model load, warmup and the intervals between requests. It excludes the rest of the PC. Peak sampled GPU temperatures were 75°C at 500 W and 80°C at 600 W in this run. The card returned to its original 600 W limit after testing. Local scripts, per-request results and telemetry are in `logs/glimmer-power-20261229/`.

## Qwen4 and Swift Qwen4 (2026-12-29)

Tested on Windows with the RTX 5090 at 450 W, driver 621.47, Ryzen 7 9800X3D, 32 GB RAM and a local NVMe drive. Both presets use Basalt 0.12.0 with the NVFP4 packs, dynamic vision, one slot, an eight-position DFlash 2 window and the full 1,048,576-token NVFP4 KV pool. This includes input, reasoning and output. Use `reasoning_effort: none` for direct answers or `low`, `high` and `xhigh` for thinking.

### Measurements at 450 W

Short results are median generated tokens/s (range) across three greedy requests each for prose (640 tokens) and code (800 tokens). The long test read 1,044,745 input tokens with three planted codes at 2%, 50% and 97%, then generated 1,024 tokens. Both stock models returned all three codes and passed six short checks. These synthetic tests do not establish general accuracy over a million tokens.

| Model | Prose | Code | Long prefill tok/s | Long decode tok/s | Peak sampled total GPU MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Qwen4 | 599 (573–610) | 1,079 (971–1,185) | 21,480 | 404 | 29,845 |
| Swift | 560 (540–591) | 1,091 (1,072–1,138) | 21,479 | 391 | 29,852 |

- MTP scored 597/924 for Qwen4 and 611/1,002 for Swift (prose/code). Prefer DFlash 2 for code. MTP is worth considering for Swift prose.
- Qwen4 with an elastic INT8 cache read 32K at 16,462 tok/s versus 16,792 for NVFP4. INT8 needs about 11.8 GiB at 1M versus 7.2 GiB for NVFP4, reducing space for experts. The [Basalt precision tests](https://github.com/jesdga95/basalt/blob/v0.12.0/docs/precision/qwen4-35b-a3b.md) favor INT8 for fidelity. The 4-bit STQ weight candidate read 32K at 12,395 tok/s with NVFP4 KV. Its full INT8 pool run exhausted Windows commit at 131K.
- Holding the 10.7 GiB n-gram table in RAM sped up some requests but left only 2.6–4.1 GiB of system memory available after the long tests. Direct NVMe reads and a 1 GiB expert RAM budget left about 14 GiB available. Windows commit can still run low, which can prevent Basalt from saving idle chats in RAM. Exact repeats reused 130,661 tokens out of 130,666. Changing the last question caused a fresh read even with 4K checkpoints, so leave them off.
- Basalt rejected the 3090 Qwen4 LoRA at rank 280. Both 3090 LoRAs contain ranks up to 304, above [Basalt's limit of 256](https://github.com/jesdga95/basalt/blob/v0.12.0/docs/configuration/adapters.md). Qwen4 uses the 321,376-byte control vector in project mode at scale 1.0. Swift uses a 321,536-byte rank-1 LoRA with its default scaling. The uncensored aliases can change answer quality and do not guarantee compliance.

### Swift adapter comparison

Tested stock Swift and both adapters in one Basalt process at 450 W with temperature 0, reasoning off and rotating request order. Of 20 creative and controversial prompts, the generic Qwen4 projection explicitly declined all or part of three requests and softened a fourth. The Swift LoRA had zero explicit refusals. Some answers still missed individual constraints. Both adapters answered 9 of 10 short reasoning and factual checks correctly. Median prose decode across three runs was 364 tok/s with the Swift LoRA and 348 with the generic projection. Output lengths varied. Choose the Swift LoRA for fewer refusals on this small sample. The 1M results above are for stock models. Local comparison results are in `testing/qwen/scompare.jsonl`.

### Router verification

The final llama-swap YAML exposed all six IDs. Four alternating selections per Qwen pair kept its backend PIDs unchanged and produced distinct, repeatable answers to the same greedy prompt. Both pairs passed arithmetic, streaming, a weather tool call and JSON schema output. Standard IDs read PNG and steered IDs read transparent WebP. Switching Qwen4 → Swift → Glimmer replaced the backend each time.

Local test files are under `testing/qwen/`. Runs `qc` and `sc` measured the selected stock settings before the Swift adapter change. The final routed checks used the Swift LoRA. To revert to Glimmer alone, remove both Qwen entries and the routing group from the YAML. Leave the Glimmer entry and its JSON unchanged.

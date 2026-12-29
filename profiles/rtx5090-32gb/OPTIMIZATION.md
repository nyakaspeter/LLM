# RTX 5090 32 GB — Muse Glimmer 1.5

The 5090 profile runs one local Basalt engine on Windows. The two API IDs share one
NVFP4 checkpoint, one DFlash 2 drafter and one image encoder. They queue requests
one at a time. Use the full ID in the request's `model` field.

| API ID | Behavior |
| --- | --- |
| `muse-glimmer-1.5-30b` | Stock model. Recommended for accuracy. |
| `muse-glimmer-1.5-30b-uncensored` | Same model with the refusal-direction projection on layers 1–51 at scale 1. This can change accuracy and does not guarantee compliance. |

The launcher matches GPU 0 to `rtx5090-32gb` in `profiles/profiles.json`. Start `LLM Server.exe` from the repository root.
The OpenAI API is at http://127.0.0.1:8080/v1 and the UI at http://127.0.0.1:8080/ui/.
The tray shows the single running backend. Both names share a one-hour idle timeout.
The tray applies a 450 W limit while the backend runs and restores the previous limit after unload.

## Accuracy and memory

- The 1,048,576-token window includes instructions, history, images, thinking and output.
  Leave room for the reply. A 32,768-token completion budget allows at most 1,015,808
  prompt tokens including template overhead.
- The NVFP4 pack contains Meta's quantization-aware weights. At 1M positions the global
  attention cache needs 13 GiB in FP16 or about 6.91 GiB in INT8. The 16.3 GiB loaded
  text weights and drafter, work buffers, image handling and Windows desktop share the card.
  INT8 keeps the cache on the GPU with headroom. Basalt's [precision tests](https://github.com/jesdga95/basalt/blob/v0.12.0/docs/precision/museglimmer.md)
  report only a 0.02 percentage point top-1 drop for INT8 versus FP16 on its quality suite.
  This is a short-context comparison.
- DFlash 2 uses 16 positions per verification window. Relaxed drafting is off.
  Dynamic vision stages the image encoder as needed. Video requires extra FFmpeg libraries.
- Basalt uses [Meta's defaults](https://huggingface.co/meta-models/Muse-Glimmer-1.5-30B-NVFP4)
  of temperature 1, top-p 0.95, top-k 64 and `xhigh` reasoning. For faster interactive
  replies set `reasoning_effort` to `low` or `medium`. Use `high` or `xhigh` for difficult tasks.

## Recreate on Windows x64

1. Use the root catalogs to verify the pinned Basalt 0.12.0 and llama-swap 286 archives,
   the [Glimmer pack](https://huggingface.co/jesdga/Muse-Glimmer-1.5-Basalt) and the
   [control vector](https://huggingface.co/alesha-pro/Muse-Glimmer-1.5-30B-refusal-direction).
   Keep the model paths in `glimmer.json` relative to the profile directory.
2. Extract each runtime into its catalog directory. Copy cuBLAS 13.4.0.1's
   `cublas64_13.dll`, `cublasLt64_13.dll` and license into Basalt's `bin`.
3. With uv 0.14.0, run the following from the repository root. Recreate the virtual
   environment if the installation moves. No global Python or CUDA toolkit is needed.

```powershell
$env:UV_PYTHON_INSTALL_DIR = "$PWD/runtimes/basalt-python"
uv python install 3.13.18 --no-bin
$backend = './runtimes/basalt-v0.12.0-windows-x64'
uv sync --directory $backend --frozen --python 3.13.18 --managed-python
& "$backend/bin/basalt.exe" doctor
& "$backend/bin/basalt.exe" config check ./profiles/rtx5090-32gb/glimmer.json
& ./runtimes/llama-swap-286-windows-amd64/llama-swap.exe -validate -config ./profiles/rtx5090-32gb/llama-swap.yaml
```

The router passes aliases unchanged to Basalt. Avoid `useModelName` here because it
would override the requested alias. To disable the add-on, remove the alias from the
YAML and the second entry in `glimmer.json`, then restart the tray. To disable drafting,
set `spec` to 0 and update the YAML metadata.

## Glimmer power tuning, 2026-12-29

Selected **450 W** for both aliases to favor energy savings. Compared with 600 W,
450 W retained 91.3% of throughput and used 16.4% less GPU energy. Compared with
500 W, it took 2.88 seconds longer across nine requests and used 5.9% less GPU
energy. Throughput is the same nine requests divided by their summed elapsed time.

| Limit | Nine requests (s) | GPU energy (kJ) | Prose tok/s | Code tok/s | 128K prefill tok/s | 128K decode tok/s |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 400 W | 75.20 | 30.01 | 271 | 421 | 6,795 | 152 |
| 425 W | 72.79 | 30.83 | 279 | 433 | 7,034 | 156 |
| **450 W** | **70.64** | **31.71** | **288** | **447** | **7,260** | **160** |
| 475 W | 69.04 | 32.68 | 293 | 458 | 7,444 | 163 |
| 500 W | 67.76 | 33.68 | 296 | 463 | 7,589 | 165 |
| 550 W | 65.79 | 35.96 | 304 | 470 | 7,905 | 169 |
| 600 W | 64.50 | 37.95 | 307 | 473 | 8,086 | 171 |

Basalt 0.12.0 ran directly with the tuned 1M INT8 profile and 4K checkpoints.
Three rounds varied cap order. Each cap received three prose and three code prompts
(median rates above), two cold 65,561-token prompts and one cold 131,084-token prompt.
At 500 W prose ranged from 293–305 tok/s and code from 439–521. The 64K decodes
were 178.0 and 178.2 tok/s. The sweep did not repeat the 1M test at each cap.
All long prompts returned all three codes. Greedy response hashes matched the
corresponding 600 W runs throughout. Additional paired vector and reasoning probes
at 400, 450, 500 and 600 W also matched and are excluded from the table.

Energy is the change in the NVIDIA NVML board energy counter during each request,
excluding model load, warmup and the intervals between requests. It excludes the rest
of the PC. Peak sampled GPU temperatures were 75°C at 500 W and 80°C at 600 W
in this run. The card returned to its original 600 W limit after testing.
Local scripts, per-request results and telemetry are in `logs/glimmer-power-20261229/`.

## 600 W benchmark and checkpoint tuning, 2026-12-29

Kept Basalt 0.12.0, INT8 KV and a 16-position DFlash 2 window. Added
`prompt-cache-every: 4096` to the shared model in `glimmer.json`. Basalt keeps
a limited number of checkpoints in RAM. This helps most when the tail of a long
message changes and its prefix still matches. To revert, remove that key and
restart. This benchmark preceded the power sweep above.

### Runtime comparison

Measured on this PC at the default 600 W ceiling, one engine and request at
a time. The engines used the same underlying Meta NVFP4 model with its assistant,
vision enabled and 1,048,576 positions. Basalt used the packed weights. Seppia
0.8.6 used the original Safetensors, hybrid drafting, FP8 KV and 8192-token chunks.
The direct HTTP tests used the same prompts, temperature 0, low reasoning and
a 2048-token output cap. The final 1M Basalt run used the updated profile through
llama-swap. Smaller Basalt rows used the original settings. Times exclude model load.
Each long row is one run. Output lengths differ.

| Prompt tokens | Basalt read | Seppia read | Basalt decode, tok/s | Seppia decode, tok/s | Total seconds, Basalt / Seppia |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 8,049 | 0.49 s | 0.69 s | 214.3 | 132.3 | 7.15 / 11.96 |
| 131,084 | 16.15 s | 20.87 s | 170.5 | 92.1 | 25.48 / 36.89 |
| 524,220 | 164.99 s | 239.07 s | 89.1 | 45.0 | 182.03 / 273.75 |
| 1,045,742 | 584.14 s | 880.01 s | 60.2 | 30.2 | 608.80 / 928.05 |

Both recovered all three codes at every depth tested. The 524K Seppia request
reused 144 template tokens. Neither engine reused any of the 1M prompt. At 1M
Basalt generated 1,473 tokens and Seppia 1,449. Sampled total GPU memory peaked at
27,365 MiB on the final Basalt run and 30,168 MiB on Seppia's long run.
Both stock engines answered six short arithmetic, reasoning and calendar questions
correctly and passed PNG, WebP, tool-call and streaming checks. This small set
cannot establish a general quality ranking. Seppia accepted the GGUF via `--steer`
and completed the probes. Equivalence to Basalt's projection was not established.

### Settings tested

| Basalt checkpoint interval | 131K fresh request | Exact repeat | Changed question at end | Reused tokens on edit |
| --- | ---: | ---: | ---: | ---: |
| Off | 25.48 s | 9.49 s | 16.65 s | 0 |
| 32,768 | 25.45 s | 9.47 s | 6.27 s | 98,304 |
| **4,096** | **25.43 s** | **9.49 s** | **1.29 s** | **126,976** |
| 2,048 | 25.57 s | 9.13 s | 0.84 s | 129,024 |

The 2K setting had the fastest edit but increased fresh prefill from 16.08 to
16.56 seconds versus 4K. Chose 4K for the balance on long reads. Greedy responses
matched across these checkpoint intervals. The routed vector preset took 1.32 s
for the 131K edit and retrieved the correct code. On the 1M
stock edit, 1,040,384 tokens were reused and the correct answer arrived in 6.81 s.

- At draft windows 8 / 12 / 16 the two-run mean prose speeds were 270 / 293 / 304
  tok/s and code speeds 380 / 457 / 484 tok/s. Window 8 reached 180.5 tok/s on
  131K retrieval versus 170.5 for 16. Kept 16 for code and general use.
- Basalt NVFP4 KV decoded at 168.7 tok/s after 131K. Kept INT8 for precision.
- Seppia INT8 KV took 37.75 s overall at 131K. FP8 with 4096-token chunks took
  36.29 s including a 144-token prefix hit. Both trailed Basalt.
- Test commands, pinned SHA-256 values, response records, telemetry and a copy
  of the previous profile are local under `logs/glimmer-bench600/`. The Seppia
  benchmark copies were temporary. Run `fetch.py` there to restore them.

## Initial local validation, 2026-12-29

RTX 5090, driver 621.47, Ryzen 7 9800X3D, 32 GB RAM, Windows 11 Pro.
The tray smoke test recognized the engine. Tests used the profile YAML on loopback
port 18182 with the default 600 W ceiling, outside the tray's power helper.
The first sandbox run could not write Basalt's per-user cache. Normal access fixed it.
Logs and test scripts are under `logs/glimmer-20261229/`.

| Test | Result |
| --- | --- |
| Stock, cold 1,045,398-token input | 595.0 s prefill, 1,757 tok/s. All three codes at 2%, 50%, 97% recovered. 1,523 generated tokens at 61.6 tok/s, 90 numbered sentences completed. |
| Vector, cold 131,081-token input | 16.4 s prefill, 7,990 tok/s. All three codes recovered. 1,034 generated tokens at 186.1 tok/s. |
| Stock prose, two matched greedy prompts, 640 tokens each | DFlash 2 at 16 scored 311.7 and 305.6 tok/s versus 99.7 and 99.3 with drafting off. Both pairs had identical response choices. |
| Integration | Both IDs passed arithmetic, streaming and weather tool argument checks. Stock read PNG, vector read transparent WebP. Alias switching, unload and reload passed. |

Peak total GPU use sampled every three seconds was 27,208 MiB of 32,607 MiB.
Basalt confirmed the projection loaded at 51 positions. Both IDs share the 1M
allocation. Only stock was tested near the full limit. Synthetic retrieval and
short functional tests do not establish general task accuracy or refusal rates.

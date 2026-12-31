# Single-GPU optimization procedure

The Windows launcher matches NVIDIA GPU 0 to a profile. Size each configuration for one card and measure it with the desktop and usual background applications running.

## Optimization priorities

Require stability under the intended workload. Use the following order to choose among stable configurations, taking the user's recorded requirements for the model and PC into account.

1. **Model quality.** Prefer the strongest model for the workload. Check accuracy before accepting more aggressive weight or KV quantization.
2. **Usable context.** Always aim for at least 256K tokens. Prefer 512K or 1M when the model supports it and the larger window does not significantly reduce performance or answer quality. Count both input and output.
3. **Feature completeness.** Preserve required capabilities, including vision, tools, reasoning, structured output and uncensored variants where applicable.
4. **Inference speed.** Optimize cold prefill, sustained decode and end-to-end latency at typical prompt lengths and near the selected context limit.
5. **Power efficiency.** Improve tokens per joule without a significant performance loss.
6. **Convenience.** Favor instant variant switching, shorter load times and lower disk usage when higher priorities are comparable.

### Decision rules

- Maintain one active configuration per GPU profile. Do not create alternative speed, quality or context presets unless explicitly requested. Keep experimental configurations in the profile's ignored `testing/` directory.
- Assume no other GPU-heavy application runs alongside inference unless the user says otherwise. Keep the desktop and usual background applications running.
- Check recorded preferences and benchmark proven configurations from comparable PCs before accepting a regression. Investigate GPU-specific runtimes and community forks alongside official builds.
- Compare the same prompts at common depths, then test near each finalist's limit with room for output. Include follow-up latency and answer quality. Choose the window whose extra capacity is worth its measured cost for the workload.
- Use measured stability to judge VRAM headroom. A small margin is acceptable if loading, long prompts, generation, vision and switching remain reliable. Avoid arbitrary free-VRAM thresholds.
- Explain significant tradeoffs to the user before choosing a default. Never silently reduce context, quality or features. If the target is out of reach, report what failed and discuss alternatives before lowering it. Record the decision and evidence in the PC's profile.

## Agentic performance targets

Use these as guidelines for one interactive coding agent. When representative tasks are available, use end-to-end time to complete them correctly as the deciding performance metric. Include reasoning, tool calls, retries and follow-ups. Keep tool workloads comparable and report tool execution time separately.

| Metric | Acceptable | Preferred |
| --- | ---: | ---: |
| Sustained decode at typical context | 150 tokens/s | 250+ tokens/s |
| Cold prefill | 5,000 tokens/s | 10,000+ tokens/s |
| Time to first token on a cached follow-up | Under 2 s | Under 0.5 s |
| Sustained decode near the context limit | 100 tokens/s | 200+ tokens/s |
| Prefix cache reuse | Reliable across turns | Nearly all eligible tokens reused |

For typical decode, below 50 tokens/s is too slow for frequent interactive use. Allow 50–100 for demanding reasoning models. Around 100–150 is usable, 150–250 good, 250–350 very good and 350–500 excellent. Expect diminishing returns above 500. Accept lower speeds when a substantially more capable model improves task outcomes.

Once sustained decode reaches 250 tokens/s, favor quality, usable context and reliable caching over further speed gains. With comparable quality and features, prefer 512K at 350 tokens/s over 256K at 500 or 1M at 100. Prefer 1M at 280 over 512K at 350 if follow-ups remain fast. At the same context, reliable caching at 250 can beat repeated prompt processing at 400.

## Plan test rounds

Before testing, give the user an estimated total duration including downloads, setup, model loads, switches and likely retries. If the estimate changes substantially, give an updated estimate. There is no fixed time limit or duration-based approval step. Keep routine checks focused and reuse reliable results.

1. **Check the change.** Reuse comparable results from the same PC. For documentation edits, check the diff and relevant links. For a small preset change, validate the config and test only the affected behavior.
2. **Screen candidates.** Compare the baseline with the most promising challenger. Use a short warmup, a representative prompt and a follow-up that appends a tool result to an unchanged prefix. Check correctness, latency, cache reuse and memory. Stop early on clear failures.
3. **Verify finalists.** Reserve repeated trials, near-limit retrieval, sustained generation and broader feature checks for viable finalists. Run only the relevant parts of the procedures below. Schedule extensive tuning, adapter comparisons and power sweeps separately when justified.

Record what was measured, reused or skipped. A short screening run cannot validate a full context window. If a required check cannot run, keep the current configuration and document what remains unverified.

## Select for the PC and workload

Record the OS, CPU, GPU name, driver, total and available VRAM, system RAM and storage. Establish the intended tasks, languages, tools, vision needs, reasoning modes, latency and context target. Check current model cards, quality evaluations, backend support and measurements on comparable hardware. Shortlist candidates by answer quality, cold prefill, sustained decode, end-to-end latency and memory headroom.

Use resumable downloads and the [repository layout](README.md#files-and-profiles). Pin revisions, preserve original filenames and verify hashes. Add selected files to the shared [model](models/models.json) and [runtime](runtimes/runtimes.json) catalogs.

A fresh clone has no local test suite. Create or adapt harnesses under `profiles/<id>/testing/` for the tokenizer, native context, runtime flags and required features.

## Establish a baseline that fits

Use the active profile's YAML and any referenced backend configs as the baseline. Keep experiments isolated from the running server on a separate loopback port.

Save the active YAML, referenced backend configs, profile registry, launcher, manifests and hardware inventory under `profiles/<id>/logs/<dated-run>/`. Preserve verified artifacts until a replacement passes validation. Check local runtime help and backend compatibility. Start one model at a time and clean up only the test processes you started in a `finally` block. Keep unrelated applications running.

Start with a short context and all required features enabled. Then test the intended window with room for output. Record actual allocations and explain the quality and capacity tradeoffs of the chosen KV precision. Automatic cache sizing and CPU offload cannot extend the model's native context.

### Check memory under load

Record the idle baseline, peak and remaining headroom during model loading, long prefill, sustained decode, vision requests and model switches. Track dedicated and shared GPU memory, available system RAM, Windows committed bytes versus the commit limit, pagefile usage and paging activity. Check for commit exhaustion even when RAM appears available. Correlate latency spikes with paging, CPU offload and runtime warnings. If headroom is marginal, retest with smaller caches or lower host memory budgets before promoting a preset.

### Reuse base weights for uncensored variants

Whenever possible, point both variants to the same base model files on disk and download only the adapter or steering vector needed for the uncensored variant. Reuse those files even when switching variants requires restarting the backend.

### Compare adapter effectiveness

Look for adapters or steering vectors made for the exact checkpoint, including fine-tunes. Compare viable candidates against the unmodified model and a compatible generic alternative. Verify format, rank, target layers and scaling. Hold weights, runtime, sampling and output budgets fixed and rotate the order of variants.

Use the same representative prompts for each variant. Record full and partial refusals separately, with counts and rates. Distinguish refusals from truncation, incorrect answers and missed instructions. Score a separate set of factual, reasoning, coding and tool tasks against known answers. Report any accuracy change from stock, latency, throughput and memory cost. Explain the tradeoff behind the choice and the limits of the sample.

### Switch between standard and uncensored variants without reloading

Whenever possible, expose both variants as separate model IDs backed by one running process and one copy of the base weights in VRAM. Prefer native per-request adapter or steering selection. Verify that the router passes the requested ID through or maps it to the correct setting. An alias alone does not enable an adapter.

Alternate between both IDs through llama-swap while the model is loaded. Check that the backend PID stays the same, logs show no weight reload, and each request uses the intended adapter state. Verify that incompatible KV caches are never reused across variants. Reprocessing a prompt after a switch is distinct from reloading weights. If separate launches are necessary, document the reason and measured switching delay in the profile's optimization notes.

## Tune measured performance

Change one setting at a time. Hold the model, quantization, context, KV precision, features, concurrency and sampling fixed when tuning the runtime. Sweep supported prefill chunk sizes, then speculation mode, draft count and optional proposal head. Check the memory cost of each improvement. For cold prompts, restart or verify that the prefix cache is empty for the test input. Record prefill, cache hits, time to first token and total request time separately.

Use representative tasks, including coding/prose/reasoning as applicable. Include a discarded warmup, repeated finalists, matched seeds/output budgets and alternated candidate order. Record actual output lengths, early stopping, answers, decode rates, end-to-end latency and acceptance statistics. Separate single-request speed from aggregate concurrent throughput. A fixed seed does not guarantee identical continuations across kernel or speculation settings. Prefer repeatable balanced results to a noisy peak. Evaluate task quality as well as tokens/s, especially after weight/KV precision changes.

Measure sustained generation after substantial existing context. Retest prefill after selecting speculation because allocations interact.

### Tune power separately

Check the installed card's supported range, obtain authorization for changes and capture the starting limit. Restore it in a `finally` block and provide a recovery path for interrupted runs. Keep the chosen model settings and workload fixed. Repeat each limit after warmup and record temperatures, actual draw, latency, throughput and any throttling.

Integrate sampled GPU power over elapsed time to get joules. For each phase, divide processed tokens by joules for **tokens per joule**, or divide tokens/s by measured average watts for **performance per watt**. These are equivalent over the same interval. Report prefill and decode separately. Compare total GPU energy and wall time for the same completed workload, including overhead. Select the most efficient limit that meets the workload's latency and throughput needs and verify it on this PC.

## Verify and record

1. Validate the final YAML and backend configs. Check the runtime dependencies in the profile's notes and the [shared ones](README.md#runtime-dependencies). Update the matching table and the catalog for any new helpers. Match the advertised context, output limits and capabilities to the tested settings.
2. Test each client-facing ID through llama-swap. Check representative answers, streaming, reasoning, tool calls, JSON schema and the input formats clients use. Include PNG, JPEG, GIF, transparent WebP, image URLs and video where supported. Document unsupported inputs.
3. Test retrieval at several depths near the context limit using the model's tokenizer. Reserve output space and measure sustained generation afterward. State which variants were tested and avoid generalizing from retrieval alone.
4. Test switching, unload, reload and power restoration. Use `globalTTL: 3600` for one-hour idle unloading and check per-model overrides. Measure idle power before and after unload if energy savings matter.
5. Keep hashes, commands, raw prompts, outputs, failure logs and rollback paths in the local run folder. Summarize candidate results, repeated-run spread, quality checks, limitations and memory headroom in the profile's `PROFILE.md`.
6. If verification fails, restore the working baseline and keep the evidence. Otherwise update the profile's YAML, backend configs and [registry entry](profiles/profiles.json). Preserve IDs for retained models and give replacements accurate names.

### Profile notes layout

Use the same structure in every profile's `PROFILE.md`:

1. **Title and introduction.** `# Single <GPU> <VRAM> inference on Windows` and a few sentences, including the system RAM the profile was optimized for.
2. **Current setup.** One table with model ID, runtime, weights, KV cache, context and uncensored add-on, followed by short notes on variants, power and the API.
3. **Reproduce the installation.** Files, runtimes and settings needed to rebuild the profile, with a **Runtime dependencies** table for its engines.
4. **Test notes.** One section per test round, oldest first, with the date in the heading as `## Topic (YYYY-MM-DD)`. Move retired setups to a collapsed section at the end.

Write each paragraph on one line. Update the current setup whenever a new test round changes it.

## Clean up unused models and runtimes

After the selected configuration passes validation, stop temporary engines and downloads. Check `models/`, `runtimes/` and local testing, log and audit folders for rejected candidates, superseded versions, duplicate weights, partial downloads, archives and temporary installation caches.

1. Check all profiles, backend configs and launcher dependencies before deleting files. Preserve shared weights, adapters, runtime dependencies, rollback files and benchmark evidence. Keep catalog entries needed by other PCs.
2. Verify each target path. Remove confirmed unused files and runtime directories, then remove newly empty folders from the bottom up. Check hard links in test clones and avoid following symlinks or junctions into shared directories.
3. Revalidate the retained profiles on this PC and smoke-test model loading. Record what was removed and the actual disk space reclaimed.

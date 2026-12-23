# Optimization procedure

## Select for the PC and workload

Inspect OS, CPU, GPU(s), driver, total/free VRAM, RAM, storage and normal background load. Establish intended tasks, languages, tools, vision, reasoning, latency and desired context. Research current primary model cards, quality evaluations, supported backends and comparable hardware measurements. Choose a small shortlist balancing answer quality, cold prefill, sustained decode, end-to-end latency and memory headroom. Do not assume a specific model family, GPU vendor, quantization, backend or context target. Check multi-GPU support before assuming VRAM can be pooled.

Download only suitable candidates. Store each model in models/<owner>/<repository>/ (its catalog source). Preserve original filenames, including supporting files, pin revisions, verify hashes and record selected artifacts in the shared models/downloads.json and runtimes/downloads.json catalogs. Reusable model/backend configurations and hardware-specific OPTIMIZATION.md notes belong under profiles/<hardware>/. Shared artifact catalogs live under models/ and runtimes/. Test scripts, fixtures and results are per-PC files under ignored profiles/<pc-or-hardware>/testing/ or profiles/<pc-or-hardware>/logs/<run>/. Create or adapt harnesses for the selected tokenizer, native context, runtime flags and features before executing them. A fresh clone does not include this PC's test suite.

## Establish a baseline that fits

Keep download catalogs limited to artifact identification, retrieval and verification fields, as specified in README.md. Store profile selection and settings in YAML, and explanations and benchmark results in profile documentation; do not duplicate them in the JSON catalogs.

Save the active YAML, shared launcher, manifests and hardware inventory under profiles/<pc-or-hardware>/logs/<dated-run>/. Preserve existing verified artifacts until a replacement passes verification. Inspect local runtime help and backend compatibility. Distinguish unsupported kernels, occupied ports, timeouts, host RAM failures and GPU out-of-memory. Start one model at a time; retain logs and clean up exact test processes in finally blocks. Do not close unrelated applications.

Keep required features enabled during fit testing. Establish basic compatibility with a small context, then test the intended context with output space. Choose context/KV precision for the workload and hardware; explain quality/capability tradeoffs. Auto KV capacity and CPU offload semantics vary by backend and do not extend native context. Record actual allocations and memory headroom under normal use, not just startup success. Do not assume the 5090 profile's settings fit another GPU.

## Tune measured performance

Hold model, quantization, context, KV precision, features, concurrency and sampling fixed while comparing candidates. Sweep supported prefill chunk sizes, then speculation mode/count and optional proposal head where supported. Confirm larger allocations improve performance enough to justify memory cost. Restart or use verified unique-prefix isolation for cold prompts. Distinguish fresh prefill, prefix cache hits, server time to first token and total request time.

Use representative tasks, including coding/prose/reasoning as applicable. Include a discarded warmup, repeated finalists, matched seeds/output budgets and alternated candidate order. Record actual output lengths, early stopping, answers, decode rates, end-to-end latency and acceptance statistics. Separate single-request speed from aggregate concurrent throughput. A fixed seed does not guarantee identical continuations across kernel or speculation settings. Prefer repeatable balanced results to a noisy peak. Evaluate task quality as well as tokens/s, especially after weight/KV precision changes.

Measure sustained generation after substantial existing context; short-prompt speed is not a full-context guarantee. Retest prefill after selecting speculation because allocations interact. Power/clock tuning is a separate experiment: query the actual GPU's supported range, obtain appropriate authorization, capture the original setting, restore it in finally and retain a cleanup path. Never reuse a wattage tuned on another GPU model, and check it on each card: default and maximum limits differ between cards of the same model.

## Verify and record

Use `globalTTL: 3600` in each profile's llama-swap YAML to unload models after one hour idle. Check for per-model `ttl` overrides when changing this policy. Unloading frees VRAM and process memory; the next request reloads the model and rebuilds inference caches. Measure idle power before and after unloading if energy savings matter, since memory residency alone does not establish power consumption.

Validate the active router YAML. Update context metadata and output limits consistently with selected capabilities. Test the actual production route: arithmetic, representative answers, streaming, model switching and each requested supported feature such as images, tools or reasoning. Use tokenizer-appropriate near-limit retrieval at several depths with output room, then sustained long-context generation. A short retrieval answer establishes retrieval only, not general quality or long-context decode speed. Test load/unload cycles when memory is marginal.

On failure retain evidence and restore the verified baseline. Leave no temporary engines running. Record hardware/runtime/model hashes, complete final arguments, achieved context/precision/features, candidate tables, repeated-run spread, failures, quality checks, memory headroom and rollback paths under profiles/<pc-or-hardware>/logs/<run>/. Keep raw prompts/results local. Store reusable reviewed configurations and hardware-specific notes in clearly scoped profiles/<hardware>/ folders; track each profile's power-limit.json with its GPU model name and tested limit, and sync the profile's single llama-swap.yaml deliberately. Preserve existing IDs when retaining a model; accurately name replacements. Review changes to each PC's profile before committing or pulling them.

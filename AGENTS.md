# Instructions for assistants

This repo runs local models on single-GPU Windows PCs. Each PC has its own profile under `profiles/<id>/`, matched by GPU name in [profiles/profiles.json](profiles/profiles.json).

- **Pull first.** Before starting any work in this repo, run `git pull --ff-only` and read the new commits. If it fails or local edits are in the way, keep the local work and tell the user before continuing.
- **Models, runtimes or presets.** Before changing or testing them, read [OPTIMIZATION.md](OPTIMIZATION.md) and the `PROFILE.md` of this PC's profile. Follow the shared procedure and record the results in the profile.
- **Updating a PC.** Follow [Update an existing PC](README.md#update-an-existing-pc) and the matching [changelog](CHANGELOG.md) entries.
- **Launcher.** Read [app/README.md](app/README.md) before changing anything in `app/`.
- **Scope.** Change only the profile of the PC you are on. Leave edits uncommitted for review. Only commit or push when explicitly requested.
- **Test estimates.** Before testing, tell the user how long the planned round is likely to take, including downloads and setup. No time limit or separate approval applies based on duration alone. After a small change, run a short check and write down what was not repeated.
- **Test files.** Keep harnesses, private prompts, raw results and backups in the profile's ignored `testing/` and `logs/` folders.
- **Documentation.** Keep the main README general. Profile details, measurements and engine limits belong in the profile's `PROFILE.md`. The README's profile table is the only exception. Keep it in sync with each profile's current setup.

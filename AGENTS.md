# ISS2000 Recompiled — agent guide

Native PC port of International Superstar Soccer 2000 (N64) by static recompilation.
Paths are relative to the repository root. Before changing code, read the design in
`docs/superpowers/specs/`, the latest record in `docs/releases/`, and the relevant
notes in `docs/research/`. Dated records are evidence, not current instructions.

## Repository rules

- Work on `codex/` branches. Run `git status --short` first and preserve existing work.
- Commit as `djultra64 <329694832+djultra64@users.noreply.github.com>`. Preserve
  upstream authorship, licenses and notices. Write documentation in English.
- Keep private ROMs, extracted assets, generated original game code, saves and captures
  under ignored `.local/`; never publish them. Preserve older portable folders and user data.
- Never put personal paths, usernames, hostnames or addresses in tracked files.
- Analyze ISS2000 directly. Other recomps are workflow and structure references only: do
  not compare their game binaries or transfer game-specific patches.
- Never replace original functions with success stubs. A native diagnostic is not a playable game.
- Keep the README status line exactly `In development... SO-MANY-ALIGNMENT-ISSUES!`
  until the owner changes it.

## Product requirements

- Proper 16:9, rendering up to 4K, interpolated 120 fps with original simulation timing,
  Expansion Pak (8 MiB RDRAM), four controller ports and per-port rumble.
- Separate portable Linux and Windows folders. Prompt for the user's ROM on first launch;
  keep configuration, saves and imported data beside the executable. Work on Linux
  first; build and package Windows at the final stage.
- All UI text is English. Save flows use PC game/save terms, never Controller Pak, Rumble Pak
  or Game Notes. Saving and vibration work together without an accessory choice. Keep
  genuine saves, confirmations and meaningful error/recovery choices.
- Controller prompts use the original game's text/sprite rendering and active-device
  glyphs. Do not add an independent controls overlay or host footer.
- Player names use documented 1999–2000 internationals. Exceptions need owner approval and
  an entry in `docs/research/pal-real-player-names.md`.

## Controls (final decision)

- Six host choices per player: PS1 Types 1–4, Type 5 (adapted current eFootball layout) and
  Free. Keep them separate from the genuine N64 three-profile table.
- Use the authentic pre-match/Training controller screen, not raw N64-button remapping. Free
  edits football actions; Start confirms, with an explicit footer.
- Keep actions independent of physical button names. Map by physical position, accounting for
  Nintendo face-button swaps. Preserve original Cursor/Keeper behavior.
- Type 5: Pass South, Shoot West, Lob East, Through North, Dash R2, Cursor L1. One-two R1 and
  Curve L2 are ISS adaptations, not a claim of modern compound mechanics.

## Verification

- **Owner rule (2026-12-23):** "Minimize testing. Do not add or run tests unless a written
  justification has been reviewed and approved; prefer verification by code reading and compilation."
- With that approval, `python3 -m unittest discover -s tests -v` is available. Skipped
  integration tests do not verify a game boot.
- Any game execution uses hidden windows or a private headless compositor, never the user's
  desktop. Keep real captures private as evidence; never substitute mockups.
- Do not claim Windows normal-exit, audio or full interactive acceptance without evidence.

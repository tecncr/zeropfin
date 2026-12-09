# ZeroPlay control-mode extensions (proposed upstream change)

[ZeroPlay](https://github.com/HorseyofCoursey/zeroplay), by HorseyofCoursey and contributors, is
the player Zeropfin is built around: it does all the decoding, display and audio work. The changes
below are deliberately small additions to its existing control mode, meant to be offered upstream.

Location: `tecncr/zeroplay`, branch `feat/control-status-events`: a single commit (`0c33c74`)
rebased onto upstream `7e2b5bb` (no merge commits, so it can be proposed upstream as-is).
Files: `src/main.c`, `README.md`. Compiles against Raspbian Trixie's FFmpeg (ARMv6) and Debian
Trixie's arm64 FFmpeg (`scripts/build-pi.sh [--arch arm64] --zeroplay`). Zeropfin 0.0.1 shipped the earlier `49a8ca4`, the same change
on top of upstream `0347d99`, which runs on a Pi 1B.

All additions are backward compatible: existing commands and the `ready`/`ended` events are
unchanged, new output appears only on request, and unknown commands were already ignored.

| Command | Reply / effect |
|---|---|
| `status` | `status <idle\|playing\|paused\|image> <positionMs> <durationMs>` — position is the PTS of the last presented frame (`current_pts`); `durationMs` 0 when unknown |
| `events on` / `events off` | `events on` / `events off`; while on, every `load`/`loadloop`/`loadp`/`loadploop`/`loadat` is acknowledged with `loaded <durationMs>` or `error load` |
| `loadat <positionMs> <path>` | like `load`, starting at the given position (control mode otherwise applies the global `--pos` to every clip) |

Why: without these, a controller cannot tell a failed load from a slow one, cannot report a
trustworthy playback position, and cannot attribute an `ended` event to the right clip after a
quick replacement. Ordering guarantee used by Zeropfin: ZeroPlay writes events in command order, so
an `ended` read before a clip's `loaded`/`error load` belongs to the previous clip.

Manual test on the Pi:
```sh
printf 'events on\nloadat 60000 /home/pi/test.mp4\nstatus\npause\nstatus\nquit\n' | zeroplay --control
# expect: ready, events on, loaded <ms>, status playing ~60000 <ms>, status paused ...
```

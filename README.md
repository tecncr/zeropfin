# Zeropfin

A tiny Jellyfin playback receiver for the original **Raspberry Pi 1 Model B (256 MiB)** and
**Raspberry Pi Zero / Zero W**, driving a composite CRT through
[ZeroPlay](https://github.com/HorseyofCoursey/zeroplay). Your phone is the remote: open the Pi's
web page in your phone's browser, browse your Jellyfin library, and the Pi fetches and plays the video itself.
The phone never carries the stream.

There is also a 64-bit (arm64) build for Raspberry Pi OS 64-bit on a **Pi Zero 2 W, 3 or 4**, for
example as a dedicated HDMI Jellyfin player. Later Pis on a 32-bit OS can use the armhf build. The
**Pi 5 is not supported**: it has no H.264 hardware decoder, which ZeroPlay needs.

| Phone — Home | Now Playing | Details (desktop) |
|---|---|---|
| ![Home](docs/screenshots/iphone-home.png) | ![Now playing](docs/screenshots/iphone-now-playing.png) | ![Details](docs/screenshots/desktop-item.png) |

Screenshots come from the end-to-end test against the fake Jellyfin (gray placeholder artwork).

> **Status — MVP, running on a Raspberry Pi 1 Model B.** Zeropfin 0.0.1, and the 0.0.2 code with
> HTTPS, have been installed and used on a Pi 1B against a real Jellyfin server; see
> [docs/hardware-test-report.md](docs/hardware-test-report.md). CI runs every automated test on
> x86_64 with a mock player and a fake Jellyfin, builds and tests the ARMv6 binaries under qemu
> emulating an ARM1176 CPU, and builds and tests the arm64 binaries on an arm64 runner. The arm64
> build has **not yet run on a Pi** (NEEDS HARDWARE VALIDATION).

## What it does
- Native C11 daemon (`zeropfin`, 132 KiB stripped on ARMv6), libmicrohttpd + libcurl + cJSON. No Node, Python or
  browser on the Pi.
- Supervises one `zeroplay --control` child: play, pause, resume, seek, stop; crash recovery;
  a crash never counts as "watched".
- Jellyfin 10.10+ client: libraries, search, continue watching, next up, latest, series/seasons/
  episodes, artwork, resume points, and playback reporting (start/progress/stop, marks played at EOF).
- **Direct play only, honestly:** H.264 8-bit (Baseline/Main/High, ≤ level 4.1, ≤ 1080p30,
  ≤ 12 Mbps) in MP4/MOV/MKV with AAC/MP3/AC3/FLAC/Opus as the **first** audio track. Everything else
  is refused with the exact reason. No transcoding (yet).
- Loopback **media relay**: ZeroPlay plays `http://127.0.0.1:…/media/<random>`, and the daemon adds
  the Jellyfin authorization header. Tokens never appear in URLs, argv, logs or the browser.
- Position is **verified** with the ZeroPlay fork's `status` extension, otherwise labelled
  **estimated**.
- Mobile-first remote: Vite + Tailwind v4 + Alpine (CSP build), self-hosted Inter, black/white/gray
  with blue as the only accent, no gradients. 33.5 KiB of gzipped JS+CSS.
- Pairing with one-time codes (shown on the TV or printed over SSH), HttpOnly session cookies,
  CSRF/Origin/Host checks, LAN-only by default.

## Quick start (Raspberry Pi OS Lite Trixie, display already working)
Download the zip for your OS from the [releases](https://github.com/tecncr/zeropfin/releases)
(`dpkg --print-architecture` tells you which):
- `zeropfin-<version>-armhf.zip`: Raspberry Pi OS **32-bit**, any Pi from the Pi 1 on.
- `zeropfin-<version>-arm64.zip`: Raspberry Pi OS **64-bit** on a Pi Zero 2 W, 3 or 4.

Each holds a `.deb` with the binaries (including a patched ZeroPlay) and a setup script; apt
fetches the runtime libraries. Nothing is compiled on the Pi.
```sh
unzip zeropfin-<version>-<arch>.zip && cd zeropfin-<version>
sudo ./setup.sh                      # apt-get install ./zeropfin_<version>_<arch>.deb
sudo -u zeropfin zeropfin setup        # Jellyfin URL + account; stores only a token
```
Then open `http://<pi>.local:8080/` in your phone's browser and pair (**Show code on TV**, or
`sudo -u zeropfin zeropfin pair`). For HTTPS with your own certificate, set `tls_cert_file`,
`tls_key_file` and `tls_server_name` ([docs/deployment.md](docs/deployment.md#https)).

## Build from source (developer machine)
Requirements: CMake ≥ 3.25, a C11 compiler, `libmicrohttpd`, GnuTLS, `libcurl` and `cJSON` dev packages;
Node ≥ 22 with pnpm for the web UI; podman (or docker) with qemu-user binfmt for the Pi builds.
```sh
cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure
(cd web && pnpm install --frozen-lockfile && pnpm test && pnpm build && pnpm check:design)
python3 scripts/dev-stack.py         # full stack with mocks: prints URL + pairing code
scripts/build-pi.sh --test --zeroplay ../zeroplay --package --install-test
                                     # Raspbian Trixie armhf build, all tests on emulated ARM1176, .deb
scripts/package.sh                   # dist/zeropfin-<version>-armhf.zip + content checks
scripts/build-pi.sh --arch arm64 --test --zeroplay ../zeroplay --package --install-test
scripts/package.sh arm64             # the same for 64-bit (Debian arm64, emulated Cortex-A53)
```
See [docs/testing.md](docs/testing.md).

## Media constraints
ZeroPlay always plays the first H.264 video, the first audio track and the first embedded
subtitle track (text subtitles are shown automatically). Audio-track selection, external
subtitles, HEVC/AV1/VP9, 10-bit H.264, live TV and HLS are not supported. Large 1080p files are
limited by the Pi 1's 100 Mbit Ethernet / USB bus; measure on your hardware. On a Pi 3 or 4 you can
raise the direct-play limits in `/etc/zeropfin/zeropfin.conf` (ZeroPlay documents H.264 up to
level 4.2).

## Security notes
LAN appliance: never expose it to the Internet. Over plain HTTP, anyone who can sniff the LAN could
steal a session cookie; enable HTTPS (built in, [ADR 0008](docs/adr/0008-https-remote.md)). See
[docs/security.md](docs/security.md).

## Docs
[Architecture](docs/architecture.md) · [API](docs/api.md) · [Security](docs/security.md) ·
[Deployment](docs/deployment.md) · [Testing](docs/testing.md) · [Hardware](docs/hardware.md) ·
[Hardware test report](docs/hardware-test-report.md) · [Plan](docs/implementation-plan.md) ·
[ADRs](docs/adr/)

## Acknowledgments
Zeropfin stands on [ZeroPlay](https://github.com/HorseyofCoursey/zeroplay) by
[HorseyofCoursey](https://github.com/HorseyofCoursey) and its
[contributors](https://github.com/HorseyofCoursey/zeroplay/graphs/contributors). ZeroPlay does all
the heavy lifting: hardware H.264 decoding through V4L2 on the BCM2835, DRM/KMS output that works
on a composite CRT, ALSA audio and A/V sync, and the `--control` mode Zeropfin drives. Without it,
video playback on a 256 MiB Pi 1 would not be possible, and Zeropfin would be little more than a
Jellyfin browser. Zeropfin only adds a small, backward-compatible control-mode extension
([docs/zeroplay-control-extensions.md](docs/zeroplay-control-extensions.md)), kept as a single
commit on top of upstream in [tecncr/zeroplay](https://github.com/tecncr/zeroplay) so it can be
offered back. ZeroPlay is MIT-licensed, © 2026 HorseyofCoursey.

Thanks also to [Jellyfin](https://jellyfin.org), [Inter](https://rsms.me/inter/) by Rasmus
Andersson, [Alpine.js](https://alpinejs.dev), [Tailwind CSS](https://tailwindcss.com),
[GNU libmicrohttpd](https://www.gnu.org/software/libmicrohttpd/), [curl](https://curl.se),
[cJSON](https://github.com/DaveGamble/cJSON), [FFmpeg](https://ffmpeg.org) and the
[Raspbian](https://www.raspbian.org) project, whose ARMv6 archive makes honest Pi 1 builds possible.

## License
MIT; see [LICENSE](LICENSE). Third-party components: [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

Repository: https://github.com/tecncr/zeropfin

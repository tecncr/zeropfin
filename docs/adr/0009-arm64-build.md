# ADR 0009 — arm64 build for 64-bit Raspberry Pi OS

Status: accepted (2026-12-09); not yet run on a Pi

## Context
The armhf package (ADR 0007) targets the Pi 1 and Zero, and its ARMv6 code also runs on every later
Pi with a 32-bit OS. Owners of a Pi Zero 2 W, 3 or 4 who want a dedicated Jellyfin player often run
Raspberry Pi OS **64-bit**, which cannot install armhf packages without multiarch. ZeroPlay
documents 32- and 64-bit support on those boards; on the Pi 4 it uses the V4L2 stateful H.264
decoder. The Pi 5 has no H.264 hardware decoder, and ZeroPlay decodes H.264 only in hardware.

## Decision
- Build a second package, `zeropfin_<version>_arm64.deb`, from the same sources, in its own zip
  `zeropfin-<version>-arm64.zip`. There is still only one product and one configuration file.
- The build root is a **Debian Trixie arm64** rootfs (mmdebstrap, Debian's archive keyring).
  Raspberry Pi OS 64-bit uses Debian's arm64 port plus a small overlay that keeps the same library
  sonames, so `dpkg-shlibdeps` dependencies resolve on the Pi. Debian's arm64 baseline (ARMv8-A)
  runs on the Cortex-A53 of the Pi 3 and Zero 2 W.
- `scripts/build-pi.sh --arch arm64` reuses the armhf flow: build, all ctest suites, ZeroPlay from
  the pinned fork commit, `check-elf.sh` (ELF64 AArch64, standard loader, allowed libraries),
  `.deb`, and an install/purge test. Off an arm64 host it runs under qemu as a Cortex-A53.
- CI runs the build natively on GitHub's `ubuntu-24.04-arm` runner, which is free for public
  repositories, in the same job matrix as armhf. A tag release publishes both zips, both `.deb`s and one
  `SHA256SUMS`.
- `setup.sh` reads the architecture from the bundled `.deb`'s name and refuses a mismatched system.
- The Pi 5 is documented as unsupported rather than offered with software decoding.

## Consequences
- Release CI takes about as long as before: the two jobs run in parallel.
- A hardware report is needed before calling the arm64 build verified (NEEDS HARDWARE VALIDATION).
- The direct-play limits stay conservative (they were set for the Pi 1). Pi 3/4 users can raise
  them in `zeropfin.conf`.

#!/usr/bin/env bash
# Verify an ELF really targets a Raspberry Pi and print the evidence.
#   32-bit (armhf): ARMv6 architecture tag, VFP hard-float calling convention,
#     no NEON or VFPv3+ requirement, so it runs on the Pi 1 / Zero (ARM1176).
#   64-bit (arm64): AArch64 with the standard loader (any 64-bit Pi).
# Also checks that zeropfin links only the expected shared libraries
# (--any-deps skips that, for ZeroPlay).
set -euo pipefail
any_deps=0
if [ "${1:-}" = --any-deps ]; then any_deps=1; shift; fi
bin="$1"
fail() { echo "ELF CHECK FAILED: $*" >&2; exit 1; }

hdr="$(readelf -h "$bin")"
dyn="$(readelf -d "$bin")"
echo "$hdr" | grep -E 'Class|Machine|Flags'

if echo "$hdr" | grep -q 'Machine:.*AArch64'; then
  echo "$hdr" | grep -q 'ELF64' || fail "AArch64 binary that is not ELF64"
  interp="$(readelf -l "$bin" | sed -n 's/.*Requesting program interpreter: \(.*\)]/\1/p')"
  echo "interpreter: $interp"
  [ "$interp" = /lib/ld-linux-aarch64.so.1 ] || fail "unexpected program interpreter $interp"
  kind="AArch64"
  loader='ld-linux-aarch64\.so\.1'
else
  attrs="$(readelf -A "$bin")"
  echo "$attrs" | grep -E 'Tag_CPU_name|Tag_CPU_arch:|Tag_FP_arch|Tag_Advanced_SIMD_arch|Tag_ABI_VFP_args' || true
  echo "$hdr" | grep -q 'ELF32' || fail "not a 32-bit ELF"
  echo "$hdr" | grep -q 'Machine:.*ARM' || fail "not an ARM binary"
  echo "$hdr" | grep -q 'hard-float ABI' || fail "not hard-float"
  echo "$attrs" | grep -Eq 'Tag_CPU_arch: v6(KZ|Z|K)?$' || fail "CPU arch tag is not ARMv6 ($(echo "$attrs" | grep Tag_CPU_arch:))"
  echo "$attrs" | grep -q 'Tag_ABI_VFP_args: VFP registers' || fail "VFP argument passing (armhf) not declared"
  if echo "$attrs" | grep -q 'Tag_Advanced_SIMD_arch: NEON'; then fail "NEON required (not available on ARM1176)"; fi
  if echo "$attrs" | grep -Eq 'Tag_FP_arch: (VFPv3|VFPv4|FP for ARMv8)'; then fail "FPU newer than VFPv2 required"; fi
  kind="ARMv6 hard-float"
  loader='ld-linux-armhf\.so\.3'
fi

echo "NEEDED:"; echo "$dyn" | awk '/NEEDED/ {print "  " $NF}'
[ "$any_deps" = 1 ] && { echo "ELF check passed: $kind ($(basename "$bin"))"; exit 0; }
allowed="^\[(libmicrohttpd\.so\.12|libgnutls\.so\.30|libcurl\.so\.4|libcjson\.so\.1|libc\.so\.6|libm\.so\.6|$loader)\]$"
for lib in $(echo "$dyn" | awk '/NEEDED/ {print $NF}'); do
  [[ "$lib" =~ $allowed ]] || fail "unexpected dependency $lib"
done
echo "ELF check passed: $kind, dependencies OK"

# ADR 0008 — Optional HTTPS for the remote, terminated by libmicrohttpd (GnuTLS)

Status: accepted (2026-12-09)

## Context
The remote used plain HTTP on the LAN. Anyone who can sniff the network could read the session
cookie and control the receiver. The owner wants HTTPS with their own certificate (for example a
wildcard certificate for their domain). Requirements: small, no new services or runtimes on the
Pi, nothing new to compile on a BCM2835, and no silent fallback to plain HTTP.

## Options considered
- **libmicrohttpd's built-in TLS (GnuTLS).** On Raspberry Pi OS, `libmicrohttpd12t64` already
  links `libgnutls30t64`, so GnuTLS is mapped into the daemon today. Enabling it means a few
  daemon options. No new package, no new code path for I/O.
- **A "tiny" TLS library (BearSSL, mbedTLS, wolfSSL).** libmicrohttpd cannot use them, so this
  needs our own TLS socket layer or replacing the HTTP server. It would add a second TLS stack
  (GnuTLS stays loaded through libmicrohttpd and libcurl) plus security-critical glue code to
  maintain.
- **A reverse proxy (Caddy, nginx, stunnel) on the Pi.** Another always-on process on a 256 MiB
  board, and the proxy keeps working when misconfigured in ways the daemon cannot see.

## Decision
- Use libmicrohttpd's TLS. HTTPS is on when `tls_cert_file`, `tls_key_file` and
  `tls_server_name` are set. Then the listener speaks only TLS; there is no plain-HTTP port or
  redirect.
- `src/tls.c` links GnuTLS directly only to check the configuration at startup. The daemon
  **refuses to start** when any of these hold:
  - one of the three settings is missing;
  - the key file is readable or writable by other users;
  - the key does not match the certificate, or is encrypted;
  - the certificate does not cover `tls_server_name` (wildcards are accepted).
- **Certificate dates only produce warnings.** A Pi 1 has no real-time clock, so the time can be
  wrong until NTP synchronises, and refusing to start would lock the owner out.
- **Protocols and ciphers:** TLS 1.3 and 1.2 with AEAD ciphers only. The server prefers
  ChaCha20-Poly1305 (`%SERVER_PRECEDENCE`), because the ARM1176 has no AES instructions and
  ChaCha20 is much cheaper there in software. Current phone browsers support it.
- **Browser rules with HTTPS:** `tls_server_name` becomes an accepted Host name. The session
  cookie gets `Secure`, and state-changing requests must carry an `https://` Origin.
- **Key handling:** the PEM files are read once at startup through one file descriptor (no race
  between the permission check and the read). The key stays in memory for libmicrohttpd and is
  wiped when the daemon stops. `zeropfin status` reports the scheme, the name and the
  certificate's expiry.

## Consequences
- **Dependencies:** the `.deb` now declares `libgnutls30t64` directly (via `dpkg-shlibdeps`). It
  was already installed as a dependency of libmicrohttpd.
- **Renewal:** a renewed certificate needs `systemctl restart zeropfin`, which stops playback.
  Reloading on SIGHUP can come later if renewals turn out to be frequent.
- **Handshake cost on a Pi 1:** not measured yet. An ECDSA P-256 certificate is cheaper than RSA
  on the ARM1176. Keep-alive connections let the remote's polling reuse one handshake.
- **No HSTS header.** With no plain listener and `Secure` cookies it adds little, and it would
  turn an expired or wrong certificate into a hard lock-out.
- **Not supported:** SNI with several certificates, client certificates, OCSP stapling and
  automatic certificate issuance (ACME).

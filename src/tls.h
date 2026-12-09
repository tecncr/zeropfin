/* tls.h — certificate and key loading for the optional HTTPS remote.
 *
 * libmicrohttpd terminates TLS itself (GnuTLS, already a dependency of
 * libmicrohttpd on Raspberry Pi OS). This module only reads the PEM files
 * and refuses a configuration that would fail in the browser or leak the
 * key: missing settings, a key readable by other users, a key that does not
 * match the certificate, or a certificate that does not cover
 * tls_server_name. Expiry only produces warnings: a Pi 1 has no real-time
 * clock, so the time may be wrong until NTP has synchronised. */
#ifndef ZF_TLS_H
#define ZF_TLS_H

#include <stddef.h>
#include <stdint.h>

#include "config.h"

#define ZF_TLS_MAX_PEM (64u * 1024)

typedef struct {
    char *cert_pem; /* NUL-terminated */
    char *key_pem;  /* NUL-terminated; wiped by zf_tls_free */
    int64_t not_after;
} zf_tls_material;

/* GnuTLS priorities for the remote: TLS 1.3 and 1.2 with AEAD ciphers only,
 * ChaCha20-Poly1305 first because the ARM1176 has no AES instructions. */
extern const char ZF_TLS_PRIORITIES[];

/* Returns 0 and fills m, or -1 with an actionable message in err. */
int zf_tls_load(const zf_config *c, zf_tls_material *m, char *err, size_t errcap);
void zf_tls_free(zf_tls_material *m);

#endif

#include "tls.h"

#include <errno.h>
#include <fcntl.h>
#include <gnutls/gnutls.h>
#include <gnutls/x509.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "util.h"

const char ZF_TLS_PRIORITIES[] = "NORMAL:-VERS-ALL:+VERS-TLS1.3:+VERS-TLS1.2:-CIPHER-ALL:+CHACHA20-POLY1305:"
                                 "+AES-128-GCM:+AES-256-GCM:%SERVER_PRECEDENCE";

/* 2023-01-01: earlier "now" means the clock has not been set yet. */
#define CLOCK_SANE_AFTER 1672531200
#define EXPIRY_WARN_SECS (14 * 86400)

/* Read a whole PEM file through one descriptor (no stat/open race). With
 * private_key, refuse files that other users can read or write. */
static char *read_pem(const char *what, const char *path, bool private_key, char *err, size_t errcap)
{
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOCTTY);
    if (fd < 0) {
        if (errno == EACCES)
            zf_fmt(err, errcap, "%s %s is not readable by this user (use group zeropfin, mode 0640)", what, path);
        else
            zf_fmt(err, errcap, "cannot open %s %s: %s", what, path, strerror(errno));
        return NULL;
    }
    struct stat st;
    char *buf = NULL;
    if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode)) {
        zf_fmt(err, errcap, "%s %s is not a regular file", what, path);
        goto out;
    }
    if (private_key && (st.st_mode & (S_IROTH | S_IWOTH))) {
        zf_fmt(err, errcap, "private key %s is accessible to other users; run: chmod 0640 %s", path, path);
        goto out;
    }
    if (st.st_size <= 0 || (uint64_t)st.st_size > ZF_TLS_MAX_PEM) {
        zf_fmt(err, errcap, "%s %s is empty or larger than %u KiB", what, path, ZF_TLS_MAX_PEM / 1024);
        goto out;
    }
    size_t want = (size_t)st.st_size, have = 0;
    buf = malloc(want + 1);
    if (!buf) {
        zf_fmt(err, errcap, "out of memory");
        goto out;
    }
    while (have < want) {
        ssize_t r = read(fd, buf + have, want - have);
        if (r < 0 && errno == EINTR)
            continue;
        if (r <= 0) {
            zf_fmt(err, errcap, "cannot read %s %s", what, path);
            explicit_bzero(buf, want + 1);
            free(buf);
            buf = NULL;
            goto out;
        }
        have += (size_t)r;
    }
    buf[have] = '\0';
out:
    close(fd);
    return buf;
}

static void fmt_date(int64_t t, char *out, size_t cap)
{
    time_t tt = (time_t)t;
    struct tm tm;
    if (!gmtime_r(&tt, &tm) || !strftime(out, cap, "%Y-%m-%d", &tm))
        zf_strcpy(out, cap, "?");
}

int zf_tls_load(const zf_config *c, zf_tls_material *m, char *err, size_t errcap)
{
    memset(m, 0, sizeof *m);
    if (!c->tls_cert_file[0] || !c->tls_key_file[0] || !c->tls_server_name[0]) {
        zf_fmt(err, errcap, "HTTPS needs tls_cert_file, tls_key_file and tls_server_name together");
        return -1;
    }
    m->cert_pem = read_pem("certificate", c->tls_cert_file, false, err, errcap);
    if (!m->cert_pem)
        return -1;
    m->key_pem = read_pem("private key", c->tls_key_file, true, err, errcap);
    if (!m->key_pem) {
        zf_tls_free(m);
        return -1;
    }

    int rc = -1;
    gnutls_x509_crt_t *crts = NULL;
    unsigned ncrts = 0;
    gnutls_certificate_credentials_t cred = NULL;
    gnutls_datum_t cd = {(unsigned char *)m->cert_pem, (unsigned)strlen(m->cert_pem)};
    gnutls_datum_t kd = {(unsigned char *)m->key_pem, (unsigned)strlen(m->key_pem)};

    int g = gnutls_x509_crt_list_import2(&crts, &ncrts, &cd, GNUTLS_X509_FMT_PEM, 0);
    if (g < 0 || ncrts == 0) {
        zf_fmt(err, errcap, "%s: no usable PEM certificate (%s)", c->tls_cert_file,
               g < 0 ? gnutls_strerror(g) : "empty");
        goto done;
    }
    /* The first certificate is the server's; the rest are intermediates. */
    if (!gnutls_x509_crt_check_hostname2(crts[0], c->tls_server_name, 0)) {
        zf_fmt(err, errcap, "certificate %s does not cover tls_server_name %s", c->tls_cert_file, c->tls_server_name);
        goto done;
    }
    /* Also verifies that the key belongs to the certificate. */
    if ((g = gnutls_certificate_allocate_credentials(&cred)) < 0 ||
        (g = gnutls_certificate_set_x509_key_mem2(cred, &cd, &kd, GNUTLS_X509_FMT_PEM, NULL, 0)) < 0) {
        if (g == GNUTLS_E_CERTIFICATE_KEY_MISMATCH)
            zf_fmt(err, errcap, "private key %s does not match certificate %s", c->tls_key_file, c->tls_cert_file);
        else
            zf_fmt(err, errcap, "cannot use key %s (an unencrypted PEM key is required): %s", c->tls_key_file,
                   gnutls_strerror(g));
        goto done;
    }

    time_t now = time(NULL);
    time_t nb = gnutls_x509_crt_get_activation_time(crts[0]);
    m->not_after = (int64_t)gnutls_x509_crt_get_expiration_time(crts[0]);
    char date[16];
    fmt_date(m->not_after, date, sizeof date);
    if (now < CLOCK_SANE_AFTER)
        LOGW("system clock is not set; certificate dates not checked");
    else if (now >= m->not_after)
        LOGW("TLS certificate for %s EXPIRED on %s; browsers will refuse it", c->tls_server_name, date);
    else if (now < nb)
        LOGW("TLS certificate for %s is not valid yet; check the system clock", c->tls_server_name);
    else if (m->not_after - now < EXPIRY_WARN_SECS)
        LOGW("TLS certificate for %s expires on %s; renew it and restart zeropfin", c->tls_server_name, date);
    LOGI("HTTPS enabled for %s (certificate valid until %s)", c->tls_server_name, date);
    rc = 0;
done:
    if (cred)
        gnutls_certificate_free_credentials(cred);
    for (unsigned i = 0; i < ncrts; i++)
        gnutls_x509_crt_deinit(crts[i]);
    gnutls_free(crts);
    if (rc < 0)
        zf_tls_free(m);
    return rc;
}

void zf_tls_free(zf_tls_material *m)
{
    if (m->key_pem) {
        explicit_bzero(m->key_pem, strlen(m->key_pem));
        free(m->key_pem);
    }
    free(m->cert_pem);
    m->cert_pem = m->key_pem = NULL;
}

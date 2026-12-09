# Deployment on Raspberry Pi OS Lite

Targets: Raspberry Pi OS Lite **Trixie** with a display that already works through DRM/KMS
(a composite CRT on the Pi 1, or HDMI). Zeropfin never changes display, KMS or audio configuration.

| Raspberry Pi OS | Pis | Release zip |
|---|---|---|
| 32-bit (`armhf`) | Pi 1 Model B, Zero / Zero W, and any later Pi on a 32-bit OS | `zeropfin-<version>-armhf.zip` |
| 64-bit (`arm64`) | Pi Zero 2 W, 3, 4 | `zeropfin-<version>-arm64.zip` |

`dpkg --print-architecture` shows which one you have. The Pi 5 is not supported: it has no H.264
hardware decoder. The arm64 build passes every automated test but has not yet been tried on a Pi.

## 1. Install a release (recommended — nothing is compiled on the Pi)

Download the zip for your architecture from the GitHub release, copy it to the Pi, then:

```sh
unzip zeropfin-<version>-<arch>.zip && cd zeropfin-<version>
sudo ./setup.sh                        # checksums, then: apt-get install ./zeropfin_<version>_<arch>.deb
sudoedit /etc/zeropfin/zeropfin.conf     # optional: zeroplay_args (analog audio device), port
sudo systemctl restart zeropfin
sudo -u zeropfin zeropfin setup          # Jellyfin URL, username, password (password is not stored)
```

`setup.sh` verifies the bundle and lets apt install the `.deb` together with every runtime library
it declares. The declared list comes from `dpkg-shlibdeps` over both binaries: libmicrohttpd,
libcurl, cJSON, the FFmpeg libraries, libdrm, ALSA and FreeType. The postinst creates the `zeropfin`
system user (in groups `video`, `render` and `audio`) and `/var/lib/zeropfin` (0700), then enables
and starts `zeropfin.service`. You can also skip the script: `sudo apt install ./zeropfin_<version>_<arch>.deb`.

Installed files:
- `/usr/bin/zeropfin`
- `/usr/lib/zeropfin/zeroplay` (the bundled ZeroPlay)
- `/usr/share/zeropfin/web/`
- `/usr/lib/systemd/system/zeropfin.service`
- `/etc/zeropfin/zeropfin.conf` (a conffile, so it's preserved on upgrade)
- `/usr/share/doc/zeropfin/` (including `BUILDINFO`, which records the Zeropfin and ZeroPlay commits)

State lives in `/var/lib/zeropfin/` (credentials and sessions). The runtime socket is
`/run/zeropfin/control.sock`. No Node.js, pnpm or compilers are needed on the Pi.

### ZeroPlay
The package bundles ZeroPlay built from `tecncr/zeroplay` (upstream plus the control-mode status
extensions from ADR 0002) at a private path, so an existing `/usr/local/bin/zeroplay` is never
touched. To use your own build instead, set `zeroplay_path` in `/etc/zeropfin/zeropfin.conf`. Stock
upstream builds also work, with positions reported as "estimated". Check the bundled player by hand
(stop the service first, since only one process can hold the display):
`sudo systemctl stop zeropfin; /usr/lib/zeropfin/zeroplay --control`, then type `load /path/to/test.mp4`.

## 2. Build a release yourself (developer machine or CI)

```sh
(cd web && pnpm install --frozen-lockfile && pnpm build)
scripts/build-pi.sh --test --zeroplay ~/Projects/zeroplay --package --install-test
scripts/package.sh        # dist/zeropfin-<version>-armhf.zip, dist/zeropfin_<version>_armhf.deb, SHA256SUMS
scripts/build-pi.sh --arch arm64 --test --zeroplay ~/Projects/zeroplay --package --install-test
scripts/package.sh arm64  # the same for arm64 (dist/arm64/)
```
Set `ZF_VERSION=x.y.z` for a release version; otherwise the package gets a `0.0.0~dev…` version.
On GitHub, pushing a tag `x.y.z` (or `vx.y.z`) runs the same steps and publishes a release with
`docs/releases/x.y.z.md` as the notes.

## 3. Pair a phone

Open `http://<pi-hostname>.local:8080/` (or the IP; with [HTTPS](#https),
`https://<tls_server_name>:<port>/`) in your phone's browser. Either tap **Show code on TV**, or run
`sudo -u zeropfin zeropfin pair` over SSH, and type the code. Manage remotes with
`zeropfin sessions` / `zeropfin revoke <id|all>`. Optional: add it to your home screen from the browser's menu.

## HTTPS

Zeropfin can serve the remote over HTTPS with your own certificate, for example a wildcard
certificate for your domain. libmicrohttpd handles TLS through GnuTLS, which is already installed
as its dependency, so nothing else runs on the Pi. With HTTPS on, the port speaks only TLS: there
is no plain-HTTP listener and no redirect.

1. Pick a name such as `tv.example.org` and make it resolve to the Pi on your LAN (router or local
   DNS; phones cannot use `/etc/hosts`). The certificate must cover that name; a wildcard like
   `*.example.org` works. An ECDSA P-256 key makes handshakes cheaper on a Pi 1 than RSA.
2. Install the certificate (with any intermediates, leaf first) and the **unencrypted** key:
   ```sh
   sudo install -d -m 0750 -o root -g zeropfin /etc/zeropfin/tls
   sudo install -m 0644 fullchain.pem /etc/zeropfin/tls/fullchain.pem
   sudo install -m 0640 -o root -g zeropfin privkey.pem /etc/zeropfin/tls/privkey.pem
   ```
3. In `/etc/zeropfin/zeropfin.conf`:
   ```ini
   tls_cert_file = /etc/zeropfin/tls/fullchain.pem
   tls_key_file = /etc/zeropfin/tls/privkey.pem
   tls_server_name = tv.example.org
   listen_port = 8443
   ```
4. `sudo systemctl restart zeropfin`, then open `https://tv.example.org:8443/` and pair again:
   sessions from the plain-HTTP origin do not carry over. `journalctl -u zeropfin` shows the
   certificate's expiry, and `zeropfin status` shows it under `remote`.

If anything is wrong, the service stops with an explicit message rather than serving plain HTTP:
a missing setting, a key other users can read, a key that does not match the certificate, or a
certificate that does not cover `tls_server_name`. Expired or not-yet-valid certificates only log
a warning, because a Pi 1 has no clock battery and may boot with the wrong time.

After renewing the certificate, copy the new files and run `sudo systemctl restart zeropfin`
(this stops playback). For a self-signed or private CA, install the CA certificate on the phone and mark it as
trusted in the phone's security settings.

**Port 443** needs a privilege that unprivileged users lack. Either keep 8443, or add a drop-in
with `sudo systemctl edit zeropfin`:
```ini
[Service]
AmbientCapabilities=CAP_NET_BIND_SERVICE
```
and set `listen_port = 443`. ZeroPlay inherits this capability too; it allows only binding
low ports.

## Upgrade

Unzip the new bundle and run `sudo ./setup.sh` again (or `sudo apt install ./zeropfin_<new>_<arch>.deb`).
dpkg keeps a modified `/etc/zeropfin/zeropfin.conf` (asking before replacing it) and never touches
`/var/lib/zeropfin`; the service is restarted. Uninstall: `sudo apt remove zeropfin`; `sudo apt purge
zeropfin` also deletes `/var/lib/zeropfin` (credentials, paired remotes). The system user is kept.

## Troubleshooting

| Symptom | Check |
|---|---|
| Page does not load from the phone | `systemctl status zeropfin`; firewall; same subnet; `listen_address` |
| `421 Misdirected request` | you used a host name not in `allowed_hosts` (or not `tls_server_name`) |
| Service does not start after enabling HTTPS | `journalctl -u zeropfin`: the `HTTPS:` line names the problem (missing setting, key permissions, key/certificate mismatch, name not covered) |
| Browser certificate warning ("connection is not private") | the name you typed is not covered by the certificate, the chain lacks intermediates, the CA is not trusted on the phone, or the Pi's clock is wrong |
| `Forbidden: this receiver only accepts LAN clients` | client address not private; add `allowed_networks` |
| "Jellyfin isn't set up" | `sudo -u zeropfin zeropfin setup`, then it reloads automatically |
| "Jellyfin rejected the stored access token" | token revoked in Jellyfin's Devices page: run setup again |
| Player status `restarting`, error in `zeropfin status` | `journalctl -u zeropfin` shows ZeroPlay's stderr; check `zeroplay_path`, groups `video render audio` (`id zeropfin`), that nothing else (another ZeroPlay, a console app) holds the display |
| No sound on the analog jack | set `zeroplay_args = --audio-device plughw:CARD=Headphones,DEV=0` (see `aplay -L`) |
| Item says "Can't play on this receiver" | the reasons are literal; re-encode to H.264 8-bit ≤ level 4.1 with AAC first audio, or adjust limits after testing |
| Position shows "Estimated" | stock ZeroPlay: install the fork build for verified positions |
| Pairing code shown on TV is unwanted | `pairing_show_on_display = false` |

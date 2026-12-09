# Installing Zeropfin

For Raspberry Pi OS Lite **Trixie** on a Pi whose display (composite or HDMI) already works with
the kernel's DRM/KMS driver:
- `zeropfin-<version>-armhf.zip`: 32-bit OS, on a Pi 1 Model B, Zero / Zero W or any later Pi.
- `zeropfin-<version>-arm64.zip`: 64-bit OS, on a Pi Zero 2 W, 3 or 4 (not yet tried on a Pi).

`dpkg --print-architecture` shows which one you need; `setup.sh` refuses the wrong one. The Pi 5
is not supported (no H.264 hardware decoder).

```sh
unzip zeropfin-<version>-<arch>.zip
cd zeropfin-<version>
sudo ./setup.sh
sudo -u zeropfin zeropfin setup
```

Then open `http://<pi-hostname>.local:8080/` in your phone's browser and pair. To serve the remote over HTTPS
with your own certificate, see "HTTPS" in `/usr/share/doc/zeropfin/deployment.md`.

The bundle contains:
- `zeropfin_<version>_<arch>.deb`, with the Zeropfin daemon, the web remote and a build of
  [ZeroPlay](https://github.com/HorseyofCoursey/zeroplay) by HorseyofCoursey and contributors,
  the player that does the actual decoding and display, with Zeropfin's control-mode extensions,
  installed at `/usr/lib/zeropfin/zeroplay`.
- `setup.sh`, which checks the bundle and installs the package with apt so dependencies are
  resolved.
- `SHA256SUMS`.

You can also install the `.deb` directly: `sudo apt install ./zeropfin_<version>_<arch>.deb`.
Uninstall with `sudo apt remove zeropfin`; `sudo apt purge zeropfin` also deletes credentials and
paired remotes.

Zeropfin never changes your display or audio configuration. Analog audio usually needs
`zeroplay_args = --audio-device plughw:CARD=Headphones,DEV=0` in `/etc/zeropfin/zeropfin.conf`.
Full documentation is in `/usr/share/doc/zeropfin/`.

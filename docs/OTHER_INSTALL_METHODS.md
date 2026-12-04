# Other ways to install the head tracker

The [README](../README.md) shows the easiest way: write the SD card image as it is and set up the Wi-Fi with the tracker's own hotspot. This page has the other ways, for people who want more control:

- [SD card image with settings from Raspberry Pi Imager](#sd-card-image-with-settings-from-raspberry-pi-imager): Wi-Fi, country and a user for development already on the card.
- [Debian packages on your own Raspberry Pi OS](#debian-packages-on-your-own-raspberry-pi-os): add the tracker to a Pi you already use.
- [Building it yourself](#building-it-yourself): for development.

How the parts work is in [How it works](HOW_IT_WORKS.md).

## SD card image with settings from Raspberry Pi Imager

The SD card image is Raspberry Pi OS Lite (trixie, 64-bit) with the head tracker and its Wi-Fi setup already installed. Listed in Imager like this, Imager can put your Wi-Fi and other settings on the card, so the tracker needs no hotspot step:

1. Download `rpi-headtracker-imager.json` from the [releases](https://github.com/torstenknoefel/RPiUSBHeadTracker/releases). It tells [Raspberry Pi Imager](https://www.raspberrypi.com/software/) (version 2) where the image `…-headtracker-<version>.img.xz` is and that it can be customised; Imager downloads the image itself.
2. In Imager: **App Options → Content Repository → Use custom file** and pick `rpi-headtracker-imager.json` (Imager forgets this when it is closed). Then choose **Raspberry Pi 4**, **RPi USB Head Tracker** from the list and your SD card. Imager now offers to customise the card: enter your Wi-Fi there (then the tracker joins it right away) and the Wi-Fi country (the image uses United Kingdom). Leave the hostname empty or `headtrack`. User and SSH are only needed for development.
3. Put the card into the Pi, connect the camera, and plug the Pi's USB‑C port into the PC. The first start takes a minute or two (the card is set up, then the Pi restarts once with the [read-only system](#read-only-system-safe-to-unplug) switched on). Do not unplug it during this first start.
4. With Wi-Fi from Imager the tracker joins your network right away. Without it, the Pi opens its own Wi-Fi **HeadTracker-XXXX** (see the [README](../README.md)).
5. Open **http://headtrack.local** on the PC (or `http://<address of the Pi>`). The PC also shows a new game controller "RaspberryPi Head Tracker".

| The image has | |
|---|---|
| Name on the network | `headtrack` (page at `http://headtrack.local`, port 80; the program itself listens on 18080, which works too) |
| Packages | `rpi-headtracker`, `rpi-headtracker-wifi`, `rpi-headtracker-protect` and `rpi-headtracker-update` (see below) |
| Updates | head tracker and Raspberry Pi OS from the Config page (see [Updates](#updates-from-the-web-page)) |
| Read-only system | on after the first start: the Pi can be unplugged at any time (see below) |
| Wi-Fi country | United Kingdom (GB), changeable in Imager |
| Login | none: user `pi` is locked and SSH is off, unless Imager's customisation sets up a user and SSH (for development: user `ht`, SSH with a public key) |

The image is built by `image/build.sh` with [pi-gen](https://github.com/RPi-Distro/pi-gen) (the tool Raspberry Pi builds its own images with, pinned to the release 2026-10-06): stages 0–2 are Raspberry Pi OS Lite, `image/stage-headtracker` installs the packages and puts port 80 on all addresses. GitHub Actions builds it for every version tag (attached to the release) and when the Package workflow is started by hand (kept as an artifact for 7 days). `image/imager-json.sh` writes `rpi-headtracker-imager.json` next to it, pointing to the image on the release (`"init_format": "cloudinit-rpi"`, because Imager 2 offers its customisation only for images listed like this). To test an image from a run started by hand, write the file yourself with a local path: `image/imager-json.sh <image>.img.xz file:///C:/path/to/<image>.img.xz > test.json`.

## Debian packages on your own Raspberry Pi OS

On a 64-bit Raspberry Pi OS, the Debian package sets everything up: download `rpi-headtracker_<version>+deb12_arm64.deb` (bookworm) or `…+deb13_arm64.deb` (trixie) from the [releases](https://github.com/torstenknoefel/RPiUSBHeadTracker/releases) (packages of every pull request are under the [Package workflow's](https://github.com/torstenknoefel/RPiUSBHeadTracker/actions/workflows/package.yml) runs as artifacts), then:

```bash
sudo apt install ./rpi-headtracker_*_arm64.deb
sudo reboot
```

The restart is needed once, for the USB device mode. Then open `http://<name of the Pi>:18080`.

| The package sets up | Where |
|---|---|
| Program | `/usr/bin/RPiUSBHeadTracker` |
| Web pages, styles, face models, `default.json` | `/usr/share/rpi-headtracker` |
| ONNX Runtime (private copy, found by the program itself) and the joystick script | `/usr/lib/rpi-headtracker` |
| Settings (copied from `default.json` at the first start, then changed by the web page) | `/var/lib/rpi-headtracker/config.json` |
| System user `headtracker` (group `video` for the camera) | |
| Service `rpi-headtracker-gadget`: creates the USB joystick at boot | |
| Service `rpi-headtracker`: runs the program as `headtracker`, restarts it after a crash | |
| udev rule: `/dev/hidg0` belongs to the group `headtracker` | `/usr/lib/udev/rules.d/60-rpi-headtracker.rules` |
| USB device mode (`dtoverlay=dwc2,dr_mode=peripheral`), if not there yet | end of `/boot/firmware/config.txt` |

`journalctl -u rpi-headtracker -f` shows the program's messages. `sudo apt remove rpi-headtracker` removes the program and keeps the settings; `sudo apt purge rpi-headtracker` also removes the settings and the USB device mode line. A development setup from step 7 below (service `headtracker`) is stopped when the package's service starts; remove it with `sudo bash install_service.sh --remove`.

### Wi-Fi setup without a terminal (optional)

The second package, `rpi-headtracker-wifi_<version>+deb12_all.deb` (or `+deb13`), adds the Wi-Fi setup of [step 8](#8-wi-fi-setup-without-a-terminal-optional): when the Pi is on no Wi-Fi network, it opens its own open Wi-Fi **HeadTracker-XXXX**, and a phone that joins it gets the setup page.

```bash
sudo apt install ./rpi-headtracker-wifi_*_all.deb
```

> **Careful:** on a Pi you reach over its Wi-Fi, a lost network makes it open the hotspot instead – it is then reachable only there (or over Ethernet).

| The Wi-Fi package sets up | Where |
|---|---|
| Service `rpi-headtracker-wifi`: opens the hotspot when the Pi is on no network | `/usr/lib/rpi-headtracker/headtracker-wifi.sh` |
| Socket `rpi-headtracker-portal`: port 80 on the hotspot to the web server's port (from the settings) | `/usr/lib/rpi-headtracker/headtracker-portal.sh` |
| On the hotspot every name points to the tracker (setup page opens by itself) | `/etc/NetworkManager/dnsmasq-shared.d/headtracker-captive.conf` |
| Permission for the user `headtracker` to change the Wi-Fi | `/usr/share/polkit-1/rules.d/10-rpi-headtracker-wifi.rules` |

`sudo apt purge rpi-headtracker-wifi` removes it again, including the hotspot connection in NetworkManager. A development setup from step 8 (`install_wifi.sh`) is stopped when the package's services start; remove it with `sudo bash install_wifi.sh --remove`.

### Read-only system: safe to unplug

The third package, `rpi-headtracker-protect`, makes the Pi safe to unplug at any time: nothing on the SD card is written while the tracker runs, so a power cut cannot damage the file systems. The SD card image has it; it is not meant for a Pi used for development.

- The system partition is read-only with a RAM overlay (Raspberry Pi OS's overlay file system, the same as `raspi-config` → Performance → Overlay File System): everything written while the Pi runs (logs, temporary files) is in RAM and gone after a restart. The boot partition is read-only too.
- What has to stay is kept on a small data partition `/data` (64 MB, ext4 with full journalling, so after a power cut a file is either the old or the new one): the tracker's settings (`/var/lib/rpi-headtracker`), the saved Wi-Fi networks (`/etc/NetworkManager/system-connections`). They are mounted from there at their usual places. The Wi-Fi from Raspberry Pi Imager is written once at the first start, before the system becomes read-only, and stays in `/etc/netplan` on the system partition.
- The first start of the image makes `/data` at the end of the card (in the initramfs, right after Raspberry Pi OS has grown the system partition), applies Imager's settings, then switches the read-only system on and restarts once.
- Swap is in RAM only (zram).

```bash
rpi-headtracker-protect status          # read-only now and from the next start
sudo rpi-headtracker-protect off        # writable from the next start (sudo reboot)
sudo rpi-headtracker-protect on         # read-only again from the next start
```

To change the system (install packages, edit files), switch it off, restart, make the change, switch it on and restart. On a Pi without `/data` (installed on an existing card) the package switches nothing on.

### Updates from the web page

The fourth package, `rpi-headtracker-update`, adds an **Updates** card to the Config page (Help explains it). Each update there is gets a checkbox, ticked by default; one **Install** button installs the ticked ones. The SD card image has it.

- **Head tracker:** installs the newest release from GitHub (the packages that are installed, for this Debian release: `+deb12` or `+deb13`). Not possible on a development setup that was not installed from the package.
- **System:** installs the Raspberry Pi OS updates (`apt full-upgrade`, security fixes among them), then restarts.
- **Both ticked:** one run installs the head tracker first, then the system updates, so with the read-only system the tracker goes through its restarts only once (`start all`). If the head tracker turns out to be up to date already, only the system updates are installed.
- Shortly after each start and then once a day, the tracker checks for both (`rpi-headtracker-update-check.timer`; the system check uses its own package lists in RAM and leaves nothing behind). The bar at the top of every page then shows a notice when there is a new head tracker or security fixes; **Check now** checks right away.
- With the [read-only system](#read-only-system-safe-to-unplug) on, nothing can be installed while it runs: the update switches it off and restarts, installs in the normal writable system (`rpi-headtracker-update-resume.service`), switches it on again and restarts once more. This takes a few minutes; do not unplug the Pi meanwhile. A power cut in between is picked up at the next start (after two tries the update is given up and the read-only system switched on again).

The work is done as root by `/usr/lib/rpi-headtracker/headtracker-update.sh` in systemd services (`rpi-headtracker-update@tracker`, `rpi-headtracker-update@system`, `rpi-headtracker-update@all`, `rpi-headtracker-update-check`); a polkit rule (`/usr/share/polkit-1/rules.d/10-rpi-headtracker-update.rules`) lets the program start these four and nothing else. The result of the last update is kept in `/var/lib/rpi-headtracker-update` (on `/data` with the read-only system).

### Building the packages

The packages are built by GitHub Actions (`.github/workflows/package.yml`, files in `debian/`); on a version tag `vX.Y.Z` the packages are attached to that release. To build them on the Pi: `sudo apt install build-essential debhelper dpkg-dev`, then `dpkg-buildpackage -b -us -uc` in the source folder (needs internet: CMake downloads the libraries).

## Building it yourself

To build the program yourself:

### 1. Let the USB port work as a device

Add this line to `/boot/firmware/config.txt` and reboot:

```
dtoverlay=dwc2,dr_mode=peripheral
```

### 2. Install the build tools and libraries

```bash
sudo apt install cmake ninja-build g++ libopencv-dev libcamera-dev libasio-dev
```

CMake 3.24 or newer is needed (bookworm has 3.25).

Optional, for the unit tests:

```bash
sudo apt install libgtest-dev
```

### 3. Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja -C build
```

The first `cmake` run needs an internet connection: it downloads the libraries listed under [Libraries](HOW_IT_WORKS.md#libraries) into `build/_deps`, and the face models into `build/models`. Later builds in the same build folder use these copies.

The NeuralNet face model needs ONNX Runtime. CMake downloads its ready-built library (64-bit ARM Linux only, so a 64-bit Raspberry Pi OS is needed). On other systems, or with `-DRPIHT_NEURALNET=OFF`, the program is built with YuNet only; the Config page then shows NeuralNet as "not built in".

### 4. Create the USB joystick

```bash
sudo bash headtracker_device.sh
```

The PC now finds a new game controller called "RaspberryPi Head Tracker". When the script is started with `sudo`, it gives `/dev/hidg0` to your user, so the program can run without root. You can run the script again at any time; if the joystick is already set up, it does nothing. The setup is lost on reboot; step 7 makes this happen at every start.

### 5. Create the config file

The program reads its settings from `/etc/USBHT.json`, or from the file given with `-c`. Example:

```json
{
   "device": "/dev/hidg0",
   "ip": "0.0.0.0",
   "port": 18080,
   "cam_width": 640,
   "cam_height": 480,
   "cam_framerate": 80.0,
   "cam_verbose": false
}
```

| Key | Meaning |
|---|---|
| `device` | The joystick device created in step 4, normally `/dev/hidg0`. |
| `ip` | Address the web interface listens on. `0.0.0.0` means all network connections of the Pi. Optional. |
| `port` | Port of the web interface. |
| `cam_width`, `cam_height` | Camera picture size in pixels. |
| `cam_framerate` | Camera frames per second. |
| `cam_verbose` | `true` writes detailed camera messages to the log. |
| `track_range_x`, `track_range_y` | Degrees of head turn (X) or tilt (Y) for full joystick deflection. Optional, default 20 for X and 10 for Y. |
| `track_deadzone` | Degrees around the centre that give 0. Optional, default 1.5. |
| `track_curve` | 1 = linear; above 1 finer near the centre and faster towards the edge. Optional, default 1. |
| `track_smoothing` | Smoothing while the head is still, in Hz: lower = calmer, but more lag. Optional, default 1. |
| `track_speed` | How quickly the smoothing lets fast movements through: higher = less lag. Optional, default 0.05. |
| `track_invert_x`, `track_invert_y` | `true` reverses the direction of X or Y. Optional, default `false`. |
| `track_detect_width` | Width in pixels the camera picture is shrunk to for face detection with YuNet; the height keeps the camera's aspect ratio. Larger = steadier, above all up/down, but slower. Optional, default 256. |
| `track_face_crop` | YuNet only: once a face is found, search only a crop around it (2.5 face widths, shrunk to 160 pixels wide) instead of the whole picture. As steady as the whole picture at 256, with less than half the processing time. A face that fills much of the picture, or one not found in the crop, is searched in the whole picture. Optional, default true. Changed on the Config page (Face search), used right away. |
| `track_model` | Face model: `"yunet"` or `"neuralnet"` (see [Head tracking](HOW_IT_WORKS.md#head-tracking)). Optional, default `"yunet"`. |
| `track_threads` | Processor cores the NeuralNet face model uses. Optional, default 3. All four cores are a little faster on average but give more slow frames (on a Pi 4: 1.4 % of frames over 40 ms instead of 0.5 %), because the camera and the web server need a core too. Changed on the Config page, used right away. |

`config/default.json` is a file to start from.

When you press **Save** in the web interface, the program writes this file itself and adds the keys `saved` and `active`. Your user needs write permission for the file. The program writes a new file next to it, flushes it to the card and then puts it in place of the old one, so pulling the plug while saving leaves the old or the new settings, never an empty file. If it may not create files in that folder (for example `/etc` for a normal user), it overwrites the file in place.

### 6. Start

The program loads the web pages (`templates`, `static`) and the face models (`models`) from its data folder: the current folder, or the one given with `-d`. In the build folder:

```bash
cd build
./RPiUSBHeadTracker -c ~/USBHT.json
```

| Option | Meaning |
|---|---|
| `-c`, `--configfile` | Path to the config file. Default: `/etc/USBHT.json`. |
| `-d`, `--datadir` | Data folder with `templates`, `static` and `models`. Default: the current folder. |
| `-h`, `--help` | Show the options. |

`cmake --install build --component rpi-headtracker --prefix /usr` installs the program for a package: `bin/RPiUSBHeadTracker`, the data folder `share/rpi-headtracker` (pages, styles, face models, `default.json`) and `lib/rpi-headtracker` (ONNX Runtime, which the program finds there by itself, and the scripts). The installed program then runs with `-d /usr/share/rpi-headtracker`.

Stop it with **Ctrl+C**, or `pkill -x RPiUSBHeadTrack` from another terminal. The program then closes the camera, the web server and the joystick device cleanly.

### 7. Start at boot

```bash
sudo bash install_service.sh ~/USBHT.json
```

This installs two systemd services and starts them right away:

| Service | Does |
|---|---|
| `headtracker-gadget` | Creates the USB joystick at boot (`headtracker_device.sh`) and gives `/dev/hidg0` to your user. |
| `headtracker` | Starts the program as your user, from the build folder, with the given config file. After a crash it starts the program again within 3 seconds (at most 5 times in 2 minutes). |

The first argument is the config file (default `/etc/USBHT.json`), the second the build folder (default `build` next to the script). Run the script again after moving them.

| Command | Does |
|---|---|
| `systemctl status headtracker` | Shows whether the program runs. |
| `journalctl -u headtracker -f` | Shows the program's messages. |
| `sudo systemctl stop headtracker` | Stops the program until the next boot (for example before building, so the compiler has the CPU). `pkill` works too: a normal stop is not restarted. |
| `sudo systemctl start headtracker` | Starts it again. |
| `sudo bash install_service.sh --remove` | Removes both services. |

### 8. Wi-Fi setup without a terminal (optional)

```bash
sudo bash install_wifi.sh ~/USBHT.json
```

When the Pi is on no Wi-Fi network – the first time, or when the known network is gone for 90 seconds – it opens its own open Wi-Fi **HeadTracker-XXXX** (the end of its Wi-Fi address). A phone or PC that joins it gets the setup page by itself (like hotel Wi-Fi: "Sign in to network"), or opens `http://10.42.0.1/portal`. Phones send the requests of a normal browser tab over mobile data when the Wi-Fi has no internet, so then mobile data has to be off; the "Sign in to network" window always uses the hotspot. There the user picks the home network and types its password. That page (`/portal`) has only the Wi-Fi settings, with no menu and no links to the other pages, and no page links to it. The same settings, with the menu and **Forget** for the current network, are on the Config page (**Change Wi-Fi**, `/setup`).

> **Careful:** on a Pi you reach over its Wi-Fi, a lost network makes it open the hotspot instead – it is then reachable only there (or over Ethernet).

> **Security:** the web page asks for a PIN (see [PIN and sign-in](HOW_IT_WORKS.md#pin-and-sign-in)). It never shows the saved Wi-Fi password. Pages of other web sites, open in a browser on the same network, can neither change anything nor read the tracker's answers: a request that changes something must come from the tracker's own pages, and the tracker answers only under its own names or an IP address (`WebGuard.h`). The hotspot is open, so the password typed on its setup page travels unencrypted; setting up the Wi-Fi in Raspberry Pi Imager avoids that.

| Part | Does |
|---|---|
| `headtracker-wifi` service (`wifi/headtracker-wifi.sh`) | Opens the hotspot when the Pi is on no network. Before that it notes the nearby networks for the setup page (the Wi-Fi cannot search while it is a hotspot). While nobody uses the hotspot, it tries the saved networks again every 5 minutes. |
| `headtracker-portal` socket | Port 80 on the hotspot goes to the web server (phones check for internet on port 80). |
| `/etc/NetworkManager/dnsmasq-shared.d/headtracker-captive.conf` | On the hotspot every name points to the tracker, so phones open the setup page. |
| `/etc/polkit-1/rules.d/10-headtracker-wifi.rules` | Lets the program (your user) change the Wi-Fi through NetworkManager. |

Joining a network keeps the old connection to the same network until the new one works. With a wrong password the new one is forgotten, the hotspot opens again and the setup page says why. Company networks (with a user name) and WEP networks are not supported. Wi-Fi changes go through `nmcli` without a shell, so network names and passwords cannot run commands.

`sudo bash install_wifi.sh --remove` removes it all again.

### Troubleshooting a development setup

| Problem | Solution |
|---|---|
| `Permission denied` on `/dev/hidg0` | Run `headtracker_device.sh` with `sudo` from your own user, or run `sudo chown $USER /dev/hidg0`. |
| No game controller on the PC | Check the `dtoverlay=dwc2,dr_mode=peripheral` line, use the Pi's USB‑C port and a data cable (not a charge-only cable), and run `headtracker_device.sh` again. |
| `$'\r': command not found` when running the script | The script has Windows line endings. Check it out again with this repository's `.gitattributes`, or run `sed -i 's/\r$//' headtracker_device.sh`. |
| The service does not start | `journalctl -u headtracker -u headtracker-gadget -b` shows why. After 5 crashes in 2 minutes systemd stops trying; `sudo systemctl reset-failed headtracker` and `sudo systemctl start headtracker` try again. |
| Pi not reachable any more after `install_wifi.sh` | It is on no network and has opened its own Wi-Fi **HeadTracker-…**: join it and open `http://10.42.0.1/portal`. `journalctl -u headtracker-wifi -b` shows what it did. |
| Setup page says "Insufficient privileges" | The polkit rule is missing or names another user: run `install_wifi.sh` again with sudo from the program's user. |

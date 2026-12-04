# RPiUSBHeadTracker

<img src="static/logo.svg" alt="Head Tracker logo: a driver's head in a steering wheel" width="96" align="right">

A Raspberry Pi head tracker that a PC sees as an ordinary USB joystick.

The Pi is plugged into the PC with a USB cable. It registers as a USB game controller, so games and simulators that can use a joystick need no extra driver or software. A camera on the Pi watches the player, and the program turns the camera picture into joystick movements. A small web interface lets you check the camera picture and change the settings from any browser.

> **Status: work in progress.** Head tracking works: turning the head moves X, tilting it moves Y. Sensitivity, dead zone and smoothing are set on the Adjust page, camera and face model on the Config page; the Status page shows the tracker live and has a Centre button. With `install_service.sh` the program starts at boot and again after a crash.

## How it works

```
 camera ──► RPiUSBHeadTracker ──► /dev/hidg0 ──► USB cable ──► PC: "HID-compliant game controller"
                   │
                   └──► web interface (port 18080) ──► browser on PC or phone
```

- **USB joystick:** `headtracker_device.sh` turns the Pi's USB port into a HID joystick (Linux USB gadget). The program writes joystick reports to `/dev/hidg0`: two axes (X, Y, each −127 … 127) and 32 buttons.
- **Camera:** read through libcamera and OpenCV (via the LCCV library), in its own thread.
- **Head tracking:** for every camera frame, a face model works out how far the head is turned (yaw) and tilted (pitch). There are two to choose from: **YuNet** finds the face and five points on it (eyes, nose tip, mouth corners) and the program computes the angles from these points; **NeuralNet** gets the angles straight from a neural network and measures nodding much better, but needs more processing power. The program smooths the values and turns them into joystick X and Y. See [Head tracking](#head-tracking).
- **Web interface:** a small built-in web server (Crow) with three pages: Status, Adjust and Config.

## What you need

- **Raspberry Pi 4** (or another Pi whose USB‑C port can work as a USB device, such as the Pi Zero 2 W). Tested on a Pi 4 with Raspberry Pi OS / Debian 12 "bookworm".
- **Raspberry Pi camera**, tested with the Camera Module v2 (IMX219).
- **USB cable** from the Pi's USB‑C port to the PC. The Pi is also powered through this cable.

**Memory:** with the YuNet face model the running program needs about 100 MB: about 76 MB of RAM (measured on a Pi 4 with the camera at 640 × 480, 30 frames per second, face detection at 256 × 192) plus about 21 MB of the memory reserved for the camera (CMA). The NeuralNet face model adds about 50 MB (measured: 72 MB → 121 MB of RAM). So it fits on a Pi with 512 MB when Raspberry Pi OS Lite (no desktop) is used; 1 GB or more leaves plenty of room. Building needs much more: on 512 MB build with `ninja -C build -j1` and swap, or build on a bigger Pi and copy the build folder.

**Processing power:** YuNet takes about 20 ms per frame on a Pi 4; NeuralNet about 25 ms and keeps all four cores busy, so it is meant for a Pi 4 or 5 at up to 30 frames per second.

## SD card image (easiest)

The image is Raspberry Pi OS Lite (trixie, 64-bit) with the head tracker and its Wi-Fi setup already installed. No terminal needed:

1. Download `rpi-headtracker-imager.json` from the [releases](https://github.com/torstenknoefel/RPiUSBHeadTracker/releases). It tells [Raspberry Pi Imager](https://www.raspberrypi.com/software/) (version 2) where the image `…-headtracker-<version>.img.xz` is and that it can be customised; Imager downloads the image itself.
2. In Imager: **App Options → Content Repository → Use custom file** and pick `rpi-headtracker-imager.json` (Imager forgets this when it is closed). Then choose **Raspberry Pi 4**, **RPi USB Head Tracker** from the list and your SD card. Imager now offers to customise the card: enter your Wi-Fi there (then the tracker joins it right away) and the Wi-Fi country (the image uses United Kingdom). Leave the hostname empty or `headtrack`. User and SSH are only needed for development.
   - The image file alone also works (download it and pick it with **Choose OS → Use custom**), but then Imager 2 offers no customisation: the tracker starts with its own Wi-Fi (step 4).
3. Put the card into the Pi, connect the camera, and plug the Pi's USB‑C port into the PC. The first start takes a minute or two (the card is set up, then the Pi restarts once with the [read-only system](#read-only-system-safe-to-unplug) switched on). Do not unplug it during this first start.
4. Without Wi-Fi from Imager, the Pi opens its own Wi-Fi **HeadTracker-XXXX** once the first start is done (after its restart, 2–3 minutes after plugging in): join it with your phone and pick your network on the page that opens (see [Wi-Fi setup](#8-wi-fi-setup-without-a-terminal-optional)). If the page does not open by itself, open `http://10.42.0.1/portal`.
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

## Install the package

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

## Setup on the Pi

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

The first `cmake` run needs an internet connection: it downloads the libraries listed under [Libraries](#libraries) into `build/_deps`, and the face models into `build/models`. Later builds in the same build folder use these copies.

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
| `track_model` | Face model: `"yunet"` or `"neuralnet"` (see [Head tracking](#head-tracking)). Optional, default `"yunet"`. |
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

> **Security:** the web page asks for a PIN (see [PIN and sign-in](#pin-and-sign-in)). It never shows the saved Wi-Fi password. Pages of other web sites, open in a browser on the same network, can neither change anything nor read the tracker's answers: a request that changes something must come from the tracker's own pages, and the tracker answers only under its own names or an IP address (`WebGuard.h`). The hotspot is open, so the password typed on its setup page travels unencrypted; setting up the Wi-Fi in Raspberry Pi Imager avoids that.

| Part | Does |
|---|---|
| `headtracker-wifi` service (`wifi/headtracker-wifi.sh`) | Opens the hotspot when the Pi is on no network. Before that it notes the nearby networks for the setup page (the Wi-Fi cannot search while it is a hotspot). While nobody uses the hotspot, it tries the saved networks again every 5 minutes. |
| `headtracker-portal` socket | Port 80 on the hotspot goes to the web server (phones check for internet on port 80). |
| `/etc/NetworkManager/dnsmasq-shared.d/headtracker-captive.conf` | On the hotspot every name points to the tracker, so phones open the setup page. |
| `/etc/polkit-1/rules.d/10-headtracker-wifi.rules` | Lets the program (your user) change the Wi-Fi through NetworkManager. |

Joining a network keeps the old connection to the same network until the new one works. With a wrong password the new one is forgotten, the hotspot opens again and the setup page says why. Company networks (with a user name) and WEP networks are not supported. Wi-Fi changes go through `nmcli` without a shell, so network names and passwords cannot run commands.

`sudo bash install_wifi.sh --remove` removes it all again.

## The web interface

Open `http://<address of the Pi>:18080` in a browser on the PC or on a phone in the same network. The menu on the left switches between the pages. On a phone the menu moves to the bottom of the screen.

### PIN and sign-in

The pages ask for a PIN, so that others on the same network cannot change the tracker (`Auth.*`, the gate in `RPiHTWebApp.cpp`):

- The first PIN is **1234**. Right after signing in with it, every page leads to **Choose your PIN** (4 to 8 digits, not 1234).
- Each device (browser) signs in once and gets a random token as a cookie (`HttpOnly`, `SameSite=Lax`). It stays valid until the device is unused for a year; a device in use gets the year renewed once a month, so it never has to sign in again.
- **Config → Access** lists the signed-in devices (with **Sign out** for each), signs out this one, and has **Change PIN**. A new PIN signs out all other devices.
- After 5 wrong PINs each further try waits, from 30 seconds doubling up to an hour.
- The tracker keeps the PIN only as a salted yescrypt hash (libcrypt) and the tokens only as SHA-256 hashes, in `/var/lib/rpi-headtracker/auth` (readable only by the tracker).
- Open without a PIN: the login page, styles and pictures, `/status` (asked by a page after a port change), and while the PIN is still 1234 the Wi-Fi setup on the hotspot (`/portal`), so the first setup needs no PIN.
- **Forgotten PIN:** put a file `reset-pin` on the SD card's boot partition and start the tracker: `headtracker-pin-reset.sh` (run as root before the tracker starts) deletes the auth file and the reset file. The PIN is 1234 again and every device has to sign in again. With a development setup (`install_service.sh`), delete `auth` next to the config file instead.
- Data requests without a valid token get 401; the pages then open the login page by themselves (`templates/head.html`).

The pages follow Material Design 3 (with [BeerCSS](https://www.beercss.com)). The colours are a Material 3 scheme made from racing red (`#e8412b`) in `static/colors.css`, with a light and a dark version; the browser's or the system's setting picks one. Numbers are shown in Barlow Condensed italic, like a timing screen. The logo (`static/logo.svg`) is a racing helmet with a double arrow for turning the head both ways; the helmet is the Material Symbols icon `sports_motorsports` (Apache 2.0), the same one the Help page uses for "In your sim".

### Status bar

Every page starts with a bar in two halves of the same width, side by side on every screen. On a phone the buttons in it show only their icons (the name appears as a tooltip), and the detail line is shown only while the program restarts or tries new settings.

**Left, with its flag and colour bar on the left:** what the tracker is doing right now, like a race flag: green "Tracking your head", yellow "Setting the centre …", red "No face found", or "No connection to the tracker".

**Right, with its icon and colour bar on the right:** whether the settings are saved and in use:

| Bar | Meaning | Buttons |
|---|---|---|
| Green, chequered flag: **Settings saved and in use** | The program runs with the values from the config file. | – |
| Yellow: **Changed settings in use – not saved** | You changed head tracking values. They are lost when the program restarts. | **Save** writes them to the file. **Back to saved** returns to the values in the file. |
| Yellow: **Saved, but not in use yet** | Camera or connection values were saved but need a restart. | **Try now** (see [Trying restart settings](#trying-restart-settings)) |
| Blue: **Restarting with the new settings …** | Camera, web server and joystick start again. | – |
| Blue: **Trying new settings – keep them?** | New camera or connection settings run on trial, with a countdown. | **Keep** · **Go back** |
| Red: **Your change was undone – back to the last working settings** | The new settings failed or were not kept; the bar says why. | **OK** |
| Red: **No connection to the head tracker** | The program is not running or the network is down. | – |

### Status

![Status page](docs/images/status.jpg)

The start page shows the tracker live, about five times per second:

- whether a face is found and the centre position is set (left part of the bar at the top),
- the joystick position as a dot in a square,
- head turn and tilt in degrees, joystick X and Y,
- camera and tracker frames per second, the face model in use, processing time and the time from camera frame to joystick values.

**Centre:** look straight at the screen and press it; the head position of the next frames becomes "straight ahead". The program also does this by itself after every start.

On a phone everything on this page is centred.

<img src="docs/images/status-phone.jpg" alt="Status page on a phone" width="300">

The same data is available as JSON at `/state`; `POST /centre` does what the button does. The status bar uses `/status` (`saved`, `active`, `trial`, `failure`); `POST /tracking` (head tracking values as form fields; fields that are not sent stay as they are), `POST /save`, `POST /revert`, `POST /restart`, `POST /keep`, `POST /undo` and `POST /dismiss` do what the Adjust and Config pages and the status bar buttons do.

### Adjust

![Adjust page](docs/images/adjust.jpg)

How head movements become joystick movements. Every change is used right away; nothing restarts and the centre position stays. Two graphs show how head turn (left/right) and head tilt (up/down) become joystick values: the line is the current setting, the grey band the dead zone, and the dot on it shows where your head is now and what the joystick sends. Each graph has its range slider right below it; move a slider and the line changes at once. Below the graphs is the **Centre** button, as on the Status and Config pages.

| Setting | Meaning |
|---|---|
| **Range left/right**, **Range up/down** | Head turn or tilt (degrees) for full joystick deflection. Smaller = more sensitive. |
| **Dead zone** | Movements this small (degrees) around the centre give 0. |
| **Curve** | 1 = straight line. Above 1: finer near the centre, faster towards the edge. |
| **Smoothing** | Lower = calmer when holding still, but more lag. |
| **Follow speed** | Higher = less lag on fast head movements. |
| **Invert left/right**, **Invert up/down** | Reverse the direction of X or Y. |

**Defaults** sets these values back to the program's defaults (face model and detection size on the Config page stay as they are). Changed values are not saved until you press **Save** in the status bar; **Back to saved** there returns to the values in the file.

### Config

![Config page with the live camera picture and the face found by the tracker](docs/images/config.jpg)

Setting up the camera, the face model and the connections. At the top is the live camera picture, updated about ten times per second. Use it to aim the camera at your head. A green box shows where the tracker finds the face; with the YuNet face model, five red points mark the eyes, nose tip and mouth corners. Below the picture is the Centre button. The picture is also available on its own at `/image`.

**Face detection:** used right away, and you see the effect in the picture.

| Setting | Meaning |
|---|---|
| **Face model** | **YuNet** (default) or **NeuralNet**: NeuralNet measures nodding much better and is steadier, but needs more processing power. After a change the centre is set again; look straight ahead for a moment. With NeuralNet, **Range up/down** (Adjust page) can be about as large as left/right. |
| **Face detection size (YuNet)** | Size the camera picture is shrunk to for finding the face. Larger = steadier, above all up/down, but more processing time (shown on the Status page). Not used by NeuralNet. |
| **Face search (YuNet)** | **Around the face** (default): once the face is found, only the area around it is searched (dashed frame in the picture); faster, as steady. **Whole picture**: every frame searched whole, as up to 0.1.7. Not used by NeuralNet. |

**Camera:** used after a restart, see [Trying restart settings](#trying-restart-settings).

| Field | Meaning |
|---|---|
| **Width**, **Height** | Camera picture size in pixels. With the Raspberry Pi camera 640 × 480 is the camera's own smallest size; smaller sizes are shrunk from it. |
| **Frames per second** | Camera frames per second. |
| **Detailed camera log** | Writes detailed camera messages to the log. |

**Joystick device and web server:** used after a restart. The fields are folded away, because wrong values can make the joystick or this web page unreachable.

| Field | Meaning |
|---|---|
| **Joystick device** | The USB joystick device, normally `/dev/hidg0`. |
| **Web server address**, **Web server port** | Address and port the web interface listens on (`0.0.0.0` = all). After a port change, open the web interface at the new port. |

### Trying restart settings

The Camera part and the joystick and web server part of the Config page have the same three buttons. Each sends only the values of its own part:

- **Undo** puts the fields back to the values the page showed when it was loaded.
- **Try** restarts camera, web server and joystick with the new values on trial: press **Keep** in the status bar within 30 seconds, or the last working settings come back. Kept values are not saved yet; the status bar shows that.
- **Save** writes all values to the config file; these ones are used after the next restart.

The explanations in these parts are about the buttons; the status bar at the top says what state the settings are in right now.

A wrong camera size, port or joystick device could make the program unusable or the web page unreachable. So these settings are only tried at first:

1. **Try** remembers the settings the program runs with now (the last working ones) in `<config file>.trial`, for example `/etc/USBHT.json.trial`, and restarts with the new ones.
2. The program checks that the web server answers on its port, the joystick device opens and the camera delivers a picture. If one of these fails, it goes back to the last working settings right away.
3. Otherwise the status bar counts down 30 seconds. **Keep** keeps the new settings; **Go back** or doing nothing brings back the last working settings.
4. If the program stops during the trial (crash, power off), it starts the next time with the last working settings. With the service from step 7, systemd starts it again right after a crash.

After a port change the page moves to the new port by itself once the program answers there. If the new port does not work, the program goes back to the old one after 30 seconds; the page on the old port then shows why.

On a phone the form uses the whole width and the menu is at the bottom:

<img src="docs/images/config-phone.jpg" alt="Config page on a phone" width="300">

### Help

![Help page](docs/images/help.jpg)

Short help for using the tracker, in parts that open with a click (the chips at the top jump to them):

- **Quick start:** aim the camera, set the centre, check the joystick on the PC, bind it in the sim, fine-tune.
- **In your sim:** binding the two axes, the sim's own dead zone and curve, inverting, and [opentrack](https://github.com/opentrack/opentrack) for sims that take head tracking only from TrackIR-type software.
- **What you see:** the flags and colours of the bar at the top, and what each page is for.
- **Tuning:** what to change on Adjust for a symptom ("the view shakes when I hold still", "nodding hardly moves the view" …).
- **Wi-Fi:** setting up the Wi-Fi with the tracker's own hotspot (see [step 8](#8-wi-fi-setup-without-a-terminal-optional)), changing and forgetting a network.
- **Updates** (with the package `rpi-headtracker-update`): installed and newest head tracker, waiting system updates, the two install buttons, **Check now**, and how the last update ended (see [Updates](#updates-from-the-web-page)).
- **Problems:** no face found, the PC does not see the joystick, settings undone, the page gone after a port change, no connection.
- **About this tracker:** version, name and addresses of the Pi, camera, face model, joystick device, config file, running time and OpenCV version, from `/info` (JSON).

The **?** next to a heading on the other pages opens the matching part, for example `/help#tuning` from Adjust.

The version is set in `project()` in `CMakeLists.txt` (now 0.4.2); release tags must match it.

## Checking the joystick on the PC

On Windows, press **Win+R**, type `joy.cpl` and press Enter. "RaspberryPi Head Tracker" appears in the list of game controllers. Open **Properties** to watch the axes move: turning your head moves the crosshair left and right, tilting it moves the crosshair up and down.

On Linux, `jstest /dev/input/js0` (package `joystick`) shows the same.

## Head tracking

- **Centre position:** after the start, and when you press **Centre** on the Status, Adjust or Config page, the program averages the head position over the next 15 frames with a face and uses it as "straight ahead". The log shows `Head tracker: centre set …`.
- **Range:** by default 20° of head turn or 10° of head tilt gives full joystick deflection. Tilt has the smaller range because with YuNet the five face points show a nod less clearly than a turn, so nods measure smaller than they are. NeuralNet measures nods at their real size; there about 20° for both is a good start. Small movements within 1.5° of the centre give 0 (dead zone), so the view stays still when you hold your head still. Both can be changed on the Adjust page and are used right away.
- **Smoothing:** a "1€ filter" smooths strongly while the head is still (no jitter) and hardly at all during fast movements (little lag).
- **Face lost:** the joystick holds its last values for 0.5 s, then returns to the centre within 1 s.
- **Face detection size (YuNet):** the camera picture is shrunk before the face is searched. The default 256 × 192 keeps the face points steady; at 160 × 120 the up/down value jitters about five times as much when you hold still, but processing is faster. Change it on the Config page.
- **Face search (YuNet):** once the face is found, only a crop around it is searched: 2.5 face widths wide (YuNet needs room around the face; with 2 it gets unsteady), shrunk to 160 × 120. Measured on 147 camera frames (`tools/face_crop_bench.cpp`): as steady as the whole picture at 256 × 192 (yaw noise 0.66° against 0.72°), in 7.5 instead of 18.6 ms. When the face is not found in the crop, the same frame is searched whole; when the face is so big that the crop would be the whole picture, it is searched whole at the detection size.
- **False faces (YuNet):** a "face" box wider than 80 % of the picture or taller than the whole picture is ignored. At some sizes the face model reports such boxes on an empty wall or in a dark room.
- **Speed (YuNet):** on a Pi 4 at 256 × 192 processing takes about 20 ms per frame, so the tracker keeps up with the camera at 30 frames per second. At 160 × 120 it takes about 9 ms, enough for 60 frames per second.
- **Log:** every 10 s the program writes a line like `Camera: 30.0 frames/s | Tracker: 30.0 frames/s, face 100%, processing 20.5 ms, latency 21.0 ms …`.

The YuNet face model (MIT licence) comes from the [OpenCV model zoo](https://github.com/opencv/opencv_zoo). CMake downloads it at configure time and checks it against its SHA256. Which version depends on OpenCV: up to 4.7 (bookworm has 4.6) only the 2022 model works, from 4.8 (trixie has 4.10) only the 2023 one; CMake downloads and the program loads the one that fits.

### NeuralNet face model

NeuralNet uses the neural networks of the [opentrack](https://github.com/opentrack/opentrack) NeuralNet tracker, trained by Michael Welter (method: "OpNet: On the power of data augmentation for head pose estimation", [arXiv 2407.05357](https://arxiv.org/abs/2407.05357); training code: [opentrack/neuralnet-tracker-traincode](https://github.com/opentrack/neuralnet-tracker-traincode)). The model files are part of opentrack (ISC licence); CMake downloads them from a fixed opentrack commit and checks their SHA256. The code that runs them in this program is its own; no opentrack code is used. Note that the networks were trained partly on datasets meant for research or non-commercial use; check this before using the program commercially.

- **Two networks:** `head-localizer.onnx` finds a face in the whole picture. `head-pose-0.5-small.onnx` gets a square crop around the face and returns the head rotation, a new face box and how sure it is. The new box is used for the next frame, so the localizer only runs when no face is followed.
- **Face lost:** when the network is unsure about the rotation (more than 20°, which happens without a face in the crop: about 50° on an empty wall, about 3° on a face), the face counts as lost and the localizer searches again.
- **Head off-centre:** the network sees only the crop. The program corrects the angles for where the face is in the picture, so moving sideways does not look like turning.
- **Measured** on a recorded test run (Pi 4, 640 × 480): nods measured about 86° from top to bottom, YuNet only 11–19°; jitter when holding still about 0.3°, half of YuNet's. Processing about 25 ms per frame with ONNX Runtime on four cores.

## Unit tests

The parts that need no camera, web server or USB connection have GoogleTest unit tests: the form parser, the config file, the joystick reports, the head angles, the smoothing filter, the conversion to joystick values, the trial of new settings, the config file path, the YuNet model file (it must fit the OpenCV version) and the NeuralNet helpers (angles from the network's rotation, brightness, uncertainty). They are built automatically when `libgtest-dev` is installed:

```bash
ninja -C build
ctest --test-dir build
```

To build without tests, add `-DRPIHT_BUILD_TESTS=OFF` to the `cmake` command.

GitHub Actions (`.github/workflows/ci.yml`) builds the program and runs these tests for every pull request and every change on `master`, on 64-bit ARM for Raspberry Pi OS bookworm and trixie (Debian with the Raspberry Pi package source). Camera, USB joystick and Wi-Fi are only tested on a real Pi.

## Troubleshooting

| Problem | Solution |
|---|---|
| `Permission denied` on `/dev/hidg0` | Run `headtracker_device.sh` with `sudo` from your own user, or run `sudo chown $USER /dev/hidg0`. |
| No game controller on the PC | Check the `dtoverlay=dwc2,dr_mode=peripheral` line, use the Pi's USB‑C port and a data cable (not a charge-only cable), and run `headtracker_device.sh` again. |
| `$'\r': command not found` when running the script | The script has Windows line endings. Check it out again with this repository's `.gitattributes`, or run `sed -i 's/\r$//' headtracker_device.sh`. |
| Web interface does not open | Check the port in the config file and that the program is running. The log shows `Crow/master server is running at …`. |
| No camera picture | Check the camera cable and that `rpicam-hello --list-cameras` (or `libcamera-hello --list-cameras` on older systems) finds the camera. |
| The service does not start | `journalctl -u headtracker -u headtracker-gadget -b` shows why. After 5 crashes in 2 minutes systemd stops trying; `sudo systemctl reset-failed headtracker` and `sudo systemctl start headtracker` try again. |
| Pi not reachable any more after `install_wifi.sh` | It is on no network and has opened its own Wi-Fi **HeadTracker-…**: join it and open `http://10.42.0.1/portal`. `journalctl -u headtracker-wifi -b` shows what it did. |
| Setup page says "Insufficient privileges" | The polkit rule is missing or names another user: run `install_wifi.sh` again with sudo from the program's user. |

## Project layout

| Path | Content |
|---|---|
| `RPiUSBHeadTracker.cpp` | Main program and main loop. |
| `USBJoystick.*` | Writes the joystick reports to `/dev/hidg0`. |
| `RPiHTCam.*` | Camera access; reads every frame in its own thread. |
| `HeadTracker.*` | Finds the face in each frame and produces the joystick values. |
| `TrackerSettings.*` | Tracker settings from the config values. |
| `Trial.*` | Trying camera and connection settings, with the last working settings as fallback. |
| `HeadPose.*` | Head angles from the five face points (YuNet). |
| `NeuralPose.*`, `NeuralPoseMath.*` | NeuralNet face model (ONNX Runtime) and its helpers. |
| `OneEuroFilter.h` | Smoothing filter. |
| `JoystickMapping.*` | Head angle → joystick value (range, dead zone, curve). |
| `RPiHTWebApp.*` | Web interface and its routes. |
| `RPiHTConfig.*` | Reads and writes the config file (saving is power-cut safe). |
| `config/default.json` | Config file to start from. |
| `QueryParser.*` | Reads the values sent by the Config form. |
| `Auth.*`, `headtracker-pin-reset.sh` | PIN login for the web page: PIN hash, device tokens, the wait after wrong PINs; the reset for a forgotten PIN. |
| `WebGuard.*` | Keeps other web sites away from the web page (Host and Origin checks). |
| `templates/`, `static/` | Web pages; `static/colors.css` (colour scheme), `static/app.css` (all own styles, see `docs/ui-refactoring-concept.md`), `static/app.js` (shared page script). |
| `headtracker_device.sh` | Creates the USB joystick. |
| `install_service.sh`, `service/` | Start at boot and after a crash (systemd). |
| `debian/`, `.github/workflows/package.yml` | Debian packages and the workflow that builds them (and the image). |
| `image/` | SD card image: pi-gen settings, the stage that adds the head tracker, `build.sh`. |
| `.github/workflows/ci.yml` | Build and unit tests on GitHub Actions. |
| `WifiSetup.*`, `Command.*` | Wi-Fi state, nearby networks, joining and forgetting (nmcli, without a shell). |
| `install_wifi.sh`, `wifi/` | Hotspot when the Pi is on no Wi-Fi network, port 80 on the hotspot, the setup page's helpers (development setup; the package `rpi-headtracker-wifi` uses the same scripts). |
| `protect/` | Read-only system (package `rpi-headtracker-protect`): the data partition, `/data` and the switch. |
| `update/`, `Updates.*` | Updates from the Config page (package `rpi-headtracker-update`): the script that checks and installs, and what the program reads of it. |
| `tests/` | Unit tests. |

## Libraries

CMake downloads these from GitHub (`FetchContent` in `CMakeLists.txt`). Each one is pinned to a fixed commit and checked against its SHA256, so every build uses exactly the same code.

Each library is downloaded from a fork under [github.com/torstenknoefel](https://github.com/torstenknoefel) first, and from the original repository only if that fails. The forks keep the pinned commits available even if an original repository is deleted or its history is rewritten. To update a library, click "Sync fork" on its fork, then change the commit and hash in `CMakeLists.txt`.

| Library | Used for | Pinned commit |
|---|---|---|
| [Crow](https://github.com/CrowCpp/Crow) | Web server | `6ba7d7f` (master, 2025-10-10) |
| [taocpp/config](https://github.com/taocpp/config) | Reading the config file | `93a455e` (main, 2024-04-13) |
| [taocpp/json](https://github.com/taocpp/json) | JSON, used by config | `11a31e1` (main, 2025-03-11) |
| [taocpp/PEGTL](https://github.com/taocpp/PEGTL) | Parser, used by json | `54a2e32` (main, 2025-05-18) |
| [ONNX Runtime](https://onnxruntime.ai) (MIT licence) | Runs the NeuralNet face model. Ready-built for 64-bit ARM Linux, from Microsoft's NuGet package [Microsoft.ML.OnnxRuntime](https://www.nuget.org/packages/Microsoft.ML.OnnxRuntime) (157 MB, all platforms; only the Linux ARM library and the headers are used). Its GitHub repository disappeared on 2026-11-18 without explanation, five days after release 1.32.0; until Microsoft explains, the build uses 1.30.0 from two months earlier (the same library in the NuGet and the Maven Central package). | 1.30.0 |
| [LCCV](https://github.com/kbarni/LCCV) | Camera access (libcamera + OpenCV); built as a static library and linked into the program | `d246763` (main, 2026-10-28), with a small patch at download time (`cmake/patch_lccv.cmake`) so it builds against both libcamera 0.5 (bookworm, its own `Span` for array controls) and 0.8 (trixie, renamed control values) |

The web pages use these. CMake downloads them from the npm registry (pinned, checked by SHA256) into `<build dir>/static/vendor`, and the Pi serves them itself: on the tracker's own Wi-Fi the phone has no internet, so the pages load nothing from the internet.

| Library | Used for | Version |
|---|---|---|
| [BeerCSS](https://www.beercss.com) (MIT licence) with the [Material Symbols](https://fonts.google.com/icons) icon fonts (Apache 2.0) | Material Design 3 components and icons | 3.12.13 |
| [Barlow Condensed](https://fonts.google.com/specimen/Barlow+Condensed) from [Fontsource](https://fontsource.org) (SIL Open Font License 1.1) | Number readouts | 5.2.6 |

The colour scheme in `static/colors.css` was made once with Google's [material-color-utilities](https://github.com/material-foundation/material-color-utilities) 0.3.0; the pages do not load it.

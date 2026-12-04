# How the head tracker works

The details behind the [README](../README.md): how the parts work together, every page of the web interface, the head tracking itself, the tests and the code. Other ways to install are in [Other install methods](OTHER_INSTALL_METHODS.md).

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

![Status page](images/status.jpg)

The start page shows the tracker live, about five times per second:

- whether a face is found and the centre position is set (left part of the bar at the top),
- the joystick position as a dot in a square,
- head turn and tilt in degrees, joystick X and Y,
- camera and tracker frames per second, the face model in use, processing time and the time from camera frame to joystick values.

**Centre:** look straight at the screen and press it; the head position of the next frames becomes "straight ahead". The program also does this by itself after every start.

On a phone everything on this page is centred.

<img src="images/status-phone.jpg" alt="Status page on a phone" width="300">

The same data is available as JSON at `/state`; `POST /centre` does what the button does. The status bar uses `/status` (`saved`, `active`, `trial`, `failure`); `POST /tracking` (head tracking values as form fields; fields that are not sent stay as they are), `POST /save`, `POST /revert`, `POST /restart`, `POST /keep`, `POST /undo` and `POST /dismiss` do what the Adjust and Config pages and the status bar buttons do.

### Adjust

![Adjust page](images/adjust.jpg)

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

![Config page; the camera picture is blanked here, the green box and red points show the face found by the tracker](images/config.jpg)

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
4. If the program stops during the trial (crash, power off), it starts the next time with the last working settings. With the service (package or [development setup](OTHER_INSTALL_METHODS.md#7-start-at-boot)), systemd starts it again right after a crash.

After a port change the page moves to the new port by itself once the program answers there. If the new port does not work, the program goes back to the old one after 30 seconds; the page on the old port then shows why.

On a phone the form uses the whole width and the menu is at the bottom:

<img src="images/config-phone.jpg" alt="Config page on a phone" width="300">

### Help

![Help page](images/help.jpg)

Short help for using the tracker, in parts that open with a click (the chips at the top jump to them):

- **Quick start:** aim the camera, set the centre, check the joystick on the PC, bind it in the sim, fine-tune.
- **In your sim:** binding the two axes, the sim's own dead zone and curve, inverting, and [opentrack](https://github.com/opentrack/opentrack) for sims that take head tracking only from TrackIR-type software.
- **What you see:** the flags and colours of the bar at the top, and what each page is for.
- **Tuning:** what to change on Adjust for a symptom ("the view shakes when I hold still", "nodding hardly moves the view" …).
- **Wi-Fi:** setting up the Wi-Fi with the tracker's own hotspot (see [Wi-Fi setup](OTHER_INSTALL_METHODS.md#8-wi-fi-setup-without-a-terminal-optional)), changing and forgetting a network.
- **PIN and sign-in:** the first PIN, changing it, signing out devices, a forgotten PIN.
- **Updates** (with the package `rpi-headtracker-update`): when the tracker checks, and that **Config → Updates** installs them (see [Updates](OTHER_INSTALL_METHODS.md#updates-from-the-web-page)).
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
| Web interface does not open | Check the port in the config file and that the program is running. The log shows `Crow/master server is running at …`. |
| No camera picture | Check the camera cable and that `rpicam-hello --list-cameras` (or `libcamera-hello --list-cameras` on older systems) finds the camera. |
| The service does not start | `journalctl -u headtracker -u headtracker-gadget -b` shows why. After 5 crashes in 2 minutes systemd stops trying; `sudo systemctl reset-failed headtracker` and `sudo systemctl start headtracker` try again. |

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

# RPiUSBHeadTracker

<img src="static/logo.svg" alt="Head Tracker logo: a driver's head in a steering wheel" width="96" align="right">

[![Release](https://img.shields.io/github/v/release/torstenknoefel/RPiUSBHeadTracker)](https://github.com/torstenknoefel/RPiUSBHeadTracker/releases/latest)
[![CI](https://github.com/torstenknoefel/RPiUSBHeadTracker/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/torstenknoefel/RPiUSBHeadTracker/actions/workflows/ci.yml)
[![Package](https://github.com/torstenknoefel/RPiUSBHeadTracker/actions/workflows/package.yml/badge.svg?event=push)](https://github.com/torstenknoefel/RPiUSBHeadTracker/actions/workflows/package.yml)
[![Downloads](https://img.shields.io/github/downloads/torstenknoefel/RPiUSBHeadTracker/total)](https://github.com/torstenknoefel/RPiUSBHeadTracker/releases)
[![Raspberry Pi OS](https://img.shields.io/badge/Raspberry_Pi_OS-bookworm_%C2%B7_trixie_%2864--bit%29-c51a4a?logo=raspberrypi)](docs/OTHER_INSTALL_METHODS.md#debian-packages-on-your-own-raspberry-pi-os)
[![Hardware](https://img.shields.io/badge/hardware-Raspberry_Pi_4_%C2%B7_Camera_Module_2-c51a4a)](#what-you-need)

Head tracking for your racing sim, made from a Raspberry Pi and its camera.

The Pi sits on top of your monitor and watches your head. When you turn your head, the view in the sim turns with it. Your PC sees the tracker as a normal USB joystick: no driver and no extra software on the PC. You set it up from your phone or PC in a web browser.

Tested with Le Mans Ultimate. Any sim that lets you put a joystick axis on "look left/right" and "look up/down" works the same way.

![The Status page: the tracker follows the head](docs/images/status.jpg)

## What you need

| Part | Notes |
|---|---|
| **Raspberry Pi 4** | Any memory size. |
| **Raspberry Pi Camera Module 2** | With the ribbon cable that comes with it. |
| **microSD card** | 8 GB or more. |
| **USB cable**, USB‑C to your PC | Must be a data cable, not a charge-only cable. The Pi gets its power through it too. |
| **A mount for the monitor** | Recommended: the [3D-printed monitor mount](hardware/case/README.md) for a Pi 4 in a passive aluminium case. Printed and in use. |
| **A phone** (or a laptop with Wi-Fi) | For the Wi-Fi setup, once. |

On the PC: [Raspberry Pi Imager](https://www.raspberrypi.com/software/) to write the SD card.

## Install

1. **Download** the newest image from the [releases](https://github.com/torstenknoefel/RPiUSBHeadTracker/releases): the file `image_…-headtracker-<version>.img.xz`. You do not need to unpack it.
2. **Write it** with Raspberry Pi Imager:
   - **Choose Device:** Raspberry Pi 4.
   - **Choose OS:** scroll down to **Use custom** and pick the downloaded file.
   - **Choose Storage:** your SD card.
   - Write. Imager asks for no settings, and you need none.
3. **Put it together:** SD card into the Pi, camera cable into the Pi's camera port, Pi on top of the monitor with the camera looking at you.
4. **Plug it in:** USB cable from the Pi's USB‑C port to the PC. Wait **3 minutes**. The first start sets up the card and restarts once; do not unplug it now.
5. **Connect it to your Wi-Fi:**
   - On your phone, open the Wi-Fi list. Join the new network **HeadTracker-XXXX** (no password).
   - A page opens by itself ("Sign in to network"). If not: turn off mobile data and open `http://10.42.0.1/portal`.
   - Pick your home Wi-Fi, type its password, press **Join**.
   - The tracker joins your Wi-Fi and the HeadTracker network goes away.
6. **Open the tracker's page:** on the PC (or on the phone, back on your home Wi-Fi), open **http://headtrack.local**.
7. **Sign in** with the PIN **1234**. The page then asks you to choose your own PIN. Each browser asks for the PIN only once.

Done. Windows also shows a new game controller, "RaspberryPi Head Tracker".

## First use

1. **Aim the camera.** Open **Config**. You see the camera picture. Turn the camera until your head is in the middle. A green box shows that the tracker found your face.
2. **Set the centre.** Sit as you drive, look straight at the screen and press **Centre**. The tracker does this by itself after every start too.
3. **Check it on the PC.** Press **Win+R**, type `joy.cpl`, press Enter. Pick "RaspberryPi Head Tracker" → **Properties**. Turn your head: the cross moves left and right. Nod: it moves up and down.
4. **Bind it in the sim.** In your sim's controller settings, move your head to the left to assign the **X axis** to looking left/right. Nod to assign the **Y axis** to looking up/down. Set the sim's own dead zone to 0 and its curve to linear; the tracker does this better.
5. **Drive.** If the view moves too much or too little, see the next part.

The **Help** page on the tracker explains all of this too, with tips for sims that only accept TrackIR-type head tracking.

## Adjusting

![The Adjust page](docs/images/adjust.jpg)

Open **Adjust**. Every change works at once, so you can try it while the sim runs. When you like it, press **Save** in the bar at the top.

| If … | Change |
|---|---|
| The view turns too much or too little | **Range left/right**: smaller = turns more. |
| Nodding moves the view too much or too little | **Range up/down**. |
| The view shakes while you hold still | **Smoothing** lower, or **Dead zone** larger. |
| The view lags behind fast head movements | **Follow speed** higher. |
| The view turns the wrong way | **Invert left/right** or **Invert up/down**. |
| The view should stay still for small movements and turn quickly for big ones | **Curve** above 1. |

**Defaults** brings back the starting values.

## Choices

You can use the tracker as it is. These are the few things you may want to change, all on the **Config** page.

### Face model

| | Best for |
|---|---|
| **YuNet** (standard) | Works well for most people. Fast, and leaves the Pi room to spare. Use this one first. |
| **NeuralNet** | Measures nodding much better and holds steadier. Try it if looking up and down is important to you, for example in a sim with a high cockpit. It keeps the Pi's processor fully busy. With NeuralNet, **Range up/down** on Adjust can be about as large as left/right. |

After a change, look straight ahead for a moment: the tracker sets the centre again.

### Face search (YuNet only)

**Around the face** (standard) is faster and just as steady. Only switch to **Whole picture** if the tracker often loses your face.

### Camera

Leave it at the standard settings (640 × 480, 30 frames per second). New camera settings run on trial first: press **Keep** within 30 seconds, or the old ones come back by themselves. So you cannot break anything.

### Wi-Fi

To change the Wi-Fi later: **Config → Change Wi-Fi**. If the tracker cannot find its Wi-Fi for 90 seconds, it opens the **HeadTracker-XXXX** network again, so you can always set it up from your phone.

### Unplugging

You can unplug the tracker at any time, also while it runs. Its system is read-only, so nothing on the SD card can break.

## Updating

The bar at the top of the page tells you when there is a new version or security fixes for the system. Open **Config → Updates**, leave the boxes ticked and press **Install**. This takes a few minutes and restarts the tracker. Do not unplug it meanwhile, and not while you drive.

The tracker needs internet through your Wi-Fi for this.

## Common problems

| Problem | What to do |
|---|---|
| No **HeadTracker-XXXX** network | Wait 3 minutes after plugging in. The first start takes longest. |
| The Wi-Fi setup page does not open | Turn off mobile data on the phone and open `http://10.42.0.1/portal`. |
| `http://headtrack.local` does not open | Use the tracker's address instead: your router lists it as "headtrack". Some phones do not know `.local` names. |
| No game controller on the PC | Use a data cable (not charge-only) and the Pi's USB‑C port. Try another USB port on the PC. |
| "No face found" | Aim the camera at your face (Config shows the picture). More light helps. |
| The view shakes or drifts | See [Adjusting](#adjusting). Press **Centre** again. |
| Forgot the PIN | Put the SD card into the PC. Make an empty file named `reset-pin` on it. Put the card back and start the tracker. The PIN is 1234 again. |
| Anything else | Open **Help** on the tracker's page, part **Problems**. |

## More

- [Other install methods](docs/OTHER_INSTALL_METHODS.md): Wi-Fi already set up in Imager, the Debian packages for your own Raspberry Pi OS, building it yourself.
- [How it works](docs/HOW_IT_WORKS.md): every page in detail, the head tracking, security, the code and its libraries.
- [Monitor mount](hardware/case/README.md): the 3D-printed case, with STL files.

## Licence

[MIT](LICENSE). The libraries, fonts and face models it downloads keep their own licences; see [Libraries](docs/HOW_IT_WORKS.md#libraries) and [NeuralNet face model](docs/HOW_IT_WORKS.md#neuralnet-face-model).

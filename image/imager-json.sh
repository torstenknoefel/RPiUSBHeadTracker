#!/bin/bash
# Writes a content repository file for Raspberry Pi Imager 2.x for the image.
#
#   image/imager-json.sh <image .img.xz> <url of the image> > rpi-headtracker-imager.json
#
# Imager 2.x only offers its customisation (Wi-Fi, user, SSH, hostname) for an
# image listed in such a file with its "init_format"; a file picked with
# "Use custom" gets none. The image is trixie with cloud-init, so the format is
# "cloudinit-rpi". In Imager: App Options -> Content Repository -> Use custom
# file (or the URL of this file), then pick the OS from the list.
#
# <url> is where Imager downloads the image: the release asset, or
# file:///C:/path/to/image.img.xz for a local file (that works on Windows too).

set -euo pipefail

if [ $# -ne 2 ]; then
  echo "Usage: $0 <image .img.xz> <url of the image>" >&2
  exit 1
fi
IMG="$1"
URL="$2"

NAME=$(basename "$IMG")
# <date>-headtracker-<version>.img.xz, see build.sh (pi-gen writes image_<date>-...)
VERSION=$(echo "$NAME" | sed -n 's/.*-headtracker-\([0-9][0-9.]*\)\.img\.xz$/\1/p')
DATE=$(echo "$NAME" | sed -n 's/^\(image_\)\{0,1\}\([0-9]\{4\}-[0-9]\{2\}-[0-9]\{2\}\)-.*/\2/p')
if [ -z "$VERSION" ] || [ -z "$DATE" ]; then
  echo "$NAME is not <date>-headtracker-<version>.img.xz" >&2
  exit 1
fi

DOWNLOAD_SIZE=$(stat -c %s "$IMG")
DOWNLOAD_SHA=$(sha256sum "$IMG" | cut -d' ' -f1)
# size and checksum of the unpacked image, which Imager checks after writing
EXTRACT_SIZE=$(xz --robot --list "$IMG" | awk '$1 == "totals" { print $5 }')
EXTRACT_SHA=$(xz -dc "$IMG" | sha256sum | cut -d' ' -f1)

cat <<EOF
{
  "imager": {
    "devices": [
      {
        "name": "Raspberry Pi 4",
        "tags": ["pi4-64bit"],
        "default": true,
        "description": "Raspberry Pi 4 Model B",
        "matching_type": "inclusive"
      }
    ]
  },
  "os_list": [
    {
      "name": "RPi USB Head Tracker $VERSION",
      "description": "Raspberry Pi OS Lite (trixie, 64-bit) with the head tracker and its Wi-Fi setup. Name on the network: headtrack.",
      "url": "$URL",
      "extract_size": $EXTRACT_SIZE,
      "extract_sha256": "$EXTRACT_SHA",
      "image_download_size": $DOWNLOAD_SIZE,
      "image_download_sha256": "$DOWNLOAD_SHA",
      "release_date": "$DATE",
      "init_format": "cloudinit-rpi",
      "devices": ["pi4-64bit"]
    }
  ]
}
EOF

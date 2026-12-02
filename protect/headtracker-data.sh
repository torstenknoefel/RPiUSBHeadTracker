#!/bin/sh
# Mounts the data partition (label "htdata") at /data and keeps there what has
# to survive a restart while the system is read-only:
#   /var/lib/rpi-headtracker               the head tracker's settings
#   /etc/NetworkManager/system-connections  the saved Wi-Fi networks
#   /var/lib/rpi-headtracker-update         updates: the last result, one waiting for the restart
# Each folder is copied to /data the first time and then mounted over its place
# (bind mount), so the programs keep their usual paths.
#
# On the first start of the SD card image the partition is new (see
# initramfs/scripts/local-premount/headtracker-data, which leaves a note in /run): only then
# is it formatted. Without a data partition (a development Pi) nothing happens
# and everything stays where it is.
#
# Runs as root from rpi-headtracker-data.service, before NetworkManager and the
# head tracker start.

LABEL=htdata
DATA=/data
NOTE=/run/rpi-headtracker-data-new
# ext4 with full journalling: after a power cut a file is either the old or the new one
MOUNT_OPTIONS=noatime,data=journal

log() { echo "$*"; }

if [ -f "$NOTE" ]; then
  new=$(cat "$NOTE")
  if [ -b "$new" ]; then
    log "Formatting the new data partition $new"
    mkfs.ext4 -q -F -L "$LABEL" "$new" || { log "mkfs.ext4 failed"; exit 1; }
    udevadm trigger --settle "$new" 2>/dev/null || udevadm settle
  fi
  rm -f "$NOTE"
fi

dev=/dev/disk/by-label/$LABEL
udevadm settle --timeout=10 2>/dev/null
if [ ! -b "$dev" ]; then
  log "No data partition ($LABEL): settings stay on the system partition"
  exit 0
fi

if ! mountpoint -q "$DATA"; then
  mkdir -p "$DATA"
  # -p repairs what a power cut can leave behind without asking (exit 1 and 2 are repairs)
  e2fsck -p "$dev"
  [ $? -le 2 ] || log "e2fsck found errors on $dev; mounting anyway"
  mount -t ext4 -o "$MOUNT_OPTIONS" "$dev" "$DATA" || { log "Cannot mount $dev"; exit 1; }
fi

# keep <folder> <name in /data> [owner]: copy once, then mount over the folder
keep() {
  src=$1
  dst=$DATA/$2
  if [ ! -d "$dst" ]; then
    rm -rf "$dst.new"
    mkdir -p "$(dirname "$dst")"
    if [ -d "$src" ]; then
      cp -a "$src" "$dst.new"
    else
      mkdir "$dst.new"
      [ -z "${3:-}" ] || chown "$3" "$dst.new"
    fi
    sync
    mv "$dst.new" "$dst"
    sync
    log "Copied $src to $dst"
  fi
  mkdir -p "$src"
  mountpoint -q "$src" || mount --bind "$dst" "$src"
}

if getent passwd headtracker >/dev/null; then
  keep /var/lib/rpi-headtracker rpi-headtracker headtracker:headtracker
fi
keep /etc/NetworkManager/system-connections NetworkManager/system-connections
# result of the last update and an update waiting for the restart (rpi-headtracker-update)
keep /var/lib/rpi-headtracker-update rpi-headtracker-update
# Not /etc/netplan: the Wi-Fi from Raspberry Pi Imager is written there once,
# by cloud-init at the first start, while the system is still writable, so it
# stays on the system partition. netplan reads it at the very beginning of each
# start, before /data is mounted.

log "Data partition mounted at $DATA"
exit 0

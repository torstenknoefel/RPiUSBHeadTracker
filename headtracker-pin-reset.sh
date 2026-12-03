#!/bin/sh
# Forgotten PIN for the head tracker's web page (see Auth.h).
#
# Runs as root before the tracker starts (rpi-headtracker.service, ExecStartPre=+).
# If the SD card's boot partition has a file "reset-pin" (also "reset-pin.txt":
# Windows adds that ending without showing it), the PIN goes back to 1234 and
# every device has to sign in again: the file with the PIN and the devices is
# deleted. Then the reset file is removed, so it happens only once.
# The boot partition is read-only with rpi-headtracker-protect: it is made
# writable for a moment.

AUTH=/var/lib/rpi-headtracker/auth

for dir in /boot/firmware /boot; do
  mountpoint -q "$dir" || continue
  for name in reset-pin reset-pin.txt RESET-PIN RESET-PIN.TXT; do
    file="$dir/$name"
    [ -e "$file" ] || continue
    rm -f "$AUTH" "$AUTH.new"
    readonly=0
    if findmnt -n -o OPTIONS "$dir" | tr ',' '\n' | grep -qx ro; then
      readonly=1
      mount -o remount,rw "$dir" || true
    fi
    rm -f "$file"
    sync
    [ "$readonly" = 1 ] && mount -o remount,ro "$dir"
    echo "Head tracker: $file found, the web page PIN is 1234 again and all devices are signed out"
    exit 0
  done
done
exit 0

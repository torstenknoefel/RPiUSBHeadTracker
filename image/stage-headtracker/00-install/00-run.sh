#!/bin/bash -e
# Installs the head tracker packages into the image. image/build.sh puts the
# packages built by the Package workflow (rpi-headtracker, rpi-headtracker-wifi,
# rpi-headtracker-protect, rpi-headtracker-update, +deb13) into files/. Their
# install scripts create the user "headtracker", enable the services and add
# the USB device mode to config.txt; nothing starts here (no systemd in the build). The read-only
# system (rpi-headtracker-protect) switches itself on after the first start of
# the card. The packages wait in /opt, not /tmp: pi-gen
# mounts its own /tmp over the image's while it runs commands inside it.

install -d "${ROOTFS_DIR}/opt/headtracker-debs"
install -m 644 files/*.deb "${ROOTFS_DIR}/opt/headtracker-debs/"

on_chroot << CHROOT
apt-get install -y /opt/headtracker-debs/*.deb
rm -rf /opt/headtracker-debs
CHROOT

# Check the result, so a broken image fails the build instead of the user
grep -q '^dtoverlay=dwc2,dr_mode=peripheral' "${ROOTFS_DIR}/boot/firmware/config.txt"
test -L "${ROOTFS_DIR}/etc/systemd/system/multi-user.target.wants/rpi-headtracker.service"
test -L "${ROOTFS_DIR}/etc/systemd/system/multi-user.target.wants/rpi-headtracker-wifi.service"
test -L "${ROOTFS_DIR}/etc/systemd/system/sysinit.target.wants/rpi-headtracker-data.service"
test -L "${ROOTFS_DIR}/etc/systemd/system/cloud-init.target.wants/rpi-headtracker-protect-firstboot.service"
test -L "${ROOTFS_DIR}/etc/systemd/system/timers.target.wants/rpi-headtracker-update-check.timer"
test -L "${ROOTFS_DIR}/etc/systemd/system/multi-user.target.wants/rpi-headtracker-update-resume.service"
test -f "${ROOTFS_DIR}/usr/lib/systemd/system/rpi-headtracker-update@.service"
test -x "${ROOTFS_DIR}/usr/share/initramfs-tools/scripts/local-premount/headtracker-data"
test -x "${ROOTFS_DIR}/usr/share/initramfs-tools/scripts/init-bottom/overlayroot"
# The first start grows the system partition to the end of the card ("resize"),
# which makes room for the data partition
grep -q ' resize' "${ROOTFS_DIR}/boot/firmware/cmdline.txt"

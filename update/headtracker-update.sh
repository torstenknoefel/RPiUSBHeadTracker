#!/bin/sh
# Updates for the head tracker, started from the Config page (Updates). Runs as
# root, from systemd services the program (user "headtracker") may start:
#
#   headtracker-update.sh check            rpi-headtracker-update-check.service (also daily, by its timer):
#                                          is there a newer head tracker release, are there
#                                          system updates (how many, how many security fixes)
#   headtracker-update.sh start tracker    rpi-headtracker-update@tracker.service: the newest
#                                          head tracker release from GitHub
#   headtracker-update.sh start system     rpi-headtracker-update@system.service: Raspberry Pi OS
#                                          updates (apt full-upgrade), then a restart
#   headtracker-update.sh start all        rpi-headtracker-update@all.service: both in one go (one
#                                          restart cycle): the head tracker first, then the system
#   headtracker-update.sh resume           rpi-headtracker-update-resume.service, at the start
#
# With the read-only system on (rpi-headtracker-protect), nothing can be
# installed while it runs: "start" switches it off and restarts; "resume" then
# installs in the normal, writable system, switches the read-only system on
# again and restarts once more. The Pi must stay plugged in for those few minutes.
#
# The web page reads (key=value lines):
#   /run/rpi-headtracker-update/check      result of the last check
#   /run/rpi-headtracker-update/checking   while a check runs
#   /run/rpi-headtracker-update/progress   while an update runs (mode, step)
#   /var/lib/rpi-headtracker-update/last   how the last update ended (on /data
#                                          with the read-only system, so it survives the restarts)

set -u
export LC_ALL=C DEBIAN_FRONTEND=noninteractive
PATH=/usr/sbin:/usr/bin:/sbin:/bin

REPO=torstenknoefel/RPiUSBHeadTracker
PACKAGES="rpi-headtracker rpi-headtracker-wifi rpi-headtracker-protect rpi-headtracker-update"
RUN=/run/rpi-headtracker-update
STATE=/var/lib/rpi-headtracker-update
PENDING=$STATE/pending
PROTECT=/usr/sbin/rpi-headtracker-protect

mkdir -p "$RUN" "$STATE"
chmod 755 "$RUN" "$STATE"

# (to stderr: the install functions print their result on stdout)
log() { echo "$*" >&2; }

# write_values <file> key=value...: written to a new file and renamed, so a
# reader never sees half of it
write_values() {
  f=$1
  shift
  : > "$f.new"
  for kv in "$@"; do
    printf '%s\n' "$kv" | tr -d '\n' >> "$f.new"
    printf '\n' >> "$f.new"
  done
  chmod 644 "$f.new"
  mv "$f.new" "$f"
}

# value <file> <key>
value() { sed -n "s/^$2=//p" "$1" 2>/dev/null | head -1; }

progress() {
  log "$2"
  write_values "$RUN/progress" "mode=$1" "step=$2"
}

# finish <mode> ok|failed <message>: the result for the web page
finish() {
  log "Update ($1): $2 - $3"
  write_values "$STATE/last" "mode=$1" "result=$2" "message=$3" "time=$(date +%s)" \
    "version=$(tracker_version)"
  rm -f "$RUN/progress"
  sync
}

# One update at a time (the lock goes with the process)
lock() { exec 9>"$RUN/lock" && flock -n 9; }

read_only_now() { grep -q "overlayroot=tmpfs" /proc/cmdline; }

# Version of the installed package rpi-headtracker without the Debian release
# ("0.1.2" for "0.1.2+deb13"); empty if it is not installed as a package
tracker_version() {
  v=$(dpkg-query -W -f='${db:Status-Status} ${Version}' rpi-headtracker 2>/dev/null) || return 0
  case "$v" in
    "installed "*) v=${v#installed }; echo "${v%%+*}" ;;
  esac
}

# The newest release on GitHub ("0.1.3"), from where .../releases/latest leads
latest_release() {
  url=$(curl -fsS -o /dev/null -w '%{redirect_url}' --max-time 30 "https://github.com/$REPO/releases/latest") || return 1
  v=${url##*/tag/v}
  case "$v" in
    [0-9]*.[0-9]*) echo "$v" ;;
    *) return 1 ;;
  esac
}

# Debian release of the packages: deb12 (bookworm), deb13 (trixie)
debian_suffix() { echo "deb$(cut -d. -f1 /etc/debian_version)"; }

# apt with its own package lists in /run: a check leaves nothing behind (with
# the read-only system everything written would stay in RAM until the restart)
apt_check() {
  apt-get -o Dir::State::Lists="$RUN/apt/lists" -o Dir::Cache="$RUN/apt/cache" \
          -o APT::Sandbox::User=root "$@"
}

do_check() {
  touch "$RUN/checking"
  trap 'rm -f "$RUN/checking"; rm -rf "$RUN/apt"' EXIT

  installed=$(tracker_version)
  latest=""
  tracker_error=""
  if latest=$(latest_release); then :; else
    latest=""
    tracker_error="GitHub could not be reached"
  fi

  updates=""
  security=""
  system_error=""
  rm -rf "$RUN/apt"
  mkdir -p "$RUN/apt/lists/partial" "$RUN/apt/cache/archives/partial"
  if apt_check -qq update >"$RUN/apt/update.log" 2>&1; then
    apt_check -s full-upgrade 2>/dev/null | grep '^Inst ' > "$RUN/apt/inst"
    updates=$(wc -l < "$RUN/apt/inst")
    security=$(grep -ci 'security' "$RUN/apt/inst")
  else
    system_error="The package sources could not be reached"
  fi

  write_values "$RUN/check" "time=$(date +%s)" \
    "tracker_installed=$installed" "tracker_latest=$latest" "tracker_error=$tracker_error" \
    "system_updates=$updates" "system_security=$security" "system_error=$system_error"
  log "Check: head tracker ${installed:-not installed as a package}, newest ${latest:-?};" \
      "system updates ${updates:-?} (security ${security:-?})"
}

# Installs; prints what went wrong (the last lines of apt's output) and fails if it did not work
install_tracker() {
  latest=$(latest_release) || { echo "GitHub could not be reached"; return 1; }
  suffix=$(debian_suffix)
  dir=$RUN/debs
  rm -rf "$dir"
  mkdir -p "$dir"
  for p in $PACKAGES; do
    dpkg-query -W -f='${db:Status-Status}' "$p" 2>/dev/null | grep -q '^installed$' || continue
    arch=all
    [ "$p" = rpi-headtracker ] && arch=$(dpkg --print-architecture)
    file="${p}_${latest}+${suffix}_${arch}.deb"
    progress "$MODE" "Downloading $file"
    if ! curl -fsSL --max-time 600 -o "$dir/$file" "https://github.com/$REPO/releases/download/v$latest/$file"; then
      rm -f "$dir/$file"
      # a package the release does not have (yet) stays as it is
      [ "$p" = rpi-headtracker ] && { echo "Download of $file failed"; return 1; }
      log "$file is not in release v$latest, $p stays as it is"
    fi
  done
  progress "$MODE" "Installing the head tracker $latest"
  apt-get -q update >/dev/null 2>&1  # for packages the new version may need
  if ! apt-get -y -q install "$dir"/*.deb > "$RUN/apt-output" 2>&1; then
    tail -n 3 "$RUN/apt-output"
    return 1
  fi
  rm -rf "$dir"
  echo "Head tracker $latest installed"
}

install_system() {
  progress "$MODE" "Loading the package lists"
  if ! apt-get -q update > "$RUN/apt-output" 2>&1; then
    tail -n 3 "$RUN/apt-output"
    return 1
  fi
  progress "$MODE" "Installing the system updates (this takes a while)"
  if ! apt-get -y -q -o Dpkg::Options::=--force-confdef -o Dpkg::Options::=--force-confold \
       full-upgrade > "$RUN/apt-output" 2>&1; then
    tail -n 3 "$RUN/apt-output"
    return 1
  fi
  n=$(grep -c '^Setting up ' "$RUN/apt-output")
  apt-get -q clean
  if [ "$n" = 1 ]; then echo "System updated (1 package)"; else echo "System updated ($n packages)"; fi
}

# run_update <mode>: installs (tracker, system or all), writes the result; true if it worked
run_update() {
  MODE=$1
  SYSTEM_DONE=0  # the system updates were installed (they need a restart)
  # The read-only system also mounts the boot partition read-only, and switching
  # it off leaves it so: kernel, firmware and initramfs updates write there
  if mountpoint -q /boot/firmware && ! read_only_now; then
    mount -o remount,rw /boot/firmware || log "The boot partition stays read-only"
  fi
  dpkg --configure -a >/dev/null 2>&1  # finish what a power cut may have interrupted
  case "$1" in
    tracker) msg=$(install_tracker); rc=$? ;;
    system) msg=$(install_system); rc=$?; [ $rc -eq 0 ] && SYSTEM_DONE=1 ;;
    all)
      # both, the system even if the head tracker did not work; one message for both
      msg=$(install_tracker); rc=$?
      if msg_system=$(install_system); then SYSTEM_DONE=1; else rc=1; fi
      msg="$msg; $msg_system"
      ;;
  esac
  msg=$(printf '%s' "$msg" | tr '\r\n' '  ' | tr -s ' ' | cut -c1-300)
  if [ $rc -eq 0 ]; then
    finish "$1" ok "$msg"
  else
    finish "$1" failed "${msg:-The update did not work}"
  fi
  # the next check shows what is left
  rm -f "$RUN/check"
  return $rc
}

do_start() {
  mode=$1
  lock || { log "An update is running already"; exit 1; }
  if [ "$mode" = tracker ] || [ "$mode" = all ]; then
    progress "$mode" "Looking for the newest head tracker"
    problem=""
    installed=$(tracker_version)
    if [ -z "$installed" ]; then
      problem="This head tracker was not installed from its package (development setup): update it from the source."
    elif ! latest=$(latest_release); then
      problem="GitHub could not be reached"
    # (a file "force" in /run: install the newest release even if it is not newer, for testing)
    elif dpkg --compare-versions "$latest" le "$installed" && [ ! -e "$RUN/force" ]; then
      [ "$mode" = tracker ] && { finish tracker ok "The head tracker is up to date ($installed)"; exit 0; }
      mode=system  # all: only the system updates are left
    fi
    if [ -n "$problem" ]; then
      [ "$mode" = tracker ] && { finish tracker failed "$problem"; exit 1; }
      log "$problem - only the system updates"
      mode=system
    fi
  fi

  if read_only_now; then
    # Install after a restart into the writable system
    progress "$mode" "Restarting into the writable system"
    write_values "$PENDING" "mode=$mode" "tries=0"
    sync
    if ! "$PROTECT" off >/dev/null; then
      rm -f "$PENDING"
      finish "$mode" failed "The read-only system could not be switched off"
      exit 1
    fi
    systemctl reboot --no-block
    exit 0
  fi

  run_update "$mode"
  rc=$?
  if [ "$SYSTEM_DONE" = 1 ]; then
    log "Restarting for the new system"
    systemctl reboot --no-block
  fi
  exit $rc
}

do_resume() {
  [ -f "$PENDING" ] || exit 0
  lock || exit 1
  mode=$(value "$PENDING" mode)
  tries=$(value "$PENDING" tries)
  tries=$(( ${tries:-0} + 1 ))
  case "$mode" in tracker|system|all) ;; *) rm -f "$PENDING"; exit 0 ;; esac

  if read_only_now; then
    # still read-only: switching off did not work, nothing can be installed
    rm -f "$PENDING"
    finish "$mode" failed "The read-only system could not be switched off"
    exit 1
  fi
  if [ $tries -gt 2 ]; then
    finish "$mode" failed "The update was interrupted twice; the system was left as it is"
  else
    write_values "$PENDING" "mode=$mode" "tries=$tries"
    sync
    progress "$mode" "Waiting for the network"
    for i in $(seq 1 30); do
      curl -fsS -o /dev/null --max-time 5 https://github.com && break
      sleep 2
    done
    # the Pi has no clock: wait for the time from the network, so the result has the right time
    for i in $(seq 1 15); do
      [ "$(timedatectl show -p NTPSynchronized --value 2>/dev/null)" = yes ] && break
      sleep 2
    done
    run_update "$mode"
  fi

  progress "$mode" "Switching the read-only system on again"
  if mountpoint -q /data && "$PROTECT" on >/dev/null; then :; else
    log "The read-only system could not be switched on again"
  fi
  rm -f "$PENDING" "$RUN/progress"
  sync
  systemctl reboot --no-block
}

case "${1:-}" in
  check) do_check ;;
  start)
    case "${2:-}" in
      tracker|system|all) do_start "$2" ;;
      *) echo "Usage: $0 start tracker|system|all" >&2; exit 2 ;;
    esac
    ;;
  resume) do_resume ;;
  *) echo "Usage: $0 check | start tracker|system|all | resume" >&2; exit 2 ;;
esac

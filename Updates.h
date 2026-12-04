#pragma once
#include <cstdint>
#include <map>
#include <string>

// Updates from the Config page (Debian package rpi-headtracker-update): what the
// last check found, whether an update runs, how the last one ended, and
// starting a check or an update. The work is done as root by
// update/headtracker-update.sh in systemd services; the program (user
// "headtracker") may start them (polkit rule) and reads the files they write.

struct UpdateStatus
{
  bool available = false;       // the update package is installed
  // the last check (in /run, so none after a restart until the timer runs)
  int64_t checked = 0;          // when (Unix time), 0 = not yet
  bool checking = false;        // a check runs now
  std::string tracker_installed;  // "0.1.2"; "" = not installed from the package
  std::string tracker_latest;     // newest release on GitHub; "" = unknown
  std::string tracker_error;
  int system_updates = -1;      // -1 = unknown
  int system_security = -1;
  std::string system_error;
  // an update that runs now
  std::string running;          // "tracker", "system", "all" (both) or ""
  std::string step;             // what it does right now
  // how the last update ended
  std::string last_mode;        // "tracker", "system", "all" (both) or "" (none yet)
  std::string last_result;      // "ok" or "failed"
  std::string last_message;
  int64_t last_time = 0;

  // A newer head tracker than the installed one
  bool tracker_new() const;
};

namespace updates
{
  // "key=value" lines; lines without '=' are left out, the first '=' splits
  std::map<std::string, std::string> parse_values(const std::string& text);
  // -1 if a < b, 0 if equal, 1 if a > b, for versions like "0.1.2" and "0.1.10"
  // (numbers compared as numbers, missing parts count as 0)
  int compare_versions(const std::string& a, const std::string& b);
  // The status from the files' contents ("" if a file is missing)
  UpdateStatus status_from(bool available, bool checking, const std::string& check,
                           const std::string& progress, const std::string& last);
}

class Updates
{
public:
  // The folders can be changed for tests (environment HEADTRACKER_UPDATE_RUN,
  // HEADTRACKER_UPDATE_STATE, HEADTRACKER_UPDATE_SCRIPT)
  Updates();

  UpdateStatus status() const;
  // Starts "check", "tracker", "system" or "all" (both in one go; systemctl start --no-block); false
  // and 'error' if it could not be started
  bool start(const std::string& what, std::string& error) const;

private:
  std::string run_dir_;
  std::string state_dir_;
  std::string script_;
};

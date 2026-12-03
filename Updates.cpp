#include "Updates.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <vector>

#include <unistd.h>

#include "Command.h"

bool UpdateStatus::tracker_new() const
{
  return !tracker_installed.empty() && !tracker_latest.empty()
      && updates::compare_versions(tracker_latest, tracker_installed) > 0;
}

namespace updates
{
  std::map<std::string, std::string> parse_values(const std::string& text)
  {
    std::map<std::string, std::string> values;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r')
        line.pop_back();
      const auto eq = line.find('=');
      if (eq == std::string::npos || eq == 0)
        continue;
      values[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return values;
  }

  // The numbers of a version ("0.1.10" -> 0, 1, 10); stops at anything else
  static std::vector<long> version_parts(const std::string& v)
  {
    std::vector<long> parts;
    size_t i = 0;
    while (i < v.size() && isdigit(static_cast<unsigned char>(v[i]))) {
      long n = 0;
      while (i < v.size() && isdigit(static_cast<unsigned char>(v[i])))
        n = n * 10 + (v[i++] - '0');
      parts.push_back(n);
      if (i < v.size() && v[i] == '.')
        ++i;
      else
        break;
    }
    return parts;
  }

  int compare_versions(const std::string& a, const std::string& b)
  {
    const auto pa = version_parts(a), pb = version_parts(b);
    for (size_t i = 0; i < std::max(pa.size(), pb.size()); ++i) {
      const long x = i < pa.size() ? pa[i] : 0;
      const long y = i < pb.size() ? pb[i] : 0;
      if (x != y)
        return x < y ? -1 : 1;
    }
    return 0;
  }

  static int64_t to_int(const std::string& s, int64_t fallback)
  {
    try {
      size_t used = 0;
      const long long v = std::stoll(s, &used);
      return used == s.size() ? v : fallback;
    }
    catch (const std::exception&) {
      return fallback;
    }
  }

  UpdateStatus status_from(bool available, bool checking, const std::string& check,
                           const std::string& progress, const std::string& last)
  {
    UpdateStatus s;
    s.available = available;
    s.checking = checking;

    auto c = parse_values(check);
    s.checked = to_int(c["time"], 0);
    s.tracker_installed = c["tracker_installed"];
    s.tracker_latest = c["tracker_latest"];
    s.tracker_error = c["tracker_error"];
    s.system_updates = int(to_int(c["system_updates"], -1));
    s.system_security = int(to_int(c["system_security"], -1));
    s.system_error = c["system_error"];

    auto p = parse_values(progress);
    if (p["mode"] == "tracker" || p["mode"] == "system" || p["mode"] == "all") {
      s.running = p["mode"];
      s.step = p["step"];
    }

    auto l = parse_values(last);
    if (l["mode"] == "tracker" || l["mode"] == "system" || l["mode"] == "all") {
      s.last_mode = l["mode"];
      s.last_result = l["result"] == "ok" ? "ok" : "failed";
      s.last_message = l["message"];
      s.last_time = to_int(l["time"], 0);
    }
    return s;
  }
}

static std::string env_or(const char* name, const char* fallback)
{
  const char* v = std::getenv(name);
  return (v != nullptr && *v != '\0') ? std::string(v) : std::string(fallback);
}

// Contents of a file; "" if it cannot be read
static std::string read_file(const std::string& path)
{
  std::ifstream f(path);
  if (!f)
    return {};
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}

Updates::Updates()
  : run_dir_(env_or("HEADTRACKER_UPDATE_RUN", "/run/rpi-headtracker-update")),
    state_dir_(env_or("HEADTRACKER_UPDATE_STATE", "/var/lib/rpi-headtracker-update")),
    script_(env_or("HEADTRACKER_UPDATE_SCRIPT", "/usr/lib/rpi-headtracker/headtracker-update.sh"))
{
}

UpdateStatus Updates::status() const
{
  return updates::status_from(access(script_.c_str(), X_OK) == 0,
                              access((run_dir_ + "/checking").c_str(), F_OK) == 0,
                              read_file(run_dir_ + "/check"),
                              read_file(run_dir_ + "/progress"),
                              read_file(state_dir_ + "/last"));
}

bool Updates::start(const std::string& what, std::string& error) const
{
  std::string unit;
  if (what == "check")
    unit = "rpi-headtracker-update-check.service";
  else if (what == "tracker" || what == "system" || what == "all")
    unit = "rpi-headtracker-update@" + what + ".service";
  else {
    error = "Unknown update: " + what;
    return false;
  }
  std::string output;
  // --no-block: the update runs on after the answer (and may restart the Pi)
  const int rc = run_command({ "systemctl", "start", "--no-block", unit }, output, 20);
  if (rc != 0) {
    // the first line says it ("Failed to start ...: Interactive authentication required.")
    output = output.substr(0, output.find('\n'));
    error = output.empty() ? "systemctl failed" : output;
    return false;
  }
  return true;
}

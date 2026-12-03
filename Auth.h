#pragma once
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

// PIN login for the web page.
//
// The PIN is asked for once per device (browser): after the login the device
// gets a random token as a cookie. A token stays valid for a year after the
// device last used it; a device in use is renewed once a month, so it never
// has to log in again. The tracker keeps only a hash of each token, with a
// name for the device ("Chrome on Android") and when it was last used, so a
// single device can be signed out on the Config page.
//
// Until the user sets a PIN of their own, the PIN is 1234 and the web page
// asks for a new one right after the login. Setting a PIN signs out all other
// devices. After 5 wrong PINs in a row every further try has to wait, from 30
// seconds doubling up to an hour, so guessing a 4-digit PIN takes many weeks.
//
// Kept in one file (normally /var/lib/rpi-headtracker/auth, only readable by
// the tracker): the PIN as a salted yescrypt hash, then a line per device.
// Deleting the file (a file "reset-pin" on the boot partition does that at
// the next start, see headtracker-pin-reset.sh) puts back 1234.
//
// Times are seconds since 1970 and come from the caller (tests). The Pi has no
// clock of its own: until it has the time from the internet its clock may be
// behind, so a token is never refused for being "from the future".

struct AuthDevice
{
  std::string id;          // short random name of the entry (for "sign out")
  std::string name;        // "Chrome on Android"
  int64_t created = 0;     // login
  int64_t renewed = 0;     // the cookie was last sent again (the year starts again)
  int64_t last_used = 0;
};

class Auth
{
public:
  static constexpr const char* default_pin = "1234";
  static constexpr int64_t token_lifetime = 365LL * 24 * 3600;  // after the last renewal
  static constexpr int64_t renew_after = 30LL * 24 * 3600;
  static constexpr int free_tries = 5;             // wrong PINs before the waiting starts
  static constexpr int64_t first_wait = 30;        // seconds, doubling with each wrong PIN
  static constexpr int64_t longest_wait = 3600;
  static constexpr std::size_t max_devices = 50;   // the oldest unused one goes

  // 'file': where PIN and devices are kept; empty: only in memory (tests)
  explicit Auth(std::string file);

  // true until the user has set a PIN of their own (the PIN is 1234)
  bool pin_is_default() const;

  // 4 to 8 digits
  static bool valid_pin(const std::string& pin);

  struct Login
  {
    bool ok = false;
    std::string token;  // for the cookie
    int64_t wait = 0;   // seconds until the next try (too many wrong PINs)
  };
  // Checks the PIN; right: a new token for this device
  Login login(const std::string& pin, const std::string& device_name, int64_t now);

  struct Check
  {
    std::string device;  // id of the device ("" = no valid token)
    bool renew = false;  // send the cookie again (the year starts again)
  };
  Check check(const std::string& token, int64_t now);

  enum class Change { ok, wrong_pin, invalid, is_default, wait };
  // New PIN. 'current' is not checked while the PIN is still 1234 (the user
  // has just logged in with it). All devices except 'keep_device' are signed out.
  Change change_pin(const std::string& current, const std::string& pin, const std::string& keep_device,
                    int64_t now);

  std::vector<AuthDevice> devices() const;
  bool sign_out(const std::string& device);

  // Seconds until the next PIN try is allowed (0: now)
  int64_t wait(int64_t now) const;

  // Name for a device from its browser's User-Agent ("Firefox on Windows")
  static std::string device_name(const std::string& user_agent);

  // Value of a cookie in a Cookie header ("a=1; ht_token=xyz" -> "xyz")
  static std::string cookie_value(const std::string& header, const std::string& name);

  // SHA-256 as 64 hex digits (the tokens are kept only as this)
  static std::string sha256_hex(const std::string& data);

private:
  struct Entry
  {
    AuthDevice device;
    std::string token_hash;
  };

  bool pin_matches(const std::string& pin) const;  // caller holds mtx_
  int64_t wait_locked(int64_t now) const;          // caller holds mtx_
  bool too_soon(int64_t now) const;                // caller holds mtx_
  void failed(int64_t now);                        // caller holds mtx_
  void load();
  void save() const;                               // caller holds mtx_

  const std::string file_;
  mutable std::mutex mtx_;
  std::string pin_hash_;  // empty: the default PIN
  std::vector<Entry> entries_;
  int failures_ = 0;
  int64_t last_failure_ = 0;
  int64_t saved_use_ = 0;  // last_used is written to the file at most once a day
};

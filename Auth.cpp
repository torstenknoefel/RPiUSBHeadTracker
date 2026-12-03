#include "Auth.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>

#include <crypt.h>
#include <fcntl.h>
#include <sys/random.h>
#include <unistd.h>

namespace
{
  std::string random_bytes(std::size_t n)
  {
    std::string out(n, '\0');
    std::size_t got = 0;
    while (got < n) {
      const ssize_t r = getrandom(out.data() + got, n - got, 0);
      if (r > 0)
        got += std::size_t(r);
    }
    return out;
  }

  std::string base64url(const std::string& data)
  {
    static const char* const chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    std::string out;
    uint32_t bits = 0;
    int count = 0;
    for (const unsigned char c : data) {
      bits = (bits << 8) | c;
      count += 8;
      while (count >= 6) {
        count -= 6;
        out += chars[(bits >> count) & 63];
      }
    }
    if (count > 0)
      out += chars[(bits << (6 - count)) & 63];
    return out;
  }

  std::string hex(const std::string& data)
  {
    static const char* const digits = "0123456789abcdef";
    std::string out;
    for (const unsigned char c : data) {
      out += digits[c >> 4];
      out += digits[c & 15];
    }
    return out;
  }

  bool contains(const std::string& s, const char* part)
  {
    return s.find(part) != std::string::npos;
  }

  // Salted yescrypt hash of the PIN; empty if libcrypt fails
  std::string hash_pin(const std::string& pin)
  {
    char setting[CRYPT_GENSALT_OUTPUT_SIZE];
    if (crypt_gensalt_rn("$y$", 0, nullptr, 0, setting, sizeof(setting)) == nullptr)
      return {};
    auto data = std::make_unique<crypt_data>();
    const char* h = crypt_rn(pin.c_str(), setting, data.get(), sizeof(crypt_data));
    return (h == nullptr || h[0] == '*') ? std::string() : std::string(h);
  }
}

Auth::Auth(std::string file) : file_(std::move(file))
{
  load();
}

bool Auth::pin_is_default() const
{
  std::lock_guard<std::mutex> lock(mtx_);
  return pin_hash_.empty();
}

bool Auth::valid_pin(const std::string& pin)
{
  return pin.size() >= 4 && pin.size() <= 8 && std::all_of(pin.begin(), pin.end(), ::isdigit);
}

bool Auth::pin_matches(const std::string& pin) const
{
  if (pin_hash_.empty())
    return pin == default_pin;
  auto data = std::make_unique<crypt_data>();
  const char* h = crypt_rn(pin.c_str(), pin_hash_.c_str(), data.get(), sizeof(crypt_data));
  return h != nullptr && h[0] != '*' && pin_hash_ == h;
}

int64_t Auth::wait(int64_t now) const
{
  std::lock_guard<std::mutex> lock(mtx_);
  return wait_locked(now);
}

int64_t Auth::wait_locked(int64_t now) const
{
  if (failures_ < free_tries)
    return 0;
  const int doublings = std::min(failures_ - free_tries, 20);
  const int64_t delay = std::min(first_wait << doublings, longest_wait);
  // A clock that went back must not make the wait longer than 'delay'
  return std::clamp(last_failure_ + delay - now, int64_t(0), delay);
}

bool Auth::too_soon(int64_t now) const
{
  return wait_locked(now) > 0;
}

void Auth::failed(int64_t now)
{
  ++failures_;
  last_failure_ = now;
}

Auth::Login Auth::login(const std::string& pin, const std::string& device_name, int64_t now)
{
  Login result;
  {
    std::lock_guard<std::mutex> lock(mtx_);
    if (!too_soon(now)) {
      if (!pin_matches(pin)) {
        failed(now);
      }
      else {
        failures_ = 0;
        // Expired devices go; with too many, the one unused for the longest time
        entries_.erase(std::remove_if(entries_.begin(), entries_.end(), [&](const Entry& e) {
                         return now > e.device.renewed + token_lifetime; }),
                       entries_.end());
        while (entries_.size() >= max_devices)
          entries_.erase(std::min_element(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) {
            return a.device.last_used < b.device.last_used; }));
        Entry e;
        result.token = base64url(random_bytes(32));
        e.token_hash = sha256_hex(result.token);
        e.device.id = hex(random_bytes(6));
        e.device.name = device_name.empty() ? "Browser" : device_name;
        e.device.created = e.device.renewed = e.device.last_used = now;
        entries_.push_back(e);
        save();
        result.ok = true;
        return result;
      }
    }
  }
  result.wait = wait(now);
  return result;
}

Auth::Check Auth::check(const std::string& token, int64_t now)
{
  Check result;
  if (token.empty())
    return result;
  const std::string h = sha256_hex(token);
  std::lock_guard<std::mutex> lock(mtx_);
  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.token_hash == h; });
  if (it == entries_.end())
    return result;
  if (now > it->device.renewed + token_lifetime) {
    entries_.erase(it);
    save();
    return result;
  }
  it->device.last_used = std::max(it->device.last_used, now);
  result.device = it->device.id;
  bool changed = false;
  if (now >= it->device.renewed + renew_after) {
    it->device.renewed = now;
    result.renew = true;
    changed = true;
  }
  if (now - saved_use_ >= 24 * 3600)
    changed = true;
  if (changed) {
    saved_use_ = now;
    save();
  }
  return result;
}

Auth::Change Auth::change_pin(const std::string& current, const std::string& pin, const std::string& keep_device,
                              int64_t now)
{
  std::lock_guard<std::mutex> lock(mtx_);
  if (too_soon(now))
    return Change::wait;
  if (!valid_pin(pin))
    return Change::invalid;
  if (pin == default_pin)
    return Change::is_default;
  if (!pin_hash_.empty() && !pin_matches(current)) {
    failed(now);
    return Change::wrong_pin;
  }
  const std::string h = hash_pin(pin);
  if (h.empty())
    return Change::invalid;
  pin_hash_ = h;
  failures_ = 0;
  entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                [&](const Entry& e) { return e.device.id != keep_device; }),
                 entries_.end());
  save();
  return Change::ok;
}

std::vector<AuthDevice> Auth::devices() const
{
  std::lock_guard<std::mutex> lock(mtx_);
  std::vector<AuthDevice> list;
  for (const auto& e : entries_)
    list.push_back(e.device);
  return list;
}

bool Auth::sign_out(const std::string& device)
{
  std::lock_guard<std::mutex> lock(mtx_);
  const auto it = std::find_if(entries_.begin(), entries_.end(), [&](const Entry& e) { return e.device.id == device; });
  if (it == entries_.end())
    return false;
  entries_.erase(it);
  save();
  return true;
}

std::string Auth::device_name(const std::string& ua)
{
  std::string browser = "Browser";
  if (contains(ua, "Edg/") || contains(ua, "EdgA/") || contains(ua, "EdgiOS/"))
    browser = "Edge";
  else if (contains(ua, "OPR/"))
    browser = "Opera";
  else if (contains(ua, "SamsungBrowser"))
    browser = "Samsung Internet";
  else if (contains(ua, "Firefox/") || contains(ua, "FxiOS/"))
    browser = "Firefox";
  else if (contains(ua, "Chrome/") || contains(ua, "CriOS/"))
    browser = "Chrome";
  else if (contains(ua, "Safari/"))
    browser = "Safari";
  std::string system;
  if (contains(ua, "Android"))
    system = "Android";
  else if (contains(ua, "iPhone"))
    system = "iPhone";
  else if (contains(ua, "iPad"))
    system = "iPad";
  else if (contains(ua, "Windows"))
    system = "Windows";
  else if (contains(ua, "CrOS"))
    system = "ChromeOS";
  else if (contains(ua, "Macintosh") || contains(ua, "Mac OS X"))
    system = "Mac";
  else if (contains(ua, "Linux"))
    system = "Linux";
  return system.empty() ? browser : browser + " on " + system;
}

std::string Auth::cookie_value(const std::string& header, const std::string& name)
{
  std::size_t pos = 0;
  while (pos < header.size()) {
    std::size_t end = header.find(';', pos);
    if (end == std::string::npos)
      end = header.size();
    std::string part = header.substr(pos, end - pos);
    part.erase(0, part.find_first_not_of(' '));
    if (part.size() > name.size() && part.compare(0, name.size(), name) == 0 && part[name.size()] == '=')
      return part.substr(name.size() + 1);
    pos = end + 1;
  }
  return {};
}

// SHA-256 (FIPS 180-4)
std::string Auth::sha256_hex(const std::string& data)
{
  static const uint32_t k[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
  uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
  const auto rotr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };

  std::string msg = data;
  const uint64_t bit_len = uint64_t(data.size()) * 8;
  msg += char(0x80);
  while (msg.size() % 64 != 56)
    msg += char(0);
  for (int i = 7; i >= 0; --i)
    msg += char((bit_len >> (8 * i)) & 0xff);

  for (std::size_t off = 0; off < msg.size(); off += 64) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i)
      w[i] = uint32_t(uint8_t(msg[off + 4 * i])) << 24 | uint32_t(uint8_t(msg[off + 4 * i + 1])) << 16
           | uint32_t(uint8_t(msg[off + 4 * i + 2])) << 8 | uint32_t(uint8_t(msg[off + 4 * i + 3]));
    for (int i = 16; i < 64; ++i) {
      const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      const uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
      const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  std::string out;
  for (const uint32_t v : h)
    for (int i = 3; i >= 0; --i)
      out += char((v >> (8 * i)) & 0xff);
  return hex(out);
}

// File: "pin <hash>", then "device <id> <token hash> <created> <renewed> <last used> <name>"
void Auth::load()
{
  if (file_.empty())
    return;
  std::ifstream in(file_);
  for (std::string line; std::getline(in, line);) {
    std::istringstream is(line);
    std::string kind;
    is >> kind;
    if (kind == "pin") {
      is >> pin_hash_;
    }
    else if (kind == "device") {
      Entry e;
      is >> e.device.id >> e.token_hash >> e.device.created >> e.device.renewed >> e.device.last_used;
      if (!is)
        continue;
      std::getline(is, e.device.name);
      e.device.name.erase(0, std::min(e.device.name.find_first_not_of(' '), e.device.name.size()));
      if (!e.device.id.empty() && e.token_hash.size() == 64)
        entries_.push_back(e);
    }
  }
}

void Auth::save() const
{
  if (file_.empty())
    return;
  std::ostringstream os;
  os << "# RPi head tracker: web page PIN and signed-in devices (see Auth.h). Delete it to get PIN 1234 back.\n";
  if (!pin_hash_.empty())
    os << "pin " << pin_hash_ << "\n";
  for (const auto& e : entries_)
    os << "device " << e.device.id << " " << e.token_hash << " " << e.device.created << " " << e.device.renewed
       << " " << e.device.last_used << " " << e.device.name << "\n";
  const std::string text = os.str();

  // Write a new file next to it, then replace the old one: a power cut never leaves half a file
  const std::string tmp = file_ + ".new";
  const int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0)
    return;
  const bool written = ::write(fd, text.data(), text.size()) == ssize_t(text.size());
  ::fsync(fd);
  ::close(fd);
  if (written)
    ::rename(tmp.c_str(), file_.c_str());
  else
    ::unlink(tmp.c_str());
}

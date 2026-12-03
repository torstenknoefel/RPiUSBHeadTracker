#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

#include "Auth.h"
#include "TempDir.h"

namespace {
constexpr int64_t t0 = 1800000000;  // some time in 2027
constexpr int64_t day = 24 * 3600;
}

TEST(Auth, Sha256)
{
  EXPECT_EQ(Auth::sha256_hex(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  EXPECT_EQ(Auth::sha256_hex("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  EXPECT_EQ(Auth::sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

TEST(Auth, ValidPin)
{
  EXPECT_TRUE(Auth::valid_pin("1234"));
  EXPECT_TRUE(Auth::valid_pin("12345678"));
  EXPECT_FALSE(Auth::valid_pin("123"));
  EXPECT_FALSE(Auth::valid_pin("123456789"));
  EXPECT_FALSE(Auth::valid_pin("12a4"));
  EXPECT_FALSE(Auth::valid_pin(""));
}

TEST(Auth, CookieValue)
{
  EXPECT_EQ(Auth::cookie_value("ht_token=abc", "ht_token"), "abc");
  EXPECT_EQ(Auth::cookie_value("a=1; ht_token=abc; b=2", "ht_token"), "abc");
  EXPECT_EQ(Auth::cookie_value("xht_token=abc", "ht_token"), "");
  EXPECT_EQ(Auth::cookie_value("", "ht_token"), "");
}

TEST(Auth, DeviceName)
{
  EXPECT_EQ(Auth::device_name("Mozilla/5.0 (Linux; Android 14; Pixel 8) AppleWebKit/537.36 (KHTML, like Gecko) "
                              "Chrome/131.0.0.0 Mobile Safari/537.36"), "Chrome on Android");
  EXPECT_EQ(Auth::device_name("Mozilla/5.0 (iPhone; CPU iPhone OS 18_1 like Mac OS X) AppleWebKit/605.1.15 "
                              "(KHTML, like Gecko) Version/18.1 Mobile/15E148 Safari/604.1"), "Safari on iPhone");
  EXPECT_EQ(Auth::device_name("Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:133.0) Gecko/20100101 Firefox/133.0"),
            "Firefox on Windows");
  EXPECT_EQ(Auth::device_name("Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) "
                              "Chrome/131.0.0.0 Safari/537.36 Edg/131.0.0.0"), "Edge on Windows");
  EXPECT_EQ(Auth::device_name("curl/8.5.0"), "Browser");
}

TEST(Auth, DefaultPinUntilChanged)
{
  Auth a("");
  EXPECT_TRUE(a.pin_is_default());
  EXPECT_FALSE(a.login("0000", "x", t0).ok);
  const auto l = a.login("1234", "Chrome on Android", t0);
  ASSERT_TRUE(l.ok);
  EXPECT_FALSE(l.token.empty());
  const auto c = a.check(l.token, t0 + 10);
  EXPECT_FALSE(c.device.empty());

  // While it is 1234 the current PIN is not asked for; 1234 itself is not a new PIN
  EXPECT_EQ(a.change_pin("", "1234", c.device, t0), Auth::Change::is_default);
  EXPECT_EQ(a.change_pin("", "12", c.device, t0), Auth::Change::invalid);
  EXPECT_EQ(a.change_pin("", "4711", c.device, t0), Auth::Change::ok);
  EXPECT_FALSE(a.pin_is_default());
  EXPECT_FALSE(a.login("1234", "x", t0).ok);
  EXPECT_TRUE(a.login("4711", "x", t0).ok);

  // From now on the current PIN is needed
  EXPECT_EQ(a.change_pin("0000", "5678", c.device, t0), Auth::Change::wrong_pin);
  EXPECT_EQ(a.change_pin("4711", "5678", c.device, t0), Auth::Change::ok);
  EXPECT_TRUE(a.login("5678", "x", t0).ok);
}

TEST(Auth, ChangingThePinSignsOutTheOtherDevices)
{
  Auth a("");
  const auto phone = a.login("1234", "phone", t0);
  const auto pc = a.login("1234", "pc", t0);
  const std::string phone_id = a.check(phone.token, t0).device;
  ASSERT_EQ(a.devices().size(), 2u);
  EXPECT_EQ(a.change_pin("", "4711", phone_id, t0), Auth::Change::ok);
  EXPECT_FALSE(a.check(phone.token, t0).device.empty());
  EXPECT_TRUE(a.check(pc.token, t0).device.empty());
  EXPECT_EQ(a.devices().size(), 1u);
}

TEST(Auth, UnknownTokensAreRefused)
{
  Auth a("");
  EXPECT_TRUE(a.check("", t0).device.empty());
  EXPECT_TRUE(a.check("not-a-token", t0).device.empty());
}

TEST(Auth, TokenLastsAYearAfterItsLastRenewal)
{
  Auth a("");
  const auto l = a.login("1234", "phone", t0);
  // Within the first month: valid, no new cookie
  auto c = a.check(l.token, t0 + 10 * day);
  EXPECT_FALSE(c.device.empty());
  EXPECT_FALSE(c.renew);
  // After a month: the cookie is sent again, the year starts again
  c = a.check(l.token, t0 + 31 * day);
  EXPECT_TRUE(c.renew);
  EXPECT_FALSE(a.check(l.token, t0 + 31 * day + 360 * day).device.empty());
  // Unused for more than a year after that: gone
  EXPECT_TRUE(a.check(l.token, t0 + 31 * day + 360 * day + 400 * day).device.empty());
  EXPECT_TRUE(a.devices().empty());
}

TEST(Auth, ClockBehindDoesNotEndATokenEarly)
{
  Auth a("");
  const auto l = a.login("1234", "phone", t0);
  // The Pi started without the time from the internet: its clock is behind
  EXPECT_FALSE(a.check(l.token, t0 - 300 * day).device.empty());
}

TEST(Auth, WrongPinsMakeTheNextTryWait)
{
  Auth a("");
  for (int i = 0; i < Auth::free_tries - 1; ++i)
    EXPECT_FALSE(a.login("0000", "x", t0).ok);
  EXPECT_EQ(a.wait(t0), 0);
  const auto fifth = a.login("0000", "x", t0);
  EXPECT_FALSE(fifth.ok);
  EXPECT_EQ(fifth.wait, 30);
  // Even the right PIN is not checked while waiting
  const auto early = a.login("1234", "x", t0 + 10);
  EXPECT_FALSE(early.ok);
  EXPECT_EQ(early.wait, 20);
  // Each further wrong PIN doubles the wait
  EXPECT_EQ(a.login("0000", "x", t0 + 30).wait, 60);
  EXPECT_EQ(a.login("0000", "x", t0 + 90).wait, 120);
  // The right PIN after the wait: in, and the count starts again
  EXPECT_TRUE(a.login("1234", "x", t0 + 210).ok);
  EXPECT_EQ(a.wait(t0 + 210), 0);
}

TEST(Auth, WaitIsAtMostAnHour)
{
  Auth a("");
  int64_t t = t0;
  for (int i = 0; i < 20; ++i) {
    t += a.wait(t);
    a.login("0000", "x", t);
  }
  EXPECT_EQ(a.wait(t), Auth::longest_wait);
  // A clock that went back does not make it longer
  EXPECT_EQ(a.wait(t - 100 * day), Auth::longest_wait);
}

TEST(Auth, SignOut)
{
  Auth a("");
  const auto l = a.login("1234", "phone", t0);
  const std::string id = a.check(l.token, t0).device;
  EXPECT_TRUE(a.sign_out(id));
  EXPECT_FALSE(a.sign_out(id));
  EXPECT_TRUE(a.check(l.token, t0).device.empty());
}

TEST(Auth, KeptInTheFile)
{
  TempDir dir;
  const std::string file = dir.file("auth").string();
  std::string token;
  {
    Auth a(file);
    EXPECT_EQ(a.change_pin("", "4711", "", t0), Auth::Change::ok);
    token = a.login("4711", "Firefox on Windows", t0).token;
  }
  EXPECT_EQ(std::filesystem::status(file).permissions() & std::filesystem::perms::all,
            std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
  std::ifstream in(file);
  const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  EXPECT_EQ(text.find("4711"), std::string::npos);  // neither the PIN ...
  EXPECT_EQ(text.find(token), std::string::npos);   // ... nor the token in plain text

  Auth b(file);
  EXPECT_FALSE(b.pin_is_default());
  EXPECT_TRUE(b.login("4711", "x", t0).ok);
  EXPECT_FALSE(b.check(token, t0).device.empty());
  ASSERT_EQ(b.devices().size(), 2u);
  EXPECT_EQ(b.devices()[0].name, "Firefox on Windows");

  // No file (deleted for a forgotten PIN): 1234 again, nobody signed in
  std::filesystem::remove(file);
  Auth c(file);
  EXPECT_TRUE(c.pin_is_default());
  EXPECT_TRUE(c.check(token, t0).device.empty());
}

TEST(Auth, TooManyDevicesDropsTheLongestUnused)
{
  Auth a("");
  const auto first = a.login("1234", "first", t0);
  for (std::size_t i = 1; i < Auth::max_devices; ++i)
    a.login("1234", "d", t0 + int64_t(i));
  a.check(first.token, t0 + 1000);  // used recently: stays
  EXPECT_EQ(a.devices().size(), Auth::max_devices);
  a.login("1234", "new", t0 + 2000);
  EXPECT_EQ(a.devices().size(), Auth::max_devices);
  EXPECT_FALSE(a.check(first.token, t0 + 2000).device.empty());
}

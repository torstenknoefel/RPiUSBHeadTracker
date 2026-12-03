#include <gtest/gtest.h>

#include "Updates.h"

using updates::compare_versions;
using updates::parse_values;
using updates::status_from;

TEST(UpdatesParseValues, KeyValueLines)
{
  auto v = parse_values("mode=tracker\nstep=Downloading a=b.deb\r\nno equals sign\n=empty key\nlast=\n");
  EXPECT_EQ(v.size(), 3u);
  EXPECT_EQ(v["mode"], "tracker");
  EXPECT_EQ(v["step"], "Downloading a=b.deb");
  EXPECT_EQ(v["last"], "");
}

TEST(UpdatesCompareVersions, NumbersAsNumbers)
{
  EXPECT_EQ(compare_versions("0.1.10", "0.1.9"), 1);
  EXPECT_EQ(compare_versions("0.1.2", "0.1.3"), -1);
  EXPECT_EQ(compare_versions("0.1.2", "0.1.2"), 0);
  EXPECT_EQ(compare_versions("0.2", "0.1.9"), 1);
  EXPECT_EQ(compare_versions("1.0", "1.0.0"), 0);
}

TEST(UpdatesStatus, FromTheFiles)
{
  const auto s = status_from(true, false,
    "time=1764600000\ntracker_installed=0.1.2\ntracker_latest=0.1.3\ntracker_error=\n"
    "system_updates=12\nsystem_security=3\nsystem_error=\n",
    "", "mode=system\nresult=ok\nmessage=System updated (40 packages)\ntime=1764500000\n");
  EXPECT_TRUE(s.available);
  EXPECT_EQ(s.checked, 1764600000);
  EXPECT_TRUE(s.tracker_new());
  EXPECT_EQ(s.system_updates, 12);
  EXPECT_EQ(s.system_security, 3);
  EXPECT_EQ(s.running, "");
  EXPECT_EQ(s.last_mode, "system");
  EXPECT_EQ(s.last_result, "ok");
  EXPECT_EQ(s.last_message, "System updated (40 packages)");
}

TEST(UpdatesStatus, NothingKnownYet)
{
  const auto s = status_from(false, true, "", "", "");
  EXPECT_FALSE(s.available);
  EXPECT_TRUE(s.checking);
  EXPECT_EQ(s.checked, 0);
  EXPECT_FALSE(s.tracker_new());
  EXPECT_EQ(s.system_updates, -1);
  EXPECT_EQ(s.last_mode, "");
}

TEST(UpdatesStatus, RunningAndNoNewerTracker)
{
  const auto s = status_from(true, false,
    "tracker_installed=0.1.3\ntracker_latest=0.1.3\nsystem_updates=x\n",
    "mode=tracker\nstep=Installing the head tracker 0.1.3\n", "mode=other\n");
  EXPECT_FALSE(s.tracker_new());
  EXPECT_EQ(s.system_updates, -1);
  EXPECT_EQ(s.running, "tracker");
  EXPECT_EQ(s.step, "Installing the head tracker 0.1.3");
  EXPECT_EQ(s.last_mode, "");
}

TEST(UpdatesStatus, NotInstalledFromThePackage)
{
  const auto s = status_from(true, false, "tracker_installed=\ntracker_latest=0.1.3\n", "", "");
  EXPECT_FALSE(s.tracker_new());
}

TEST(UpdatesStatus, BothInOneGo)
{
  // "all": head tracker and system updates in one restart cycle
  auto s = status_from(true, false, "", "mode=all\nstep=Installing the system updates (this takes a while)\n", "");
  EXPECT_EQ(s.running, "all");
  EXPECT_EQ(s.step, "Installing the system updates (this takes a while)");
  s = status_from(true, false, "",  "",
    "mode=all\nresult=ok\nmessage=Head tracker 0.3.2 installed; System updated (12 packages)\ntime=1764500000\n");
  EXPECT_EQ(s.last_mode, "all");
  EXPECT_EQ(s.last_result, "ok");
  EXPECT_EQ(s.last_message, "Head tracker 0.3.2 installed; System updated (12 packages)");
}

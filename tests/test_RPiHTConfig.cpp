#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include <unistd.h>

#include "RPiHTConfig.h"
#include "TempDir.h"

namespace
{
  const char* kConfigJson = R"({
   "cam_framerate": 80.0,
   "cam_height": 480,
   "cam_verbose": false,
   "cam_width": 640,
   "device": "/dev/hidg0",
   "ip": "0.0.0.0",
   "port": 18080
})";

  class RPiHTConfigTest : public ::testing::Test
  {
  protected:
    TempDir dir;
    std::string path = dir.write("USBHT.json", kConfigJson).string();
  };
}

TEST_F(RPiHTConfigTest, LoadsAllFieldsFromFile)
{
  RPiHTConfig config(path);
  const auto& d = config.get_data();
  EXPECT_EQ(d.device_path, "/dev/hidg0");
  EXPECT_EQ(d.ip, "0.0.0.0");
  EXPECT_EQ(d.port, 18080);
  EXPECT_EQ(d.cam_width, 640u);
  EXPECT_EQ(d.cam_height, 480u);
  EXPECT_FLOAT_EQ(d.cam_framerate, 80.0f);
  EXPECT_FALSE(d.cam_verbose);
}

TEST_F(RPiHTConfigTest, FreshlyLoadedConfigIsSavedAndActive)
{
  RPiHTConfig config(path);
  EXPECT_TRUE(config.get_data().is_saved);
  EXPECT_TRUE(config.get_data().is_active);
}

TEST_F(RPiHTConfigTest, IpIsOptional)
{
  auto p = dir.write("no_ip.json", R"({ "device": "/dev/hidg0", "port": 1, "cam_width": 1,
    "cam_height": 1, "cam_framerate": 1.0, "cam_verbose": true })").string();
  RPiHTConfig config(p);
  EXPECT_EQ(config.get_ip(), "");
  EXPECT_TRUE(config.get_data().cam_verbose);
}

TEST_F(RPiHTConfigTest, GettersReturnLoadedValues)
{
  RPiHTConfig config(path);
  EXPECT_EQ(config.get_device_path(), "/dev/hidg0");
  EXPECT_EQ(config.get_ip(), "0.0.0.0");
}

TEST_F(RPiHTConfigTest, EqualityIgnoresSavedAndActiveFlags)
{
  RPiHTConfig config(path);
  RPiHTConfigData copy = config.get_data();
  copy.is_saved = !copy.is_saved;
  copy.is_active = !copy.is_active;
  EXPECT_TRUE(copy == config.get_data());

  copy.port = 1;
  EXPECT_FALSE(copy == config.get_data());
}

TEST_F(RPiHTConfigTest, SetDataWithSameValuesKeepsFlags)
{
  RPiHTConfig config(path);
  RPiHTConfigData same = config.get_data();
  config.set_data(same);
  EXPECT_TRUE(config.get_data().is_saved);
  EXPECT_TRUE(config.get_data().is_active);
}

TEST_F(RPiHTConfigTest, SetDataWithChangedValuesUpdatesAndClearsFlags)
{
  RPiHTConfig config(path);
  RPiHTConfigData changed = config.get_data();
  changed.cam_framerate = 60.0f;
  changed.cam_verbose = true;
  config.set_data(changed);

  EXPECT_FLOAT_EQ(config.get_data().cam_framerate, 60.0f);
  EXPECT_TRUE(config.get_data().cam_verbose);
  EXPECT_FALSE(config.get_data().is_saved);
  EXPECT_FALSE(config.get_data().is_active);
}

TEST_F(RPiHTConfigTest, SettersUpdateAndClearFlags)
{
  RPiHTConfig config(path);
  config.set_device_path("/dev/hidg1");
  EXPECT_EQ(config.get_device_path(), "/dev/hidg1");
  EXPECT_FALSE(config.get_data().is_saved);
  EXPECT_FALSE(config.get_data().is_active);

  RPiHTConfig config2(path);
  config2.set_ip("127.0.0.1");
  EXPECT_EQ(config2.get_ip(), "127.0.0.1");
  EXPECT_FALSE(config2.get_data().is_saved);
  EXPECT_FALSE(config2.get_data().is_active);
}

TEST_F(RPiHTConfigTest, SetActive)
{
  RPiHTConfig config(path);
  config.set_active(false);
  EXPECT_FALSE(config.get_data().is_active);
  config.set_active(true);
  EXPECT_TRUE(config.get_data().is_active);
}

TEST_F(RPiHTConfigTest, SaveWritesValuesThatLoadBack)
{
  {
    RPiHTConfig config(path);
    RPiHTConfigData changed = config.get_data();
    changed.port = 8080;
    changed.cam_width = 320;
    changed.cam_height = 240;
    changed.cam_framerate = 30.0f;
    changed.cam_verbose = true;
    changed.ip = "127.0.0.1";
    config.set_data(changed);
    config.save();
    EXPECT_TRUE(config.get_data().is_saved);
  }

  RPiHTConfig reloaded(path);
  const auto& d = reloaded.get_data();
  EXPECT_EQ(d.port, 8080);
  EXPECT_EQ(d.cam_width, 320u);
  EXPECT_EQ(d.cam_height, 240u);
  EXPECT_FLOAT_EQ(d.cam_framerate, 30.0f);
  EXPECT_TRUE(d.cam_verbose);
  EXPECT_EQ(d.ip, "127.0.0.1");
  EXPECT_EQ(d.device_path, "/dev/hidg0");
}

TEST_F(RPiHTConfigTest, SavedFileRecordsSavedTrue)
{
  RPiHTConfig config(path);
  RPiHTConfigData changed = config.get_data();
  changed.port = 8080;
  config.set_data(changed);
  config.save();

  const std::string text = read_file(path);
  EXPECT_NE(text.find("\"saved\": true"), std::string::npos) << text;
}

TEST_F(RPiHTConfigTest, SaveToReadOnlyFileClearsSavedFlag)
{
  if (::geteuid() == 0)
    GTEST_SKIP() << "root can write read-only files";

  RPiHTConfig config(path);
  RPiHTConfigData changed = config.get_data();
  changed.port = 8080;
  config.set_data(changed);

  std::filesystem::permissions(path, std::filesystem::perms::owner_read,
    std::filesystem::perm_options::replace);
  config.save();
  std::filesystem::permissions(path, std::filesystem::perms::owner_all,
    std::filesystem::perm_options::replace);

  EXPECT_FALSE(config.get_data().is_saved);
  EXPECT_NE(read_file(path).find("18080"), std::string::npos) << "file must be unchanged";
}

// A missing or broken config file is reported on stderr, not thrown.
TEST_F(RPiHTConfigTest, MissingFileDoesNotThrow)
{
  std::string missing = dir.file("does_not_exist.json").string();
  EXPECT_NO_THROW({ RPiHTConfig config(missing); });
}

// ... and the program starts with the values of config/default.json
TEST_F(RPiHTConfigTest, MissingFileGivesTheDefaults)
{
  std::string missing = dir.file("does_not_exist.json").string();
  RPiHTConfig config(missing);
  const auto& d = config.get_data();
  EXPECT_EQ(d.device_path, "/dev/hidg0");
  EXPECT_EQ(d.ip, "");
  EXPECT_EQ(d.port, 18080);
  EXPECT_EQ(d.cam_width, 640u);
  EXPECT_EQ(d.cam_height, 480u);
  EXPECT_FLOAT_EQ(d.cam_framerate, 30.0f);
  EXPECT_FALSE(d.cam_verbose);
  EXPECT_EQ(d.track_model, "yunet");
}

TEST_F(RPiHTConfigTest, MalformedFileDoesNotThrow)
{
  auto bad = dir.write("bad.json", "{ this is not json").string();
  EXPECT_NO_THROW({ RPiHTConfig config(bad); });
}

// Head tracking settings: optional in the file, with defaults

TEST_F(RPiHTConfigTest, TrackingSettingsDefaultWhenMissing)
{
  RPiHTConfig config(path);  // kConfigJson has no track_* keys
  const auto& d = config.get_data();
  EXPECT_DOUBLE_EQ(d.track_range_x, 20.0);
  EXPECT_DOUBLE_EQ(d.track_range_y, 10.0);
  EXPECT_DOUBLE_EQ(d.track_deadzone, 1.5);
  EXPECT_DOUBLE_EQ(d.track_curve, 1.0);
  EXPECT_DOUBLE_EQ(d.track_smoothing, 1.0);
  EXPECT_DOUBLE_EQ(d.track_speed, 0.05);
  EXPECT_FALSE(d.track_invert_x);
  EXPECT_FALSE(d.track_invert_y);
  EXPECT_EQ(d.track_detect_width, 256);
  EXPECT_EQ(d.track_model, "yunet");
  EXPECT_EQ(d.track_threads, 3);
  EXPECT_TRUE(d.track_face_crop);
}

TEST_F(RPiHTConfigTest, FaceCropLoadsSavesAndCountsAsTracking)
{
  RPiHTConfig config(path);
  RPiHTConfigData t = config.get_data();
  t.track_face_crop = false;
  EXPECT_FALSE(config.get_data().same_tracking(t));
  EXPECT_TRUE(config.get_data().same_system(t));  // no restart needed
  config.set_tracking(t);
  EXPECT_TRUE(config.get_data().is_active);
  config.save();
  RPiHTConfig again(path);
  EXPECT_FALSE(again.get_data().track_face_crop);
  RPiHTConfigData copy;
  copy.copy_tracking(again.get_data());
  EXPECT_FALSE(copy.track_face_crop);
}

TEST_F(RPiHTConfigTest, NeuralNetCoresLoadSaveAndCountAsTracking)
{
  RPiHTConfig config(path);
  RPiHTConfigData t = config.get_data();
  t.track_threads = 4;
  EXPECT_FALSE(config.get_data().same_tracking(t));
  config.set_tracking(t);
  EXPECT_TRUE(config.get_data().is_active);   // used right away, no restart
  EXPECT_FALSE(config.get_data().is_saved);
  config.save();
  RPiHTConfig again(path);
  EXPECT_EQ(again.get_data().track_threads, 4);
}

TEST_F(RPiHTConfigTest, TrackingSettingsLoadFromFile)
{
  auto p = dir.write("tracking.json", R"({ "device": "/dev/hidg0", "port": 1, "cam_width": 1,
    "cam_height": 1, "cam_framerate": 1.0, "cam_verbose": false,
    "track_range_x": 15, "track_range_y": 12.5, "track_deadzone": 2.0, "track_curve": 1.5,
    "track_smoothing": 0.5, "track_speed": 0.1, "track_invert_x": true, "track_invert_y": false,
    "track_detect_width": 320, "track_model": "neuralnet" })").string();
  RPiHTConfig config(p);
  const auto& d = config.get_data();
  EXPECT_EQ(d.track_detect_width, 320);
  EXPECT_EQ(d.track_model, "neuralnet");
  EXPECT_DOUBLE_EQ(d.track_range_x, 15.0);  // whole number in the file
  EXPECT_DOUBLE_EQ(d.track_range_y, 12.5);
  EXPECT_DOUBLE_EQ(d.track_deadzone, 2.0);
  EXPECT_DOUBLE_EQ(d.track_curve, 1.5);
  EXPECT_DOUBLE_EQ(d.track_smoothing, 0.5);
  EXPECT_DOUBLE_EQ(d.track_speed, 0.1);
  EXPECT_TRUE(d.track_invert_x);
  EXPECT_FALSE(d.track_invert_y);
}

TEST_F(RPiHTConfigTest, ChangedTrackingSettingCountsAsChange)
{
  RPiHTConfig config(path);
  RPiHTConfigData changed = config.get_data();
  changed.track_range_x = 30.0;
  EXPECT_FALSE(changed == config.get_data());
  config.set_data(changed);
  EXPECT_DOUBLE_EQ(config.get_data().track_range_x, 30.0);
  EXPECT_FALSE(config.get_data().is_saved);

  RPiHTConfigData inverted = config.get_data();
  inverted.track_invert_y = true;
  EXPECT_FALSE(inverted == config.get_data());

  RPiHTConfigData resized = config.get_data();
  resized.track_detect_width = 160;
  EXPECT_FALSE(resized == config.get_data());

  RPiHTConfigData other_model = config.get_data();
  other_model.track_model = "neuralnet";
  EXPECT_FALSE(other_model == config.get_data());
  EXPECT_FALSE(other_model.same_tracking(config.get_data()));
  EXPECT_TRUE(other_model.same_system(config.get_data()));
}

TEST_F(RPiHTConfigTest, SaveWritesTrackingSettingsThatLoadBack)
{
  {
    RPiHTConfig config(path);
    RPiHTConfigData changed = config.get_data();
    changed.track_range_x = 25.0;
    changed.track_range_y = 18.0;
    changed.track_deadzone = 0.5;
    changed.track_curve = 2.0;
    changed.track_smoothing = 0.8;
    changed.track_speed = 0.2;
    changed.track_invert_x = false;
    changed.track_invert_y = true;
    changed.track_detect_width = 192;
    changed.track_model = "neuralnet";
    config.set_data(changed);
    config.save();
  }

  RPiHTConfig reloaded(path);
  const auto& d = reloaded.get_data();
  EXPECT_DOUBLE_EQ(d.track_range_x, 25.0);
  EXPECT_DOUBLE_EQ(d.track_range_y, 18.0);
  EXPECT_DOUBLE_EQ(d.track_deadzone, 0.5);
  EXPECT_DOUBLE_EQ(d.track_curve, 2.0);
  EXPECT_DOUBLE_EQ(d.track_smoothing, 0.8);
  EXPECT_DOUBLE_EQ(d.track_speed, 0.2);
  EXPECT_FALSE(d.track_invert_x);
  EXPECT_TRUE(d.track_invert_y);
  EXPECT_EQ(d.track_detect_width, 192);
  EXPECT_EQ(d.track_model, "neuralnet");
  EXPECT_EQ(d.port, 18080);  // other values unchanged
}

// Head tracking values change while the program runs; the rest needs a restart

TEST_F(RPiHTConfigTest, SameSystemAndSameTrackingSplitTheValues)
{
  RPiHTConfig config(path);
  RPiHTConfigData a = config.get_data(), b = a;
  b.track_range_x = 33;
  EXPECT_TRUE(a.same_system(b));
  EXPECT_FALSE(a.same_tracking(b));
  b = a;
  b.cam_framerate = 30;
  EXPECT_FALSE(a.same_system(b));
  EXPECT_TRUE(a.same_tracking(b));
  b = a;
  b.port = 1;
  EXPECT_FALSE(a.same_system(b));
}

TEST_F(RPiHTConfigTest, CopyTrackingTakesOnlyTrackingValues)
{
  RPiHTConfig config(path);
  RPiHTConfigData a = config.get_data(), b = a;
  b.track_range_y = 7;
  b.track_invert_x = true;
  b.track_detect_width = 160;
  b.track_model = "neuralnet";
  b.port = 1;
  a.copy_tracking(b);
  EXPECT_TRUE(a.same_tracking(b));
  EXPECT_EQ(a.port, 18080);
}

TEST_F(RPiHTConfigTest, SetTrackingKeepsActiveAndClearsSaved)
{
  RPiHTConfig config(path);
  RPiHTConfigData t = config.get_data();
  t.track_deadzone = 3;
  t.port = 1;  // ignored: not a head tracking value
  config.set_tracking(t);
  EXPECT_DOUBLE_EQ(config.get_data().track_deadzone, 3);
  EXPECT_EQ(config.get_data().port, 18080);
  EXPECT_FALSE(config.get_data().is_saved);
  EXPECT_TRUE(config.get_data().is_active);
}

TEST_F(RPiHTConfigTest, SetTrackingWithSameValuesKeepsSaved)
{
  RPiHTConfig config(path);
  config.set_tracking(config.get_data());
  EXPECT_TRUE(config.get_data().is_saved);
}

TEST_F(RPiHTConfigTest, ReadSavedLeavesTheCurrentValues)
{
  RPiHTConfig config(path);
  RPiHTConfigData t = config.get_data();
  t.track_range_x = 40;
  config.set_tracking(t);

  RPiHTConfigData saved;
  ASSERT_TRUE(config.read_saved(saved));
  EXPECT_DOUBLE_EQ(saved.track_range_x, 20.0);              // file: default
  EXPECT_DOUBLE_EQ(config.get_data().track_range_x, 40.0);  // current: unchanged
}

TEST_F(RPiHTConfigTest, ReloadGoesBackToTheSavedValues)
{
  RPiHTConfig config(path);
  RPiHTConfigData t = config.get_data();
  t.track_range_x = 40;
  config.set_tracking(t);
  ASSERT_TRUE(config.reload());
  EXPECT_DOUBLE_EQ(config.get_data().track_range_x, 20.0);
  EXPECT_TRUE(config.get_data().is_saved);
}

TEST_F(RPiHTConfigTest, ReloadOfAMissingFileKeepsTheValues)
{
  RPiHTConfig config(path);
  RPiHTConfigData t = config.get_data();
  t.track_range_x = 40;
  config.set_tracking(t);
  std::filesystem::remove(path);
  EXPECT_FALSE(config.reload());
  EXPECT_DOUBLE_EQ(config.get_data().track_range_x, 40.0);
}

TEST_F(RPiHTConfigTest, FilePathIsThePathItWasStartedWith)
{
  RPiHTConfig config(path);
  EXPECT_EQ(config.file_path(), path);
}

// Safe saving: temporary file in the same folder, flushed, renamed over the old file

TEST(WriteFileSafely, WritesTheTextAndLeavesNoTemporaryFile)
{
  TempDir dir;
  const auto p = dir.write("USBHT.json", "old");
  ASSERT_TRUE(write_file_safely(p, "new text"));
  EXPECT_EQ(read_file(p), "new text");
  int files = 0;
  for (const auto& e : std::filesystem::directory_iterator(p.parent_path())) {
    (void)e;
    ++files;
  }
  EXPECT_EQ(files, 1);
}

TEST(WriteFileSafely, MakesAMissingFile)
{
  TempDir dir;
  ASSERT_TRUE(write_file_safely(dir.file("new.json"), "{}"));
  EXPECT_EQ(read_file(dir.file("new.json")), "{}");
}

TEST(WriteFileSafely, KeepsThePermissions)
{
  TempDir dir;
  const auto p = dir.write("USBHT.json", "old");
  std::filesystem::permissions(p, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
    std::filesystem::perm_options::replace);
  ASSERT_TRUE(write_file_safely(p, "new"));
  EXPECT_EQ(std::filesystem::status(p).permissions(),
            std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
}

TEST(WriteFileSafely, OverwritesInPlaceWhenTheFolderTakesNoFiles)
{
  if (::geteuid() == 0)
    GTEST_SKIP() << "root can write into read-only folders";
  TempDir dir;
  const auto p = dir.write("USBHT.json", "old");
  const auto folder = p.parent_path();
  std::filesystem::permissions(folder, std::filesystem::perms::owner_read | std::filesystem::perms::owner_exec,
    std::filesystem::perm_options::replace);
  const bool ok = write_file_safely(p, "new");
  std::filesystem::permissions(folder, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
  EXPECT_TRUE(ok);
  EXPECT_EQ(read_file(p), "new");
}

TEST(WriteFileSafely, LeavesAReadOnlyFileAlone)
{
  if (::geteuid() == 0)
    GTEST_SKIP() << "root can write read-only files";
  TempDir dir;
  const auto p = dir.write("USBHT.json", "old");
  std::filesystem::permissions(p, std::filesystem::perms::owner_read, std::filesystem::perm_options::replace);
  EXPECT_FALSE(write_file_safely(p, "new"));
  std::filesystem::permissions(p, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
  EXPECT_EQ(read_file(p), "old");
}

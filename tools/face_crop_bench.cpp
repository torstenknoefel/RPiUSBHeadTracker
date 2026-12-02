// Prototype benchmark: YuNet on the whole camera frame (as the tracker does
// today) against YuNet on a crop around the face of the previous frame.
// Runs every mode over the same recorded frames and prints, per mode, the time
// per frame and how much yaw and pitch scatter (raw, before the tracker's
// filter). With a still face, all scatter is the detector's own noise.
//
//   face_crop_bench <yunet model .onnx> <frame.jpg>...
//
// Build on the Pi (from the source folder):
//   g++ -O2 -std=c++17 -I. tools/face_crop_bench.cpp HeadPose.cpp \
//       $(pkg-config --cflags --libs opencv4) -o face_crop_bench

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect.hpp>

#include "HeadPose.h"

struct Mode
{
  const char* name;
  cv::Size input;   // YuNet's input size
  double crop = 0;  // 0: whole frame; otherwise the crop's width in face widths
};

// Region around the face of the last frame: 'scale' face widths wide, with the
// input's aspect, centred on the face, moved (not shrunk) to lie in the frame
static cv::Rect search_region(const cv::Rect2f& face, cv::Size frame, cv::Size input, double scale)
{
  int w = int(std::lround(face.width * scale));
  int h = int(std::lround(double(w) * input.height / input.width));
  if (w >= frame.width || h >= frame.height)
    return { 0, 0, frame.width, frame.height };
  const double cx = face.x + face.width / 2.0, cy = face.y + face.height / 2.0;
  int x = std::clamp(int(std::lround(cx - w / 2.0)), 0, frame.width - w);
  int y = std::clamp(int(std::lround(cy - h / 2.0)), 0, frame.height - h);
  return { x, y, w, h };
}

struct Result { bool ok = false; cv::Rect2f box; HeadPose pose; };

// YuNet on 'region' of 'frame', scaled to the detector's input; best plausible face
static Result detect(cv::FaceDetectorYN& yn, const cv::Mat& frame, cv::Rect region, cv::Size input)
{
  cv::Mat small, faces;
  cv::resize(frame(region), small, input, 0, 0, cv::INTER_AREA);
  yn.detect(small, faces);
  const double sx = double(region.width) / input.width, sy = double(region.height) / input.height;
  int best = -1;
  for (int r = 0; r < faces.rows; ++r) {
    const cv::Rect2f b(float(region.x + faces.at<float>(r, 0) * sx), float(region.y + faces.at<float>(r, 1) * sy),
                       float(faces.at<float>(r, 2) * sx), float(faces.at<float>(r, 3) * sy));
    if (!plausible_face_box(b, frame.size()))
      continue;
    if (best < 0 || faces.at<float>(r, 14) > faces.at<float>(best, 14))
      best = r;
  }
  Result res;
  if (best < 0)
    return res;
  FacePoints pts;
  for (int k = 0; k < 5; ++k)
    pts[k] = { float(region.x + faces.at<float>(best, 4 + 2 * k) * sx), float(region.y + faces.at<float>(best, 5 + 2 * k) * sy) };
  res.box = { float(region.x + faces.at<float>(best, 0) * sx), float(region.y + faces.at<float>(best, 1) * sy),
              float(faces.at<float>(best, 2) * sx), float(faces.at<float>(best, 3) * sy) };
  res.pose = solve_head_pose(pts, frame.size());
  res.ok = res.pose.ok;
  return res;
}

static double sd(const std::vector<double>& v)
{
  double m = 0, q = 0;
  for (double x : v) m += x;
  m /= v.size();
  for (double x : v) q += (x - m) * (x - m);
  return std::sqrt(q / v.size());
}

int main(int argc, char** argv)
{
  if (argc < 3) {
    std::fprintf(stderr, "Usage: %s <yunet.onnx> <frame.jpg>...\n", argv[0]);
    return 2;
  }
  std::vector<cv::Mat> frames;
  for (int i = 2; i < argc; ++i) {
    cv::Mat f = cv::imread(argv[i]);
    if (!f.empty())
      frames.push_back(f);
  }
  std::printf("%zu frames of %dx%d\n", frames.size(), frames[0].cols, frames[0].rows);

  const Mode modes[] = {
    { "whole 256x192 (today)", { 256, 192 } },
    { "whole 224x168", { 224, 168 } },
    { "whole 192x144", { 192, 144 } },
    { "whole 160x120", { 160, 120 } },
    { "crop 2.5x  -> 192x144", { 192, 144 }, 2.5 },
    { "crop 2.5x  -> 160x120", { 160, 120 }, 2.5 },
    { "crop 2.0x  -> 160x120", { 160, 120 }, 2.0 },
    { "crop 2.0x  -> 128x96", { 128, 96 }, 2.0 },
    { "crop 1.6x  -> 128x96", { 128, 96 }, 1.6 },
  };

  for (const Mode& m : modes) {
    // as the tracker: score 0.6, NMS 0.3, top 5
    auto yn = cv::FaceDetectorYN::create(argv[1], "", m.input, 0.6f, 0.3f, 5);
    std::vector<double> yaw, pitch, ms;
    int lost = 0, whole = 0;
    for (int pass = 0; pass < 2; ++pass) {  // first pass: warm-up, not counted
      std::optional<cv::Rect2f> last;
      yaw.clear(); pitch.clear(); ms.clear(); lost = whole = 0;
      for (const cv::Mat& f : frames) {
        const auto t0 = std::chrono::steady_clock::now();
        Result r;
        if (m.crop > 0 && last) {
          r = detect(*yn, f, search_region(*last, f.size(), m.input, m.crop), m.input);
          if (!r.ok) {  // lost in the crop: search the whole frame (input size changes for that)
            ++whole;
            yn->setInputSize(m.input);
            r = detect(*yn, f, { 0, 0, f.cols, f.rows }, m.input);
          }
        } else {
          if (m.crop > 0) ++whole;
          r = detect(*yn, f, { 0, 0, f.cols, f.rows }, m.input);
        }
        ms.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        if (!r.ok) { ++lost; last.reset(); continue; }
        last = r.box;
        yaw.push_back(r.pose.yaw);
        pitch.push_back(r.pose.pitch);
      }
    }
    double mean_ms = 0;
    for (double x : ms) mean_ms += x;
    mean_ms /= ms.size();
    if (yaw.size() < 2) {
      std::printf("%-24s %5.1f ms  face in %zu frames only\n", m.name, mean_ms, yaw.size());
      continue;
    }
    const auto [ymin, ymax] = std::minmax_element(yaw.begin(), yaw.end());
    const auto [pmin, pmax] = std::minmax_element(pitch.begin(), pitch.end());
    std::printf("%-24s %5.1f ms | yaw sd %5.2f range %5.2f | pitch sd %5.2f range %5.2f | lost %d, whole-frame searches %d\n",
                m.name, mean_ms, sd(yaw), *ymax - *ymin, sd(pitch), *pmax - *pmin, lost, whole);
    // per frame, for comparing the modes frame by frame (stderr: "csv,<mode>,<i>,<yaw>,<pitch>")
    if (lost == 0)
      for (size_t i = 0; i < yaw.size(); ++i)
        std::fprintf(stderr, "csv,%s,%zu,%.3f,%.3f\n", m.name, i, yaw[i], pitch[i]);
  }
  return 0;
}

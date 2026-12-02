#include "HeadTracker.h"
#include "YuNetModel.h"

#include <algorithm>
#include <iostream>

#include <opencv2/imgproc.hpp>

using clock_type = std::chrono::steady_clock;

static double ms_since(clock_type::time_point t)
{
  return std::chrono::duration<double, std::milli>(clock_type::now() - t).count();
}

static const char* model_name(FaceModel m)
{
  return m == FaceModel::NeuralNet ? "NeuralNet" : "YuNet";
}

HeadTracker::HeadTracker(RPiHTCam& cam, const std::string& model_dir, TrackerSettings settings)
  : cam_(cam), model_dir_(model_dir), settings_(settings)
{
  const std::string model_path = model_dir + "/" + yunet_model_file;
  try {
    detector_ = cv::FaceDetectorYN::create(model_path, "", settings_.detect_size, settings_.min_score, 0.3f, 5);
    crop_detector_ = cv::FaceDetectorYN::create(model_path, "", settings_.crop_size, settings_.min_score, 0.3f, 5);
  }
  catch (const cv::Exception& e) {
    std::cerr << "Head tracker: cannot load face model " << model_path << ": " << e.msg << std::endl;
    detector_ = nullptr;
    return;
  }
  yaw_filter_.set_parameters(settings_.filter_min_cutoff, settings_.filter_beta);
  pitch_filter_.set_parameters(settings_.filter_min_cutoff, settings_.filter_beta);
  running_ = true;
  worker_ = std::thread(&HeadTracker::loop, this);
}

HeadTracker::~HeadTracker()
{
  running_ = false;
  if (worker_.joinable())
    worker_.join();
}

void HeadTracker::recentre()
{
  recentre_ = true;
}

void HeadTracker::update_settings(const TrackerSettings& settings)
{
  {
    std::lock_guard<std::mutex> lock(settings_mtx_);
    new_settings_ = settings;
  }
  settings_changed_ = true;
}

TrackerState HeadTracker::state() const
{
  std::lock_guard<std::mutex> lock(mtx_);
  return state_;
}

bool HeadTracker::wait_next(TrackerState& out, uint64_t& last_seq, std::chrono::milliseconds timeout) const
{
  std::unique_lock<std::mutex> lock(mtx_);
  if (!updated_.wait_for(lock, timeout, [&] { return state_.seq > last_seq; }))
    return false;
  out = state_;
  last_seq = state_.seq;
  return true;
}

void HeadTracker::loop()
{
  cv::Mat frame;
  uint64_t frame_seq = 0;
  clock_type::time_point captured;
  while (running_) {
    if (cam_.wait_next(frame, frame_seq, std::chrono::milliseconds(200), &captured))
      process(frame, captured);
  }
}

void HeadTracker::process(const cv::Mat& frame, clock_type::time_point captured)
{
  const auto started = clock_type::now();
  const double t = std::chrono::duration<double>(captured - start_).count();

  // New settings from the web page: take them over between two frames
  if (settings_changed_.exchange(false)) {
    std::lock_guard<std::mutex> lock(settings_mtx_);
    if (new_settings_.detect_size != settings_.detect_size)
      detector_->setInputSize(new_settings_.detect_size);
    if (new_settings_.crop_size != settings_.crop_size)
      crop_detector_->setInputSize(new_settings_.crop_size);
    // Crop on or off: its angles differ slightly from the whole frame's, so set the centre afresh
    if (new_settings_.face_crop != settings_.face_crop) {
      recentre_ = true;
      last_box_.reset();
    }
    if (new_settings_.min_score != settings_.min_score) {
      detector_->setScoreThreshold(new_settings_.min_score);
      crop_detector_->setScoreThreshold(new_settings_.min_score);
    }
    // Other number of cores for NeuralNet: load it again with them (when next used)
    if (new_settings_.neural_threads != settings_.neural_threads && neural_) {
      neural_.reset();
      neural_failed_ = false;
    }
    settings_ = new_settings_;
    yaw_filter_.set_parameters(settings_.filter_min_cutoff, settings_.filter_beta);
    pitch_filter_.set_parameters(settings_.filter_min_cutoff, settings_.filter_beta);
  }

  // Other face model: its angles have a different centre, so set the centre afresh
  const FaceModel model = usable_model();
  if (model != used_) {
    used_ = model;
    recentre_ = true;
    if (neural_)
      neural_->reset();
    last_box_.reset();
    std::cout << "Head tracker: face model " << model_name(model) << std::endl;
  }

  // 1.+2. Find the face and work out the head angles (full-frame pixels)
  HeadPose pose;
  FacePoints pts{};
  bool has_points = false;
  cv::Rect2f box;
  cv::Rect search;
  if (model == FaceModel::NeuralNet)
    pose = detect_neural(frame, box);
  else
    pose = detect_yunet(frame, box, pts, has_points, search);

  ++fps_count_;
  const std::chrono::duration<double> fps_elapsed = started - fps_start_;
  if (fps_elapsed.count() >= 1.0) {
    fps_ = fps_count_ / fps_elapsed.count();
    fps_count_ = 0;
    fps_start_ = started;
  }

  // 3. Centre, filter, joystick values
  bool centred = false;
  double yaw = 0, pitch = 0;
  int8_t x = 0, y = 0;

  if (pose.ok) {
    // Face back after the stick had returned to the centre: start the filters afresh
    const double lost = std::chrono::duration<double>(captured - last_face_).count();
    if (lost > settings_.lost_hold + settings_.lost_fade) {
      yaw_filter_.reset();
      pitch_filter_.reset();
    }
    last_face_ = captured;
    if (recentre_.exchange(false)) {
      sum_yaw_ = sum_pitch_ = 0;
      centre_count_ = 0;
    }
    if (centre_count_ < settings_.centre_frames) {
      // Collecting the centre position: average of the first frames
      sum_yaw_ += pose.yaw;
      sum_pitch_ += pose.pitch;
      if (++centre_count_ == settings_.centre_frames) {
        centre_yaw_ = sum_yaw_ / centre_count_;
        centre_pitch_ = sum_pitch_ / centre_count_;
        yaw_filter_.reset();
        pitch_filter_.reset();
        std::cout << "Head tracker: centre set (yaw " << centre_yaw_ << ", pitch " << centre_pitch_ << ")" << std::endl;
      }
    }
    else {
      centred = true;
      yaw = yaw_filter_.filter(pose.yaw - centre_yaw_, t);
      pitch = pitch_filter_.filter(pose.pitch - centre_pitch_, t);
      x = map_axis(yaw, settings_.x);
      y = map_axis(-pitch, settings_.y); // HID: negative Y is up, looking up gives positive pitch
      last_x_ = x;
      last_y_ = y;
    }
  }
  else if (centre_count_ >= settings_.centre_frames) {
    // Face lost: hold the last values, then return to the centre
    centred = true;
    const double lost = std::chrono::duration<double>(captured - last_face_).count();
    const double f = lost_face_factor(lost, settings_.lost_hold, settings_.lost_fade);
    x = static_cast<int8_t>(last_x_ * f);
    y = static_cast<int8_t>(last_y_ * f);
    yaw = yaw_filter_.value();
    pitch = pitch_filter_.value();
  }

  {
    std::lock_guard<std::mutex> lock(mtx_);
    ++state_.seq;
    state_.face = pose.ok;
    state_.centred = centred;
    state_.yaw = yaw;
    state_.pitch = pitch;
    state_.x = x;
    state_.y = y;
    state_.processing_ms = ms_since(started);
    state_.latency_ms = ms_since(captured);
    state_.fps = fps_;
    state_.model = model_name(model);
    state_.frame_size = frame.size();
    state_.box = box;
    state_.has_points = has_points;
    state_.points = pts;
    state_.search = search;
  }
  updated_.notify_all();
}

FaceModel HeadTracker::usable_model()
{
  if (settings_.model != FaceModel::NeuralNet || neural_failed_)
    return FaceModel::YuNet;
  if (!neural_) {
    // Loading takes a moment; the frames meanwhile wait in the camera thread
    const int cores = int(std::max(1u, std::thread::hardware_concurrency()));
    const int threads = std::min(settings_.neural_threads, cores);
    neural_ = std::make_unique<NeuralPose>(model_dir_, threads);
    std::cout << "Head tracker: NeuralNet uses " << threads << " of " << cores << " processor cores" << std::endl;
    if (!neural_->ok()) {
      neural_failed_ = true;
      neural_.reset();
      std::cerr << "Head tracker: NeuralNet not available, using YuNet" << std::endl;
      return FaceModel::YuNet;
    }
  }
  return FaceModel::NeuralNet;
}

HeadPose HeadTracker::detect_neural(const cv::Mat& frame, cv::Rect2f& box)
{
  HeadPose pose;
  const NeuralFace face = neural_->process(frame);
  if (face.ok) {
    pose.ok = true;
    pose.yaw = face.yaw;
    pose.pitch = face.pitch;
    box = face.box;
  }
  return pose;
}

HeadPose HeadTracker::detect_yunet(const cv::Mat& frame, cv::Rect2f& box, FacePoints& pts, bool& has_points,
                                   cv::Rect& search)
{
  // Where the face was in the last frame: search a crop around it (see
  // face_search_region). Empty region: no face yet, crop off, or the face is
  // too big for a crop to save anything.
  bool found = false;
  if (settings_.face_crop && last_box_) {
    search = face_search_region(*last_box_, frame.size(), settings_.crop_size);
    if (!search.empty())
      found = find_face(*crop_detector_, frame, search, settings_.crop_size, box, pts);
  }
  // Otherwise, or not found in the crop: the whole frame, as small copy
  if (!found) {
    search = {};
    found = find_face(*detector_, frame, { 0, 0, frame.cols, frame.rows }, settings_.detect_size, box, pts);
  }
  if (!found) {
    last_box_.reset();
    return {};
  }
  last_box_ = box;
  has_points = true;
  return solve_head_pose(pts, frame.size());
}

bool HeadTracker::find_face(cv::FaceDetectorYN& detector, const cv::Mat& frame, cv::Rect region,
                            cv::Size input, cv::Rect2f& box, FacePoints& pts)
{
  cv::Mat small, faces;
  cv::resize(frame(region), small, input, 0, 0, cv::INTER_AREA);
  detector.detect(small, faces);

  // Best face, leaving out boxes no real face has (see plausible_face_box);
  // all in full-frame pixels
  const double sx = double(region.width) / small.cols, sy = double(region.height) / small.rows;
  const auto x = [&](float v) { return float(region.x + v * sx); };
  const auto y = [&](float v) { return float(region.y + v * sy); };
  int best = -1;
  for (int r = 0; r < faces.rows; ++r) {
    const cv::Rect2f b(x(faces.at<float>(r, 0)), y(faces.at<float>(r, 1)),
                       float(faces.at<float>(r, 2) * sx), float(faces.at<float>(r, 3) * sy));
    if (!plausible_face_box(b, frame.size()))
      continue;
    if (best < 0 || faces.at<float>(r, 14) > faces.at<float>(best, 14))
      best = r;
  }
  if (best < 0)
    return false;

  for (int k = 0; k < 5; ++k)
    pts[k] = { x(faces.at<float>(best, 4 + 2 * k)), y(faces.at<float>(best, 5 + 2 * k)) };
  box = { x(faces.at<float>(best, 0)), y(faces.at<float>(best, 1)),
          float(faces.at<float>(best, 2) * sx), float(faces.at<float>(best, 3) * sy) };
  return true;
}

#pragma once
#include <array>

#include <opencv2/core.hpp>

// Head angles from the five face points YuNet returns.
//
// Conventions (degrees, seen from the person in front of the camera):
//   yaw   > 0: the person turns the head to their right
//   pitch > 0: the person looks up
// The camera image is not mirrored, so the person's right is on the image's left.

struct HeadPose
{
  bool ok = false;
  double yaw = 0;
  double pitch = 0;
};

// YuNet landmark order: right eye, left eye, nose tip, right mouth corner, left mouth corner
using FacePoints = std::array<cv::Point2d, 5>;

// Average face (mm), camera axes: x right, y down, z away from the camera.
// Origin at the nose tip; eyes and mouth lie behind it.
const std::array<cv::Point3d, 5>& face_model();

// Camera matrix for the IMX219 (Camera Module v2), full field of view
// (horizontal about 62.2 degrees), for an image of the given size.
cv::Matx33d camera_matrix(cv::Size image_size);

// Solves the head rotation from the five points (pixel coordinates in an
// image of 'image_size'). Returns ok = false if the solver fails.
HeadPose solve_head_pose(const FacePoints& points, cv::Size image_size);

// Size the camera frames are shrunk to for face detection: 'width' kept between
// 96 and the camera width, the height in the camera's aspect ratio.
// A larger size gives steadier points (above all for nodding) but takes longer.
cv::Size detect_size_for(int width, cv::Size camera);

// false for a "face" box no real face in front of the camera has: wider than
// 80 % of the frame or taller than the whole frame. At some detection sizes
// (e.g. 256x192) YuNet reports such boxes with high confidence on an empty
// wall or a dark picture; real faces, even very close ones, stay well below.
bool plausible_face_box(const cv::Rect2f& box, cv::Size frame);

// Where to look for a face that was at 'face' in the last frame: a region
// 'scale' face widths wide, in the aspect ratio of 'aspect' (YuNet's input for
// the crop), centred on the face and moved (not shrunk) to lie inside the
// frame. Empty if that region would not fit into the frame: the face is so big
// that searching a crop saves nothing, so the whole frame is searched.
// YuNet on such a crop is as steady as on the whole frame at 256x192 while
// taking less than half the time (tools/face_crop_bench.cpp); with less than
// about 2.5 face widths it gets unsteady (it needs room around the face).
cv::Rect face_search_region(const cv::Rect2f& face, cv::Size frame, cv::Size aspect, double scale = 2.5);

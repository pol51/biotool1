#include <algorithm>
#include <vector>

#include "autoAnalysis.h"

#include <opencv2/imgproc.hpp>

QPointF AutoAnalysis::toScene(double px, double py, int width, int height)
{
  const double ratio = static_cast<double>(width) / height;
  return QPointF((2. * px / width - 1.) * ratio, 2. * py / height - 1.);
}

cv::Mat AutoDetail::toRgbMat(const QImage &image)
{
  const QImage rgb = image.convertToFormat(QImage::Format_RGB888);
  const cv::Mat view(rgb.height(), rgb.width(), CV_8UC3, const_cast<uchar *>(rgb.constBits()), rgb.bytesPerLine());
  return view.clone();
}

cv::Mat AutoDetail::findPatches(const cv::Mat &rgb, const AutoParams &params, int &count)
{
  count = 0;
  cv::Mat red;
  cv::extractChannel(rgb, red, 0);
  double minValue, maxValue;
  cv::minMaxLoc(red, &minValue, &maxValue);
  if (maxValue <= minValue)
    return cv::Mat::zeros(rgb.size(), CV_32S);

  cv::GaussianBlur(red, red, cv::Size(0, 0), 1.5 * scaleOf(rgb));
  cv::Mat mask;
  if (params.patchThreshold > 0)
    cv::threshold(red, mask, params.patchThreshold, 255, cv::THRESH_BINARY);
  else
    cv::threshold(red, mask, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);

  const double scale = scaleOf(rgb);
  const int size = 2 * std::max(1, cvRound(params.patchCloseRadius * scale)) + 1;
  cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(size, size)));

  cv::Mat labels, stats, centroids;
  const int found = cv::connectedComponentsWithStats(mask, labels, stats, centroids, 8, CV_32S);
  std::vector<int> remap(found, 0);
  for (int i = 1; i < found; ++i)
    if (stats.at<int>(i, cv::CC_STAT_AREA) >= params.minPatchArea * scale * scale)
      remap[i] = ++count;
  for (int y = 0; y < labels.rows; ++y)
  {
    int *row = labels.ptr<int>(y);
    for (int x = 0; x < labels.cols; ++x)
      row[x] = remap[row[x]];
  }
  return labels;
}

double AutoDetail::scaleOf(const cv::Mat &rgb)
{
  return std::max(rgb.cols, rgb.rows) / 512.;
}

cv::Mat AutoDetail::borderMask(const cv::Mat &rgb, const AutoParams &params)
{
  const double scale = scaleOf(rgb);
  cv::Mat green;
  cv::extractChannel(rgb, green, 1);
  cv::GaussianBlur(green, green, cv::Size(0, 0), scale);
  int block = std::max(3, cvRound(params.borderBlock * scale));
  if (block % 2 == 0)
    ++block;
  cv::Mat mask;
  cv::adaptiveThreshold(green, mask, 255, cv::ADAPTIVE_THRESH_GAUSSIAN_C, cv::THRESH_BINARY, block, params.borderOffset);
  const int size = 2 * std::max(1, cvRound(params.borderCloseRadius * scale)) + 1;
  cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(size, size)));
  return mask;
}

namespace
{
QPolygonF contourToScene(const cv::Mat &mask, double epsilon, int width, int height)
{
  std::vector<std::vector<cv::Point>> contours;
  cv::findContours(mask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_NONE);
  size_t best = 0;
  double bestArea = -1;
  for (size_t i = 0; i < contours.size(); ++i)
  {
    const double area = cv::contourArea(contours[i]);
    if (area > bestArea)
    {
      bestArea = area;
      best = i;
    }
  }
  QPolygonF polygon;
  if (contours.empty())
    return polygon;
  std::vector<cv::Point> simple;
  cv::approxPolyDP(contours[best], simple, epsilon, true);
  for (const cv::Point &p : simple)
    polygon << AutoAnalysis::toScene(p.x + 0.5, p.y + 0.5, width, height);
  return polygon;
}
}

AutoResult AutoAnalysis::run(const QImage &image, const AutoParams &params)
{
  AutoResult result;
  if (image.isNull())
    return result;

  const cv::Mat rgb = AutoDetail::toRgbMat(image);
  const double scale = AutoDetail::scaleOf(rgb);
  int patchCount = 0;
  const cv::Mat patches = AutoDetail::findPatches(rgb, params, patchCount);
  if (patchCount == 0)
    return result;

  cv::Mat free;
  cv::bitwise_not(AutoDetail::borderMask(rgb, params), free);
  cv::Mat regions, stats, centroids;
  const int regionCount = cv::connectedComponentsWithStats(free, regions, stats, centroids, 4, CV_32S);

  // For each patch, find the region under most of its pixels.
  std::vector<std::vector<int>> votes(patchCount + 1, std::vector<int>(regionCount, 0));
  for (int y = 0; y < patches.rows; ++y)
  {
    const int *patchRow = patches.ptr<int>(y);
    const int *regionRow = regions.ptr<int>(y);
    for (int x = 0; x < patches.cols; ++x)
      if (patchRow[x] > 0)
        ++votes[patchRow[x]][regionRow[x]];
  }
  std::vector<std::vector<int>> patchesOfRegion(regionCount);
  for (int k = 1; k <= patchCount; ++k)
  {
    int bestRegion = 0;
    for (int r = 1; r < regionCount; ++r)
      if (votes[k][r] > votes[k][bestRegion])
        bestRegion = r;
    if (bestRegion > 0)
      patchesOfRegion[bestRegion].push_back(k);
  }

  const double minArea = params.minCellArea * scale * scale;
  const double maxArea = params.maxCellArea * scale * scale;
  const double epsilon = 1.5 * scale;
  for (int r = 1; r < regionCount; ++r)
  {
    const std::vector<int> &inside = patchesOfRegion[r];
    if (inside.empty())
      continue;
    const int left = stats.at<int>(r, cv::CC_STAT_LEFT);
    const int top = stats.at<int>(r, cv::CC_STAT_TOP);
    const int width = stats.at<int>(r, cv::CC_STAT_WIDTH);
    const int height = stats.at<int>(r, cv::CC_STAT_HEIGHT);
    if (left == 0 || top == 0 || left + width == rgb.cols || top + height == rgb.rows)
    {
      ++result.droppedEdge;
      continue;
    }
    if (inside.size() > 1)
    {
      result.droppedAmbiguous += static_cast<int>(inside.size());
      continue;
    }
    const double area = stats.at<int>(r, cv::CC_STAT_AREA);
    if (area < minArea || area > maxArea)
    {
      ++result.droppedArea;
      continue;
    }
    DetectedCell cell;
    cell.outside = contourToScene(regions == r, epsilon, rgb.cols, rgb.rows);
    cell.inside = contourToScene(patches == inside[0], epsilon, rgb.cols, rgb.rows);
    if (cell.outside.size() >= 3 && cell.inside.size() >= 3)
      result.cells.append(cell);
  }
  return result;
}

#include <algorithm>
#include <functional>
#include <map>
#include <queue>
#include <utility>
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
  const cv::Mat openMask = mask.clone();
  const int size = 2 * std::max(1, cvRound(params.patchCloseRadius * scale)) + 1;
  cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(size, size)));

  // The close can join patches of two cells over their shared border.
  // Remove the pixels that the close added on a strong border. The original dots stay.
  const cv::Mat ridge = ridgeMap(rgb, params);
  const double borderLevel = (params.seedThreshold > 0 ? params.seedThreshold : 25) * 2.;
  mask.setTo(0, (ridge >= borderLevel) & (openMask == 0));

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

cv::Mat AutoDetail::ridgeMap(const cv::Mat &rgb, const AutoParams &params)
{
  cv::Mat green, ridge;
  cv::extractChannel(rgb, green, 1);
  cv::GaussianBlur(green, ridge, cv::Size(0, 0), std::max(0.5, params.ridgeBlur * scaleOf(rgb)));
  cv::normalize(ridge, ridge, 0, 255, cv::NORM_MINMAX);
  return ridge;
}

void AutoDetail::floodRidge(const cv::Mat &ridge, cv::Mat &markers)
{
  struct Item
  {
    int height;
    int order;
    int x;
    int y;
    bool operator>(const Item &other) const
    {
      return height != other.height ? height > other.height : order > other.order;
    }
  };
  std::priority_queue<Item, std::vector<Item>, std::greater<Item>> queue;
  int order = 0;
  const int dx[4] = {1, -1, 0, 0};
  const int dy[4] = {0, 0, 1, -1};
  auto push = [&](int x, int y) {
    queue.push({ridge.at<uchar>(y, x), order++, x, y});
  };
  // A free pixel enters the queue once, with the label of the first marker that reaches it.
  for (int y = 0; y < markers.rows; ++y)
    for (int x = 0; x < markers.cols; ++x)
      if (markers.at<int>(y, x) > 0)
        push(x, y);
  while (!queue.empty())
  {
    const Item item = queue.top();
    queue.pop();
    const int label = markers.at<int>(item.y, item.x);
    for (int i = 0; i < 4; ++i)
    {
      const int nx = item.x + dx[i];
      const int ny = item.y + dy[i];
      if (nx < 0 || ny < 0 || nx >= markers.cols || ny >= markers.rows || markers.at<int>(ny, nx) != 0)
        continue;
      markers.at<int>(ny, nx) = label;
      push(nx, ny);
    }
  }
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

namespace
{
struct DisjointSets
{
  std::vector<int> parent;
  explicit DisjointSets(int size) : parent(size)
  {
    for (int i = 0; i < size; ++i)
      parent[i] = i;
  }
  int find(int i)
  {
    while (parent[i] != i)
      i = parent[i] = parent[parent[i]];
    return i;
  }
  void join(int a, int b) { parent[find(a)] = find(b); }
};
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

  const cv::Mat ridge = AutoDetail::ridgeMap(rgb, params);
  double level = params.seedThreshold;
  cv::Mat free;
  if (level > 0)
    cv::threshold(ridge, free, level, 255, cv::THRESH_BINARY_INV);
  else
    level = cv::threshold(ridge, free, 0, 255, cv::THRESH_BINARY_INV | cv::THRESH_OTSU);

  // One seed per cell: the peaks of the distance to the nearest border.
  const cv::Mat patchMask = patches > 0;
  cv::bitwise_or(free, patchMask, free);
  // The image frame counts as a border.
  cv::rectangle(free, cv::Rect(0, 0, free.cols, free.rows), cv::Scalar(0), 1);
  cv::Mat distance;
  cv::distanceTransform(free, distance, cv::DIST_L2, 5);
  const int window = 2 * std::max(1, cvRound(params.seedSpacing * scale)) + 1;
  cv::Mat localMax;
  cv::dilate(distance, localMax, cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(window, window)));
  cv::Mat peaks = (distance == localMax) & (distance > window * 0.15f);
  peaks.setTo(0, patchMask);
  cv::Mat seeds;
  const int seedCount = cv::connectedComponents(peaks, seeds, 8, CV_32S);

  // Labels 1..patchCount are patches. The other seeds follow.
  cv::Mat markers = cv::Mat::zeros(rgb.size(), CV_32S);
  for (int y = 0; y < markers.rows; ++y)
  {
    int *markerRow = markers.ptr<int>(y);
    const int *seedRow = seeds.ptr<int>(y);
    const int *patchRow = patches.ptr<int>(y);
    for (int x = 0; x < markers.cols; ++x)
    {
      if (patchRow[x] > 0)
        markerRow[x] = patchRow[x];
      else if (seedRow[x] > 0)
        markerRow[x] = patchCount + seedRow[x];
    }
  }
  const int labelCount = patchCount + seedCount;

  AutoDetail::floodRidge(ridge, markers);

  // Join two regions when their common line is mostly not a border.
  // The ridge is high on a border, even a dotted one. It is low inside a cell.
  std::map<std::pair<int, int>, std::pair<int, int>> lineStats; // low pixels, all pixels
  for (int y = 0; y < markers.rows - 1; ++y)
    for (int x = 0; x < markers.cols - 1; ++x)
    {
      const int label = markers.at<int>(y, x);
      const int neighbors[2] = {markers.at<int>(y, x + 1), markers.at<int>(y + 1, x)};
      const uchar heights[2] = {ridge.at<uchar>(y, x + 1), ridge.at<uchar>(y + 1, x)};
      for (int i = 0; i < 2; ++i)
      {
        if (neighbors[i] == label)
          continue;
        std::pair<int, int> &entry = lineStats[{std::min(label, neighbors[i]), std::max(label, neighbors[i])}];
        if (std::max(ridge.at<uchar>(y, x), heights[i]) < level)
          ++entry.first;
        ++entry.second;
      }
    }
  // Regions that own a pixel of the image frame are cut by the frame.
  std::vector<bool> touchesFrame(labelCount + 1, false);
  for (int x = 0; x < markers.cols; ++x)
    touchesFrame[markers.at<int>(0, x)] = touchesFrame[markers.at<int>(markers.rows - 1, x)] = true;
  for (int y = 0; y < markers.rows; ++y)
    touchesFrame[markers.at<int>(y, 0)] = touchesFrame[markers.at<int>(y, markers.cols - 1)] = true;
  DisjointSets groups(labelCount + 1);
  for (const auto &entry : lineStats)
  {
    // Two patches in one cell: the line between them is mostly empty.
    // A seed without a patch inside a cell: the same, but a gap in a border is common,
    // so this needs a longer line and a higher share of empty pixels.
    const bool twoPatches = entry.first.second <= patchCount;
    // A wall that does not close a cell leaves its patch open to the frame: join it with the cut region.
    const bool frameRegion = !twoPatches && (touchesFrame[entry.first.second] || touchesFrame[entry.first.first]);
    const double share = twoPatches ? 0.3 : (frameRegion ? 0.3 : 0.6);
    const bool join = twoPatches ? entry.second.first > share * entry.second.second
                                 : entry.second.first > share * entry.second.second && entry.second.second >= 15 * scale;
    if (join)
      groups.join(entry.first.first, entry.first.second);
  }

  std::vector<std::vector<int>> patchesOfGroup(labelCount + 1);
  for (int k = 1; k <= patchCount; ++k)
    patchesOfGroup[groups.find(k)].push_back(k);

  std::vector<int> area(labelCount + 1, 0);
  std::vector<bool> onEdge(labelCount + 1, false);
  for (int y = 0; y < markers.rows; ++y)
    for (int x = 0; x < markers.cols; ++x)
    {
      const int group = groups.find(markers.at<int>(y, x));
      ++area[group];
      if (x == 0 || y == 0 || x == markers.cols - 1 || y == markers.rows - 1)
        onEdge[group] = true;
    }

  const double minArea = params.minCellArea * scale * scale;
  const double maxArea = params.maxCellArea * scale * scale;
  const double epsilon = 2. * scale;
  for (int group = 1; group <= labelCount; ++group)
  {
    const std::vector<int> &inside = patchesOfGroup[group];
    if (inside.empty())
      continue;
    if (onEdge[group])
    {
      ++result.droppedEdge;
      continue;
    }
    if (inside.size() > 1)
    {
      result.droppedAmbiguous += static_cast<int>(inside.size());
      continue;
    }
    if (area[group] < minArea || area[group] > maxArea)
    {
      ++result.droppedArea;
      continue;
    }
    cv::Mat region = cv::Mat::zeros(markers.size(), CV_8U);
    for (int y = 0; y < markers.rows; ++y)
      for (int x = 0; x < markers.cols; ++x)
      {
        const int label = markers.at<int>(y, x);
        if (label >= 1 && groups.find(label) == group)
          region.at<uchar>(y, x) = 255;
      }
    cv::morphologyEx(region, region, cv::MORPH_CLOSE, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3)));
    DetectedCell cell;
    cell.outside = contourToScene(region, epsilon, rgb.cols, rgb.rows);
    cell.inside = contourToScene(patches == inside[0], epsilon, rgb.cols, rgb.rows);
    if (cell.outside.size() >= 3 && cell.inside.size() >= 3)
      result.cells.append(cell);
  }
  return result;
}

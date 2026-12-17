#pragma once

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtGui/QImage>
#include <QtGui/QPolygonF>

#include <opencv2/core.hpp>

struct AutoParams
{
  // All pixel values are for a 512 px image. They scale with the real image size.
  int patchThreshold = 0; // 0 = automatic (Otsu)
  int minPatchArea = 200;
  int patchCloseRadius = 5;
  int ridgeBlur = 6;      // blur of the green channel: joins dotted borders into one ridge
  int seedThreshold = 25; // ridge level that separates cell interior from border, 0 = automatic
  int seedSpacing = 10;   // one seed per cell: the largest distance from a border inside this radius
  int minCellArea = 1500;
  int maxCellArea = 60000;
};

struct DetectedCell
{
  QPolygonF outside;
  QPolygonF inside;
};

struct AutoResult
{
  QList<DetectedCell> cells;
  int droppedEdge = 0;
  int droppedArea = 0;
  int droppedAmbiguous = 0;
};

class AutoAnalysis
{
public:
  // The image must be an RGB composite: red = patches, green = cell borders.
  static AutoResult run(const QImage &image, const AutoParams &params);
  // Maps a pixel to the scene space of ImageView.
  static QPointF toScene(double px, double py, int width, int height);
};

namespace AutoDetail
{
cv::Mat toRgbMat(const QImage &image);
// Returns a CV_32S label image: 0 = background, 1..count = one patch each.
cv::Mat findPatches(const cv::Mat &rgb, const AutoParams &params, int &count);
// Returns a CV_8U ridge map: the blurred green channel, stretched to 0..255. Borders are high.
cv::Mat ridgeMap(const cv::Mat &rgb, const AutoParams &params);
// Floods the markers (CV_32S, 0 = free) over the ridge, lowest pixels first. Every pixel gets a label.
void floodRidge(const cv::Mat &ridge, cv::Mat &markers);
// Pixel parameters are defined for a 512 px image. This is the factor for the real size.
double scaleOf(const cv::Mat &rgb);
}

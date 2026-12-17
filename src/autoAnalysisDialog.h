#pragma once

#include <QtWidgets/QDialog>

#include "autoAnalysis.h"

class QSpinBox;

class AutoAnalysisDialog : public QDialog
{
  Q_OBJECT

public:
  explicit AutoAnalysisDialog(QWidget *parent = nullptr);

  AutoParams params() const;

  static AutoParams loadParams();
  static void saveParams(const AutoParams &params);

private slots:
  void resetToDefaults();

private:
  void setParams(const AutoParams &params);

  QSpinBox *patchThreshold;
  QSpinBox *minPatchArea;
  QSpinBox *patchCloseRadius;
  QSpinBox *borderBlock;
  QSpinBox *borderOffset;
  QSpinBox *borderCloseRadius;
  QSpinBox *minCellArea;
  QSpinBox *maxCellArea;
};

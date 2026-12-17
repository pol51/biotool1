#include "autoAnalysisDialog.h"

#include <QtCore/QSettings>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>

namespace
{
QSpinBox *makeSpin(QFormLayout *form, const QString &label, const QString &help, int minimum, int maximum)
{
  QSpinBox *spin = new QSpinBox;
  spin->setRange(minimum, maximum);
  spin->setToolTip(help);
  form->addRow(label, spin);
  return spin;
}
}

AutoAnalysisDialog::AutoAnalysisDialog(QWidget *parent) :
  QDialog(parent)
{
  setWindowTitle(tr("Automatic analysis"));
  QFormLayout *form = new QFormLayout(this);

  const QString pixelNote = tr(" Sizes are for an image of 512 pixels. They scale with the real image.");
  patchThreshold = makeSpin(form, tr("Patch threshold"), tr("Red level that marks a patch. 0 means automatic."), 0, 255);
  minPatchArea = makeSpin(form, tr("Minimum patch area"), tr("Smaller red blobs are ignored.") + pixelNote, 1, 1000000);
  patchCloseRadius = makeSpin(form, tr("Patch join radius"), tr("Red dots closer than this form one patch.") + pixelNote, 1, 100);
  ridgeBlur = makeSpin(form, tr("Border blur"), tr("Higher values join dotted borders into one line.") + pixelNote, 1, 100);
  seedThreshold = makeSpin(form, tr("Border level"), tr("Level that separates the inside of a cell from its border. 0 means automatic."), 0, 255);
  seedSpacing = makeSpin(form, tr("Cell seed spacing"), tr("The middle of a cell is its point farthest from a border within this radius. Higher values give fewer seeds.") + pixelNote, 1, 200);
  minCellArea = makeSpin(form, tr("Minimum cell area"), tr("Smaller cells are dropped.") + pixelNote, 1, 100000000);
  maxCellArea = makeSpin(form, tr("Maximum cell area"), tr("Larger cells are dropped.") + pixelNote, 1, 100000000);

  QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::RestoreDefaults);
  form->addRow(buttons);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, &AutoAnalysisDialog::resetToDefaults);
  connect(minCellArea, &QSpinBox::valueChanged, this, [this](int value) { maxCellArea->setMinimum(value); });
  connect(maxCellArea, &QSpinBox::valueChanged, this, [this](int value) { minCellArea->setMaximum(value); });
  connect(this, &QDialog::accepted, this, [this]() { saveParams(params()); });

  setParams(loadParams());
}

AutoParams AutoAnalysisDialog::params() const
{
  AutoParams result;
  result.patchThreshold = patchThreshold->value();
  result.minPatchArea = minPatchArea->value();
  result.patchCloseRadius = patchCloseRadius->value();
  result.ridgeBlur = ridgeBlur->value();
  result.seedThreshold = seedThreshold->value();
  result.seedSpacing = seedSpacing->value();
  result.minCellArea = minCellArea->value();
  result.maxCellArea = maxCellArea->value();
  return result;
}

void AutoAnalysisDialog::setParams(const AutoParams &params)
{
  patchThreshold->setValue(params.patchThreshold);
  minPatchArea->setValue(params.minPatchArea);
  patchCloseRadius->setValue(params.patchCloseRadius);
  ridgeBlur->setValue(params.ridgeBlur);
  seedThreshold->setValue(params.seedThreshold);
  seedSpacing->setValue(params.seedSpacing);
  minCellArea->setValue(params.minCellArea);
  maxCellArea->setValue(params.maxCellArea);
}

void AutoAnalysisDialog::resetToDefaults()
{
  setParams(AutoParams());
}

AutoParams AutoAnalysisDialog::loadParams()
{
  const AutoParams defaults;
  QSettings settings;
  AutoParams result;
  result.patchThreshold = settings.value("auto/patchThreshold", defaults.patchThreshold).toInt();
  result.minPatchArea = settings.value("auto/minPatchArea", defaults.minPatchArea).toInt();
  result.patchCloseRadius = settings.value("auto/patchCloseRadius", defaults.patchCloseRadius).toInt();
  result.ridgeBlur = settings.value("auto/ridgeBlur", defaults.ridgeBlur).toInt();
  result.seedThreshold = settings.value("auto/seedThreshold", defaults.seedThreshold).toInt();
  result.seedSpacing = settings.value("auto/seedSpacing", defaults.seedSpacing).toInt();
  result.minCellArea = settings.value("auto/minCellArea", defaults.minCellArea).toInt();
  result.maxCellArea = settings.value("auto/maxCellArea", defaults.maxCellArea).toInt();
  return result;
}

void AutoAnalysisDialog::saveParams(const AutoParams &params)
{
  QSettings settings;
  settings.setValue("auto/patchThreshold", params.patchThreshold);
  settings.setValue("auto/minPatchArea", params.minPatchArea);
  settings.setValue("auto/patchCloseRadius", params.patchCloseRadius);
  settings.setValue("auto/ridgeBlur", params.ridgeBlur);
  settings.setValue("auto/seedThreshold", params.seedThreshold);
  settings.setValue("auto/seedSpacing", params.seedSpacing);
  settings.setValue("auto/minCellArea", params.minCellArea);
  settings.setValue("auto/maxCellArea", params.maxCellArea);
}

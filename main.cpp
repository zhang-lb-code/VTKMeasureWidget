#include "vtkAngleMeasureWidget.h"
#include "vtkHUMeasureWidget.h"
#include "vtkLengthMeasureWidget.h"

#include <QApplication>
#include <QMainWindow>
#include <QPushButton>
#include <QSurfaceFormat>
#include <QToolBar>
#include <QWidget>

#include <QVTKOpenGLNativeWidget.h>

#include <vtkGenericOpenGLRenderWindow.h>
#include <vtkImageActor.h>
#include <vtkImageCanvasSource2D.h>
#include <vtkImageViewer2.h>
#include <vtkNew.h>
#include <vtkRenderer.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkSmartPointer.h>

#include <iostream>

namespace
{
class MainWindow : public QMainWindow
{
public:
  MainWindow(QWidget* parent = nullptr) : QMainWindow(parent)
  {
    // Display a 2D image with vtkImageViewer2.
    vtkNew<vtkGenericOpenGLRenderWindow> renderWindow;
    this->VtkWidget = new QVTKOpenGLNativeWidget(this);
    this->VtkWidget->setRenderWindow(renderWindow);
    this->setCentralWidget(this->VtkWidget);

    vtkNew<vtkImageCanvasSource2D> canvas;
    canvas->SetExtent(0, 511, 0, 511, 0, 0);
    canvas->SetScalarTypeToUnsignedChar();
    canvas->SetNumberOfScalarComponents(1);
    canvas->SetDrawColor(180.0);
    canvas->FillBox(0, 511, 0, 511);
    canvas->SetDrawColor(40.0);
    canvas->DrawCircle(256, 256, 120);
    canvas->SetDrawColor(230.0);
    canvas->DrawSegment(100, 100, 412, 412);
    canvas->SetDrawColor(120.0);
    canvas->DrawSegment(100, 412, 412, 100);
    canvas->Update();

    this->ImageViewer = vtkSmartPointer<vtkImageViewer2>::New();
    this->ImageViewer->SetRenderWindow(renderWindow);
    this->ImageViewer->SetInputConnection(canvas->GetOutputPort());
    this->ImageViewer->SetSliceOrientationToXY();
    this->ImageViewer->SetupInteractor(renderWindow->GetInteractor());

    vtkRenderer* renderer = this->ImageViewer->GetRenderer();
    renderer->SetBackground(0.05, 0.05, 0.08);
    this->ImageViewer->Render();
    renderer->ResetCamera();

    // Length measurement widget: manages all length lines.
    this->Measure = vtkSmartPointer<vtkLengthMeasureWidget>::New();
    this->Measure->SetInteractor(renderWindow->GetInteractor());
    this->Measure->SetCurrentRenderer(renderer);
    this->Measure->SetUnitName("px");
    this->Measure->SetUnitScale(1.0);
    this->Measure->SetDistanceChangedCallback([](int index, double worldDistance, double shownDistance) {
      std::cout << "[length " << index << "] world=" << worldDistance
                << ", shown=" << shownDistance << " px" << std::endl;
    });

    // Angle measurement widget: press P1 -> drag Center -> release -> move P2 -> press to finish.
    this->AngleMeasure = vtkSmartPointer<vtkAngleMeasureWidget>::New();
    this->AngleMeasure->SetInteractor(renderWindow->GetInteractor());
    this->AngleMeasure->SetCurrentRenderer(renderer);
    this->AngleMeasure->SetAngleChangedCallback([](int index, double angleDeg) {
      std::cout << "[angle " << index << "] " << angleDeg << " deg" << std::endl;
    });

    // HU measurement: image scalar values are HU values directly.
    this->HUMeasure = vtkSmartPointer<vtkHUMeasureWidget>::New();
    this->HUMeasure->SetInteractor(renderWindow->GetInteractor());
    this->HUMeasure->SetCurrentRenderer(renderer);
    // Set once. The widget will ask for the current viewer input whenever an
    // image is reloaded, so no extra SetImageData() is needed elsewhere.
    this->HUMeasure->SetImageDataProvider([this]() {
      return this->ImageViewer->GetInput();
    });
    this->HUMeasure->SetHUChangedCallback(
      [](int index, const vtkHUMeasureWidget::HUStatistics& stats) {
        std::cout << "[HU " << index << "] mean=" << stats.Mean << " sd=" << stats.SD
                  << " min=" << stats.Min << " max=" << stats.Max
                  << " area=" << stats.AreaCm2 << " cm2 (" << stats.PixelCount << " px)"
                  << std::endl;
      });

    QToolBar* toolbar = this->addToolBar("Interaction Mode");
    this->NormalButton = new QPushButton("Normal Interaction", this);
    this->MeasureButton = new QPushButton("Length Measurement", this);
    this->AngleButton = new QPushButton("Angle Measurement", this);
    this->HUButton = new QPushButton("HU Measurement", this);
    this->DeleteSelectedButton = new QPushButton("Delete Selected", this);
    this->NormalButton->setCheckable(true);
    this->MeasureButton->setCheckable(true);
    this->AngleButton->setCheckable(true);
    this->HUButton->setCheckable(true);
    toolbar->addWidget(this->NormalButton);
    toolbar->addWidget(this->MeasureButton);
    toolbar->addWidget(this->AngleButton);
    toolbar->addWidget(this->HUButton);
    toolbar->addSeparator();
    toolbar->addWidget(this->DeleteSelectedButton);

    QObject::connect(this->NormalButton, &QPushButton::clicked, this,
      [this]() { this->SetMode(InteractionMode::Normal); });
    QObject::connect(this->MeasureButton, &QPushButton::clicked, this,
      [this]() { this->SetMode(InteractionMode::Length); });
    QObject::connect(this->AngleButton, &QPushButton::clicked, this,
      [this]() { this->SetMode(InteractionMode::Angle); });
    QObject::connect(this->HUButton, &QPushButton::clicked, this,
      [this]() { this->SetMode(InteractionMode::HU); });
    QObject::connect(this->DeleteSelectedButton, &QPushButton::clicked, this,
      [this]() {
        bool removed = false;
        if (this->Measure)
        {
          removed = this->Measure->DeleteSelectedMeasurement() || removed;
        }
        if (this->AngleMeasure)
        {
          removed = this->AngleMeasure->DeleteSelectedMeasurement() || removed;
        }
        if (this->HUMeasure)
        {
          removed = this->HUMeasure->DeleteSelectedMeasurement() || removed;
        }
        if (removed)
        {
          this->ImageViewer->Render();
        }
      });

    this->SetMode(InteractionMode::Normal);
  }

private:
  enum class InteractionMode
  {
    Normal,
    Length,
    Angle,
    HU
  };

  void SetMode(InteractionMode mode)
  {
    this->Measure->SetEnabled(mode == InteractionMode::Length ? 1 : 0);
    this->AngleMeasure->SetEnabled(mode == InteractionMode::Angle ? 1 : 0);
    this->HUMeasure->SetEnabled(mode == InteractionMode::HU ? 1 : 0);

    this->NormalButton->setChecked(mode == InteractionMode::Normal);
    this->MeasureButton->setChecked(mode == InteractionMode::Length);
    this->AngleButton->setChecked(mode == InteractionMode::Angle);
    this->HUButton->setChecked(mode == InteractionMode::HU);

    this->ImageViewer->Render();
  }

  QVTKOpenGLNativeWidget* VtkWidget = nullptr;
  QPushButton* NormalButton = nullptr;
  QPushButton* MeasureButton = nullptr;
  QPushButton* AngleButton = nullptr;
  QPushButton* HUButton = nullptr;
  QPushButton* DeleteSelectedButton = nullptr;
  vtkSmartPointer<vtkImageViewer2> ImageViewer;
  vtkSmartPointer<vtkLengthMeasureWidget> Measure;
  vtkSmartPointer<vtkAngleMeasureWidget> AngleMeasure;
  vtkSmartPointer<vtkHUMeasureWidget> HUMeasure;
};
} // namespace

int main(int argc, char* argv[])
{
  QSurfaceFormat::setDefaultFormat(QVTKOpenGLNativeWidget::defaultFormat());

  QApplication app(argc, argv);
  MainWindow window;
  window.resize(1024, 768);
  window.show();
  return app.exec();
}

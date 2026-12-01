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

    // One measurement widget manages all the lines. Usage like a normal widget.
    this->Measure = vtkSmartPointer<vtkLengthMeasureWidget>::New();
    this->Measure->SetInteractor(renderWindow->GetInteractor());
    this->Measure->SetCurrentRenderer(renderer);
    this->Measure->SetUnitName("px");
    this->Measure->SetUnitScale(1.0);
    this->Measure->SetDistanceChangedCallback([](int index, double worldDistance, double shownDistance) {
      std::cout << "[" << index << "] length: " << shownDistance << " px" << std::endl;
    });

    QToolBar* toolbar = this->addToolBar("Interaction Mode");
    this->NormalButton = new QPushButton("Normal Interaction", this);
    this->MeasureButton = new QPushButton("Length Measurement", this);
    this->NormalButton->setCheckable(true);
    this->MeasureButton->setCheckable(true);
    toolbar->addWidget(this->NormalButton);
    toolbar->addWidget(this->MeasureButton);

    QObject::connect(this->NormalButton, &QPushButton::clicked, this,
      [this]() { this->SetMode(false); });
    QObject::connect(this->MeasureButton, &QPushButton::clicked, this,
      [this]() { this->SetMode(true); });

    this->SetMode(false);
  }

private:
  void SetMode(bool measuring)
  {
    this->Measure->SetEnabled(measuring ? 1 : 0);
    this->NormalButton->setChecked(!measuring);
    this->MeasureButton->setChecked(measuring);
    this->ImageViewer->Render();
  }

  QVTKOpenGLNativeWidget* VtkWidget = nullptr;
  QPushButton* NormalButton = nullptr;
  QPushButton* MeasureButton = nullptr;
  vtkSmartPointer<vtkImageViewer2> ImageViewer;
  vtkSmartPointer<vtkLengthMeasureWidget> Measure;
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

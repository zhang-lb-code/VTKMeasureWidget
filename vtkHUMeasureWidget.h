#ifndef vtkHUMeasureWidget_h
#define vtkHUMeasureWidget_h

#include "vtkAbstractWidget.h"
#include "vtkSmartPointer.h"

#include <functional>
#include <string>
#include <vector>

class vtkCallbackCommand;
class vtkCamera;
class vtkHUMeasureRepresentation;
class vtkImageActor;
class vtkImageData;
class vtkPointPlacer;
class vtkRenderer;

/**
 * HU measurement widget. One widget manages multiple elliptical ROIs.
 *
 * Interaction:
 *  - press left button on empty space: fix first bounding-box corner;
 *  - drag: second corner follows the mouse;
 *  - release: finish the ellipse and compute statistics;
 *  - click an existing ROI to select it; drag corners to resize, drag inside
 *    the ROI to translate it.
 *
 * The supplied vtkImageData is expected to contain HU values directly.
 */
class vtkHUMeasureWidget : public vtkAbstractWidget
{
public:
  static vtkHUMeasureWidget* New();
  vtkTypeMacro(vtkHUMeasureWidget, vtkAbstractWidget);
  void PrintSelf(ostream& os, vtkIndent indent) override;

  void SetEnabled(int) override;
  void CreateDefaultRepresentation() override;

  /** Image data whose scalar values are HU values. */
  void SetImageData(vtkImageData* imageData);
  vtkImageData* GetImageData() const { return this->ImageData; }

  /**
   * Set a callback that returns the current HU image data.
   * Set this once; the widget will query it whenever statistics are refreshed,
   * so multiple SetInputData() calls on the viewer need no extra handling.
   */
  using ImageDataProvider = std::function<vtkImageData*()>;
  void SetImageDataProvider(ImageDataProvider provider);

  vtkHUMeasureRepresentation* GetRepresentation(int index);
  int GetNumberOfMeasurements() const { return static_cast<int>(this->Representations.size()); }

  void SetNormalColor(double r, double g, double b);
  void SetHighlightColor(double r, double g, double b);
  void SetEndpointColor(double r, double g, double b);

  int AddMeasurement(const double p1[3], const double p2[3]);
  void ClearMeasurements();

  int GetSelectedMeasurement() const;
  void SetSelectedMeasurement(int index);
  bool DeleteSelectedMeasurement();
  void DeleteAllMeasurements();
  void ClearSelection();

  void SyncToCamera();

  struct HUStatistics
  {
    double Mean = 0.0;
    double SD = 0.0;
    double Min = 0.0;
    double Max = 0.0;
    double AreaCm2 = 0.0;
    long long PixelCount = 0;
  };

  using HUChangedCallback = std::function<void(int index, const HUStatistics& stats)>;
  void SetHUChangedCallback(HUChangedCallback callback);

protected:
  vtkHUMeasureWidget();
  ~vtkHUMeasureWidget() override;

  static void AddPointAction(vtkAbstractWidget* w);
  static void MoveAction(vtkAbstractWidget* w);
  static void EndSelectAction(vtkAbstractWidget* w);
  static void OnCameraModified(vtkObject* caller, unsigned long event, void* clientData,
    void* callData);
  static void OnImageActorModified(vtkObject* caller, unsigned long event, void* clientData,
    void* callData);

  vtkImageData* GetCurrentImageData() const;
  void UpdateImageActorObserver();
  void ReleaseImageActorObserver();
  void RefreshImageData();

  void ConfigureRepresentation(vtkHUMeasureRepresentation* rep);
  void UpdatePointPlacer();
  bool DisplayToWorld(const double display[3], double world[3]);
  int AddHU(vtkHUMeasureRepresentation* rep, const double p1[3], const double p2[3]);
  void RemoveHU(int index);
  void RecomputeStatistics(int index);
  void StoreStatistics(int index, const HUStatistics& stats);
  void ApplyHover(int x, int y);
  void ApplySelectionColors();
  void Notify(int index, const HUStatistics& stats);
  int GetRepresentationIndex(vtkHUMeasureRepresentation* rep) const;
  vtkImageActor* FindImageActor() const;
  vtkRenderer* GetMeasurementRenderer() const;
  void RenderCurrentWindow();

  void UpdateCameraObserver();
  void ReleaseCameraObserver();
  void SyncAllRepresentationsToCamera();

  enum
  {
    Manipulate = 0,
    Define
  };

  // DragMode: 0=none, 1=P1, 2=P2, 3=P3, 4=P4, 5=whole ROI
  std::vector<vtkSmartPointer<vtkHUMeasureRepresentation>> Representations;
  vtkSmartPointer<vtkHUMeasureRepresentation> ActiveRepresentation;
  vtkSmartPointer<vtkHUMeasureRepresentation> SelectedRepresentation;
  std::vector<HUStatistics> Statistics;
  vtkSmartPointer<vtkRenderer> SavedRenderer;
  vtkSmartPointer<vtkImageData> ImageData;
  vtkSmartPointer<vtkPointPlacer> PointPlacer;

  vtkSmartPointer<vtkCallbackCommand> CameraCallback;
  vtkSmartPointer<vtkCamera> ObservedCamera;
  unsigned long CameraObserverTag = 0;
  bool SyncingToCamera = false;

  vtkSmartPointer<vtkCallbackCommand> ImageActorCallback;
  vtkSmartPointer<vtkImageActor> ObservedImageActor;
  unsigned long ImageActorObserverTag = 0;
  bool RefreshingImageData = false;
  ImageDataProvider CurrentImageDataProvider;

  int WidgetState = Manipulate;
  int DragMode = 0;
  double DragStartDisplay[2] = { 0.0, 0.0 };
  double OrigP1[3] = { 0.0, 0.0, 0.0 };
  double OrigP2[3] = { 0.0, 0.0, 0.0 };

  double NormalColor[3] = { 0.0, 1.0, 0.0 };
  double HighlightColor[3] = { 1.0, 1.0, 0.0 };
  double EndpointColor[3] = { 1.0, 0.0, 0.0 };
  HUChangedCallback Callback;

private:
  vtkHUMeasureWidget(const vtkHUMeasureWidget&) = delete;
  void operator=(const vtkHUMeasureWidget&) = delete;
};

#endif // vtkHUMeasureWidget_h

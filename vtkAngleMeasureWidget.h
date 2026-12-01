#ifndef vtkAngleMeasureWidget_h
#define vtkAngleMeasureWidget_h

#include "vtkAbstractWidget.h"
#include "vtkSmartPointer.h"

#include <functional>
#include <vector>

class vtkAngleMeasureRepresentation;
class vtkCallbackCommand;
class vtkCamera;
class vtkRenderer;

/**
 * Angle measurement widget. One widget manages a set of independent angle
 * measurements.
 *
 * Interaction (Ant-like):
 *  - press left button: fix Point1;
 *  - drag with left button held: Center follows the mouse;
 *  - release: fix Center, enter second-arm preview;
 *  - move without pressing: Point2 follows the mouse;
 *  - press left button again: fix Point2 and finish the angle.
 *
 * Usage:
 *   widget->SetInteractor(iren);
 *   widget->SetCurrentRenderer(ren);
 *   widget->SetEnabled(1);
 */
class vtkAngleMeasureWidget : public vtkAbstractWidget
{
public:
  static vtkAngleMeasureWidget* New();
  vtkTypeMacro(vtkAngleMeasureWidget, vtkAbstractWidget);
  void PrintSelf(ostream& os, vtkIndent indent) override;

  void SetEnabled(int) override;
  void CreateDefaultRepresentation() override;

  vtkAngleMeasureRepresentation* GetRepresentation(int index);
  int GetNumberOfMeasurements() const { return static_cast<int>(this->Representations.size()); }

  void SetNormalColor(double r, double g, double b);
  void SetHighlightColor(double r, double g, double b);
  void SetEndpointColor(double r, double g, double b);

  /** Add an angle programmatically: Point1, Center, Point2 in world coords. */
  int AddMeasurement(const double p1[3], const double center[3], const double p2[3]);
  void ClearMeasurements();

  int GetSelectedMeasurement() const;
  void SetSelectedMeasurement(int index);
  bool DeleteSelectedMeasurement();
  void DeleteAllMeasurements();
  void ClearSelection();

  /** Force re-sync to the current camera/view. */
  void SyncToCamera();

  using AngleChangedCallback = std::function<void(int index, double angleDeg)>;
  void SetAngleChangedCallback(AngleChangedCallback callback);

protected:
  vtkAngleMeasureWidget();
  ~vtkAngleMeasureWidget() override;

  static void AddPointAction(vtkAbstractWidget* w);
  static void MoveAction(vtkAbstractWidget* w);
  static void EndSelectAction(vtkAbstractWidget* w);
  static void OnCameraModified(vtkObject* caller, unsigned long event, void* clientData,
    void* callData);

  void ConfigureRepresentation(vtkAngleMeasureRepresentation* rep);
  int AddAngle(vtkAngleMeasureRepresentation* rep, const double p1[3], const double center[3],
    const double p2[3]);
  void RemoveAngle(int index);
  void SyncHandlesFromWorld(vtkAngleMeasureRepresentation* rep);
  void ApplyHover(int x, int y);
  void ApplySelectionColors();
  void Notify(int index);
  int GetRepresentationIndex(vtkAngleMeasureRepresentation* rep) const;
  vtkRenderer* GetMeasurementRenderer() const;
  void RenderCurrentWindow();

  void UpdateCameraObserver();
  void ReleaseCameraObserver();
  void SyncAllRepresentationsToCamera();

  enum
  {
    Manipulate = 0,
    DefineFirstArm,
    DefineSecondArm
  };

  // DragMode: 0=none, 1=P1, 2=Center, 3=P2, 4=whole angle
  std::vector<vtkSmartPointer<vtkAngleMeasureRepresentation>> Representations;
  vtkSmartPointer<vtkAngleMeasureRepresentation> ActiveRepresentation;
  vtkSmartPointer<vtkAngleMeasureRepresentation> SelectedRepresentation;
  vtkSmartPointer<vtkRenderer> SavedRenderer;
  vtkSmartPointer<vtkCallbackCommand> CameraCallback;
  vtkSmartPointer<vtkCamera> ObservedCamera;
  unsigned long CameraObserverTag = 0;
  bool SyncingToCamera = false;

  int WidgetState = Manipulate;
  int DragMode = 0;
  double DragStartDisplay[2] = { 0.0, 0.0 };
  double OrigP1[3] = { 0.0, 0.0, 0.0 };
  double OrigCenter[3] = { 0.0, 0.0, 0.0 };
  double OrigP2[3] = { 0.0, 0.0, 0.0 };

  double NormalColor[3] = { 0.0, 1.0, 0.0 };
  double HighlightColor[3] = { 1.0, 1.0, 0.0 };
  double EndpointColor[3] = { 1.0, 0.0, 0.0 };
  AngleChangedCallback Callback;

private:
  vtkAngleMeasureWidget(const vtkAngleMeasureWidget&) = delete;
  void operator=(const vtkAngleMeasureWidget&) = delete;
};

#endif // vtkAngleMeasureWidget_h

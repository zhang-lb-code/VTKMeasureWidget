#ifndef vtkLengthMeasureWidget_h
#define vtkLengthMeasureWidget_h

#include "vtkAbstractWidget.h"
#include "vtkSmartPointer.h"

#include <functional>
#include <string>
#include <vector>

class vtkCallbackCommand;
class vtkCamera;
class vtkImageActor;
class vtkLengthMeasureRepresentation;
class vtkRenderer;

/**
 * A length-measurement widget: one widget manages a set of measurement lines
 * (same pattern as vtkSeedWidget managing a set of points). Each line is a
 * vtkLengthMeasureRepresentation.
 *
 * Interaction (press-drag-release, not click-click):
 *  - press left button on empty space -> set point A, drag -> move point B,
 *    release -> finish one measurement;
 *  - hover over an endpoint or the line -> highlighted;
 *  - press and drag an endpoint -> adjust it;
 *    press and drag the line -> translate the whole line;
 *  - click an existing line -> select it (red when not hovered).
 *
 * Measurements stay synchronized with camera pan/zoom/flip/rotate.
 *
 * Usage is the same as a regular VTK widget:
 *   widget->SetInteractor(iren);
 *   widget->SetCurrentRenderer(ren);
 *   widget->SetEnabled(1);
 */
class vtkLengthMeasureWidget : public vtkAbstractWidget
{
public:
  static vtkLengthMeasureWidget* New();
  vtkTypeMacro(vtkLengthMeasureWidget, vtkAbstractWidget);
  void PrintSelf(ostream& os, vtkIndent indent) override;

  void SetEnabled(int) override;
  void CreateDefaultRepresentation() override;

  /** Representation of the i-th measurement line, or nullptr if out of range. */
  vtkLengthMeasureRepresentation* GetRepresentation(int index);
  int GetNumberOfMeasurements() const { return static_cast<int>(this->Representations.size()); }

  void SetUnitScale(double scale);
  double GetUnitScale() const { return this->UnitScale; }
  void SetUnitName(const std::string& name);
  const std::string& GetUnitName() const { return this->UnitName; }

  void SetNormalColor(double r, double g, double b);
  void SetHighlightColor(double r, double g, double b);
  void SetEndpointColor(double r, double g, double b);

  /** Add a measurement programmatically; returns its index, or -1 on failure. */
  int AddMeasurement(const double p1[3], const double p2[3]);
  /** Remove all measurements. */
  void ClearMeasurements();

  /** Index of the currently selected measurement, or -1 if none. */
  int GetSelectedMeasurement() const;
  /** Select one measurement by index (-1 clears selection). */
  void SetSelectedMeasurement(int index);
  /** Delete the currently selected measurement; returns true if one was removed. */
  bool DeleteSelectedMeasurement();
  /** Delete all measurements, selected or not. */
  void DeleteAllMeasurements();
  /** Clear the current selection without deleting the line. */
  void ClearSelection();

  /**
   * Force all measurement lines to re-sync to the current camera/view.
   * Normally this is automatic, but call it after custom camera flips/rotations
   * if the viewer does not emit VTK events.
   */
  void SyncToCamera();

  using DistanceChangedCallback =
    std::function<void(int index, double worldDistance, double shownDistance)>;
  void SetDistanceChangedCallback(DistanceChangedCallback callback);

protected:
  vtkLengthMeasureWidget();
  ~vtkLengthMeasureWidget() override;

  static void AddPointAction(vtkAbstractWidget* w);
  static void MoveAction(vtkAbstractWidget* w);
  static void EndSelectAction(vtkAbstractWidget* w);
  static void OnCameraModified(vtkObject* caller, unsigned long event, void* clientData,
    void* callData);

  void UpdateCameraObserver();
  void ReleaseCameraObserver();
  void SyncAllRepresentationsToCamera();
  void ConfigureRepresentation(vtkLengthMeasureRepresentation* rep);
  int AddLine(vtkLengthMeasureRepresentation* rep, const double p1[3], const double p2[3]);
  void RemoveLine(int index);
  void SyncHandlesFromWorld(vtkLengthMeasureRepresentation* rep);
  void ApplyHover(int x, int y);
  void ApplySelectionColors();
  void Notify(int index);
  int GetRepresentationIndex(vtkLengthMeasureRepresentation* rep) const;
  vtkRenderer* GetMeasurementRenderer() const;
  void RenderCurrentWindow();

  enum
  {
    Manipulate = 0, // idle: ready to start a new line or drag an existing one
    Define          // drawing a new line (P2 follows the mouse)
  };

  std::vector<vtkSmartPointer<vtkLengthMeasureRepresentation>> Representations;
  vtkSmartPointer<vtkLengthMeasureRepresentation> ActiveRepresentation;
  vtkSmartPointer<vtkLengthMeasureRepresentation> SelectedRepresentation;
  // vtkAbstractWidget::SetEnabled(0) clears CurrentRenderer; keep it so a
  // later SetEnabled(1) does not depend on FindPokedRenderer (mouse position).
  vtkSmartPointer<vtkRenderer> SavedRenderer;
  vtkSmartPointer<vtkCallbackCommand> CameraCallback;
  vtkSmartPointer<vtkCamera> ObservedCamera;
  unsigned long CameraObserverTag = 0;
  bool SyncingToCamera = false;
  int WidgetState = Manipulate;
  int DragMode = 0; // 0=none, 1=P1, 2=P2, 3=line
  double DragStartDisplay[2] = { 0.0, 0.0 };
  double OrigD1[3] = { 0.0, 0.0, 0.0 };
  double OrigD2[3] = { 0.0, 0.0, 0.0 };

  double UnitScale = 1.0;
  std::string UnitName = "cm";
  double NormalColor[3] = { 0.0, 1.0, 0.0 };
  double HighlightColor[3] = { 1.0, 1.0, 0.0 };
  double EndpointColor[3] = { 1.0, 0.0, 0.0 };
  DistanceChangedCallback Callback;

private:
  vtkLengthMeasureWidget(const vtkLengthMeasureWidget&) = delete;
  void operator=(const vtkLengthMeasureWidget&) = delete;
};

#endif // vtkLengthMeasureWidget_h

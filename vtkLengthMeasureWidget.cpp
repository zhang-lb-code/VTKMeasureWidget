#include "vtkLengthMeasureWidget.h"
#include "vtkLengthMeasureRepresentation.h"

#include <vtkAxisActor2D.h>
#include <vtkBoundedPlanePointPlacer.h>
#include <vtkCallbackCommand.h>
#include <vtkCamera.h>
#include <vtkCommand.h>
#include <vtkDistanceRepresentation.h>
#include <vtkFocalPlanePointPlacer.h>
#include <vtkImageActor.h>
#include <vtkImageData.h>
#include <vtkMath.h>
#include <vtkNew.h>
#include <vtkObjectFactory.h>
#include <vtkPointHandleRepresentation2D.h>
#include <vtkPointPlacer.h>
#include <vtkProp.h>
#include <vtkPropCollection.h>
#include <vtkProperty2D.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkWidgetCallbackMapper.h>
#include <vtkWidgetEvent.h>

#include <cmath>
#include <string>
#include <utility>

namespace
{
// Look up the first vtkImageActor in the renderer so the caller does not have
// to pass it explicitly.
vtkImageActor* FindImageActor(vtkRenderer* renderer)
{
  if (!renderer)
  {
    return nullptr;
  }
  vtkPropCollection* props = renderer->GetViewProps();
  props->InitTraversal();
  vtkProp* prop = nullptr;
  while ((prop = props->GetNextProp()) != nullptr)
  {
    vtkImageActor* actor = vtkImageActor::SafeDownCast(prop);
    if (actor)
    {
      return actor;
    }
  }
  return nullptr;
}
} // namespace

vtkStandardNewMacro(vtkLengthMeasureWidget);

vtkLengthMeasureWidget::vtkLengthMeasureWidget()
{
  this->CameraCallback = vtkSmartPointer<vtkCallbackCommand>::New();
  this->CameraCallback->SetClientData(this);
  this->CameraCallback->SetCallback(&vtkLengthMeasureWidget::OnCameraModified);

  this->ManagesCursorOff();
  this->CallbackMapper->SetCallbackMethod(vtkCommand::LeftButtonPressEvent,
    vtkWidgetEvent::AddPoint, this, vtkLengthMeasureWidget::AddPointAction);
  this->CallbackMapper->SetCallbackMethod(
    vtkCommand::MouseMoveEvent, vtkWidgetEvent::Move, this, vtkLengthMeasureWidget::MoveAction);
  this->CallbackMapper->SetCallbackMethod(vtkCommand::LeftButtonReleaseEvent,
    vtkWidgetEvent::EndSelect, this, vtkLengthMeasureWidget::EndSelectAction);
}

vtkLengthMeasureWidget::~vtkLengthMeasureWidget()
{
  this->ReleaseCameraObserver();
  // Remove all measurement props even if the caller forgot ClearMeasurements().
  while (!this->Representations.empty())
  {
    this->RemoveLine(static_cast<int>(this->Representations.size()) - 1);
  }
}

void vtkLengthMeasureWidget::CreateDefaultRepresentation()
{
  if (!this->WidgetRep)
  {
    vtkLengthMeasureRepresentation* rep = vtkLengthMeasureRepresentation::New();
    this->ConfigureRepresentation(rep);
    this->SetWidgetRepresentation(rep);
    rep->VisibilityOff();
    rep->Delete();
  }
}

vtkLengthMeasureRepresentation* vtkLengthMeasureWidget::GetRepresentation(int index)
{
  if (index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    return nullptr;
  }
  return this->Representations[static_cast<std::size_t>(index)];
}

void vtkLengthMeasureWidget::ConfigureRepresentation(vtkLengthMeasureRepresentation* rep)
{
  if (!rep)
  {
    return;
  }
  rep->InstantiateHandleRepresentation();
  rep->SetLabelFormat(("%.2f " + this->UnitName).c_str());
  rep->SetScale(this->UnitScale);
  rep->SetAutoUnitDisplay(this->UnitName == "cm");
  rep->SetNormalColor(this->NormalColor[0], this->NormalColor[1], this->NormalColor[2]);
  rep->SetHighlightColor(this->HighlightColor[0], this->HighlightColor[1], this->HighlightColor[2]);
  rep->SetEndpointColor(this->EndpointColor[0], this->EndpointColor[1], this->EndpointColor[2]);

  vtkSmartPointer<vtkPointPlacer> placer;
  vtkImageActor* imageActor = FindImageActor(this->GetMeasurementRenderer());
  vtkImageData* imageData = imageActor ? imageActor->GetInput() : nullptr;
  if (imageData)
  {
    // Like the medical viewers: points can be placed anywhere, but they lie
    // on the current slice plane. vtkImageActorPointPlacer also constrains
    // points to the image bounds, so use a bounded-plane placer without any
    // bounding planes instead.
    double origin[3] = { 0.0, 0.0, 0.0 };
    double spacing[3] = { 1.0, 1.0, 1.0 };
    imageData->GetOrigin(origin);
    imageData->GetSpacing(spacing);

    int extent[6] = { 0, 0, 0, 0, 0, 0 };
    imageActor->GetDisplayExtent(extent);

    int axis = vtkBoundedPlanePointPlacer::ZAxis;
    if (extent[0] == extent[1])
    {
      axis = vtkBoundedPlanePointPlacer::XAxis;
    }
    else if (extent[2] == extent[3])
    {
      axis = vtkBoundedPlanePointPlacer::YAxis;
    }

    const double planePosition = origin[axis] + extent[axis * 2] * spacing[axis];

    vtkNew<vtkBoundedPlanePointPlacer> planePlacer;
    planePlacer->SetProjectionNormal(axis);
    planePlacer->SetProjectionPosition(planePosition);
    // Intentionally no AddBoundingPlane(): allow measurement outside image.
    placer = planePlacer;
  }
  else
  {
    // Fall back to the focal-plane placer for a generic 3D camera.
    vtkNew<vtkFocalPlanePointPlacer> focalPlacer;
    placer = focalPlacer;
  }
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetPoint1Representation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetPoint2Representation());
  if (h1)
  {
    h1->SetPointPlacer(placer);
    h1->GetProperty()->SetColor(this->EndpointColor);
    h1->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  if (h2)
  {
    h2->SetPointPlacer(placer);
    h2->GetProperty()->SetColor(this->EndpointColor);
    h2->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
}

int vtkLengthMeasureWidget::AddLine(
  vtkLengthMeasureRepresentation* rep, const double p1[3], const double p2[3])
{
  if (!rep)
  {
    return -1;
  }
  // VTK's SetPoint*DisplayPosition takes double[3] (non-const), so copy the
  // const caller data into local writable arrays.
  double d1[3] = { p1[0], p1[1], p1[2] };
  double d2[3] = { p2[0], p2[1], p2[2] };

  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer)
  {
    rep->SetRenderer(renderer);
    if (rep->GetPoint1Representation())
    {
      rep->GetPoint1Representation()->SetRenderer(renderer);
    }
    if (rep->GetPoint2Representation())
    {
      rep->GetPoint2Representation()->SetRenderer(renderer);
    }
    // SetRenderer does NOT add the prop to the renderer; do it explicitly,
    // otherwise the line is never rendered.
    renderer->AddViewProp(rep);
  }
  rep->SetPoint1DisplayPosition(d1);
  rep->SetPoint2DisplayPosition(d2);
  this->SyncHandlesFromWorld(rep);
  this->Representations.push_back(rep);
  const int index = static_cast<int>(this->Representations.size()) - 1;
  // Stagger labels so they don't pile up when endpoints are close together.
  const double positions[5] = { 0.95, 0.75, 0.55, 0.35, 0.15 };
  rep->SetLabelPosition(positions[index % 5]);
  rep->BuildRepresentation();
  rep->VisibilityOn();
  return index;
}

void vtkLengthMeasureWidget::SyncHandlesFromWorld(vtkLengthMeasureRepresentation* rep)
{
  if (!rep)
  {
    return;
  }

  // Do NOT convert world -> display -> world here. That round trip can change
  // the stored world coordinates when the camera zoom changes, which makes the
  // measured length vary with zoom. Re-assert the existing world positions and
  // let the handle rebuild its display cache from them.
  double world[3] = { 0.0, 0.0, 0.0 };

  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetPoint1Representation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetPoint2Representation());

  if (h1)
  {
    rep->GetPoint1WorldPosition(world);
    h1->SetWorldPosition(world);
    h1->BuildRepresentation();
  }

  if (h2)
  {
    rep->GetPoint2WorldPosition(world);
    h2->SetWorldPosition(world);
    h2->BuildRepresentation();
  }
}

void vtkLengthMeasureWidget::RemoveLine(int index)
{
  if (index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    return;
  }
  vtkLengthMeasureRepresentation* rep = this->Representations[static_cast<std::size_t>(index)];
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer)
  {
    renderer->RemoveViewProp(rep);
  }
  rep->VisibilityOff();
  if (this->ActiveRepresentation.GetPointer() == rep)
  {
    this->ActiveRepresentation = nullptr;
  }
  if (this->SelectedRepresentation.GetPointer() == rep)
  {
    this->SelectedRepresentation = nullptr;
  }
  this->Representations.erase(
    this->Representations.begin() + static_cast<std::ptrdiff_t>(index));
}

void vtkLengthMeasureWidget::SetUnitScale(double scale)
{
  this->UnitScale = scale;
  for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetScale(scale);
    rep->BuildRepresentation();
  }
}

void vtkLengthMeasureWidget::SetUnitName(const std::string& name)
{
  this->UnitName = name;
  for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetLabelFormat(("%.2f " + name).c_str());
    rep->SetAutoUnitDisplay(name == "cm");
    rep->BuildRepresentation();
  }
}

void vtkLengthMeasureWidget::SetNormalColor(double r, double g, double b)
{
  this->NormalColor[0] = r;
  this->NormalColor[1] = g;
  this->NormalColor[2] = b;
  for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetNormalColor(r, g, b);
  }
}

void vtkLengthMeasureWidget::SetHighlightColor(double r, double g, double b)
{
  this->HighlightColor[0] = r;
  this->HighlightColor[1] = g;
  this->HighlightColor[2] = b;
  for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetHighlightColor(r, g, b);
  }
}

void vtkLengthMeasureWidget::SetEndpointColor(double r, double g, double b)
{
  this->EndpointColor[0] = r;
  this->EndpointColor[1] = g;
  this->EndpointColor[2] = b;
  for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetEndpointColor(r, g, b);
  }
}

int vtkLengthMeasureWidget::AddMeasurement(const double p1[3], const double p2[3])
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (!renderer)
  {
    return -1;
  }
  vtkLengthMeasureRepresentation* rep = vtkLengthMeasureRepresentation::New();
  this->ConfigureRepresentation(rep);

  double d1[3] = { 0.0, 0.0, 0.0 };
  double d2[3] = { 0.0, 0.0, 0.0 };
  renderer->SetWorldPoint(p1[0], p1[1], p1[2], 1.0);
  renderer->WorldToDisplay();
  renderer->GetDisplayPoint(d1);
  d1[2] = 0.0;
  renderer->SetWorldPoint(p2[0], p2[1], p2[2], 1.0);
  renderer->WorldToDisplay();
  renderer->GetDisplayPoint(d2);
  d2[2] = 0.0;

  const int index = this->AddLine(rep, d1, d2);
  rep->Delete();
  if (index >= 0)
  {
    this->Notify(index);
    if (renderer->GetRenderWindow())
    {
      renderer->GetRenderWindow()->Render();
    }
  }
  return index;
}

void vtkLengthMeasureWidget::ClearMeasurements()
{
  while (!this->Representations.empty())
  {
    this->RemoveLine(static_cast<int>(this->Representations.size()) - 1);
  }
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer && renderer->GetRenderWindow())
  {
    renderer->GetRenderWindow()->Render();
  }
}

int vtkLengthMeasureWidget::GetSelectedMeasurement() const
{
  for (std::size_t i = 0; i < this->Representations.size(); ++i)
  {
    if (this->Representations[i].GetPointer() == this->SelectedRepresentation.GetPointer())
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

void vtkLengthMeasureWidget::SetSelectedMeasurement(int index)
{
  if (index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    this->SelectedRepresentation = nullptr;
  }
  else
  {
    this->SelectedRepresentation = this->Representations[static_cast<std::size_t>(index)];
  }
  this->ApplySelectionColors();
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer && renderer->GetRenderWindow())
  {
    renderer->GetRenderWindow()->Render();
  }
}

bool vtkLengthMeasureWidget::DeleteSelectedMeasurement()
{
  const int index = this->GetSelectedMeasurement();
  if (index < 0)
  {
    return false;
  }
  this->RemoveLine(index);
  this->ApplySelectionColors();
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer && renderer->GetRenderWindow())
  {
    renderer->GetRenderWindow()->Render();
  }
  return true;
}

void vtkLengthMeasureWidget::DeleteAllMeasurements()
{
  // ClearMeasurements() removes every representation from the renderer and
  // RemoveLine() clears ActiveRepresentation/SelectedRepresentation as needed.
  this->ClearMeasurements();
}

void vtkLengthMeasureWidget::ClearSelection()
{
  if (!this->SelectedRepresentation)
  {
    return;
  }
  this->SelectedRepresentation = nullptr;
  this->ApplySelectionColors();
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer && renderer->GetRenderWindow())
  {
    renderer->GetRenderWindow()->Render();
  }
}

void vtkLengthMeasureWidget::SetDistanceChangedCallback(DistanceChangedCallback callback)
{
  this->Callback = std::move(callback);
}

vtkRenderer* vtkLengthMeasureWidget::GetMeasurementRenderer() const
{
  // After SetEnabled(0), vtkAbstractWidget clears CurrentRenderer. Measurement
  // props may still be displayed, so use SavedRenderer for cleanup/rendering.
  return this->CurrentRenderer ? this->CurrentRenderer : this->SavedRenderer.GetPointer();
}

void vtkLengthMeasureWidget::ReleaseCameraObserver()
{
  if (this->ObservedCamera && this->CameraObserverTag)
  {
    this->ObservedCamera->RemoveObserver(this->CameraObserverTag);
    this->CameraObserverTag = 0;
  }
  this->ObservedCamera = nullptr;
}

void vtkLengthMeasureWidget::UpdateCameraObserver()
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  vtkCamera* camera = renderer ? renderer->GetActiveCamera() : nullptr;
  if (camera == this->ObservedCamera.GetPointer())
  {
    return;
  }

  this->ReleaseCameraObserver();
  this->ObservedCamera = camera;
  if (this->ObservedCamera)
  {
    this->CameraObserverTag =
      this->ObservedCamera->AddObserver(vtkCommand::ModifiedEvent, this->CameraCallback);
  }
}

void vtkLengthMeasureWidget::SyncAllRepresentationsToCamera()
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (!renderer)
  {
    return;
  }

  for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
  {
    if (!rep)
    {
      continue;
    }

    // Re-adding the prop forces VTK 2D actors to rebuild their device
    // coordinates for the current camera (pan/zoom/flip/rotate).
    renderer->RemoveViewProp(rep);

    rep->SetRenderer(renderer);
    if (rep->GetPoint1Representation())
    {
      rep->GetPoint1Representation()->SetRenderer(renderer);
    }
    if (rep->GetPoint2Representation())
    {
      rep->GetPoint2Representation()->SetRenderer(renderer);
    }

    vtkAxisActor2D* axis = rep->GetAxis();
    if (axis)
    {
      if (axis->GetPoint1Coordinate())
      {
        axis->GetPoint1Coordinate()->Modified();
      }
      if (axis->GetPoint2Coordinate())
      {
        axis->GetPoint2Coordinate()->Modified();
      }
      axis->Modified();
    }

    rep->BuildRepresentation();
    this->SyncHandlesFromWorld(rep);
    rep->BuildRepresentation();

    renderer->AddViewProp(rep);
  }
}

void vtkLengthMeasureWidget::OnCameraModified(
  vtkObject*, unsigned long, void* clientData, void*)
{
  vtkLengthMeasureWidget* self = static_cast<vtkLengthMeasureWidget*>(clientData);
  if (self && !self->SyncingToCamera)
  {
    self->SyncToCamera();
  }
}

void vtkLengthMeasureWidget::SyncToCamera()
{
  if (this->SyncingToCamera)
  {
    return;
  }
  this->SyncingToCamera = true;

  this->UpdateCameraObserver();
  this->SyncAllRepresentationsToCamera();

  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer && renderer->GetRenderWindow())
  {
    renderer->GetRenderWindow()->Render();
  }

  this->SyncingToCamera = false;
}

void vtkLengthMeasureWidget::Notify(int index)
{
  if (!this->Callback || index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    return;
  }
  vtkLengthMeasureRepresentation* rep = this->Representations[static_cast<std::size_t>(index)];
  double p1[3] = { 0.0, 0.0, 0.0 };
  double p2[3] = { 0.0, 0.0, 0.0 };
  rep->GetPoint1WorldPosition(p1);
  rep->GetPoint2WorldPosition(p2);
  const double distance = std::sqrt(vtkMath::Distance2BetweenPoints(p1, p2));
  this->Callback(index, distance, distance * this->UnitScale);
}

void vtkLengthMeasureWidget::ApplyHover(int x, int y)
{
  vtkLengthMeasureRepresentation* hovered = nullptr;
  int state = vtkDistanceRepresentation::Outside;
  for (auto it = this->Representations.rbegin(); it != this->Representations.rend(); ++it)
  {
    const int current = (*it)->ComputeInteractionState(x, y);
    if (current != vtkDistanceRepresentation::Outside)
    {
      hovered = *it;
      state = current;
      break;
    }
  }
  for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
  {
    const bool same = (rep.GetPointer() == hovered);
    const bool selected = (rep.GetPointer() == this->SelectedRepresentation.GetPointer());
    rep->ApplyColors(same && state == vtkLengthMeasureRepresentation::NearLine,
      same && state == vtkDistanceRepresentation::NearP1,
      same && state == vtkDistanceRepresentation::NearP2,
      selected);
  }
}

void vtkLengthMeasureWidget::ApplySelectionColors()
{
  for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
  {
    const bool selected = (rep.GetPointer() == this->SelectedRepresentation.GetPointer());
    rep->ApplyColors(false, false, false, selected);
  }
}

void vtkLengthMeasureWidget::SetEnabled(int enabling)
{
  if (enabling)
  {
    if (this->Enabled)
    {
      return;
    }
    if (!this->Interactor)
    {
      vtkErrorMacro(<< "The interactor must be set prior to enabling the widget");
      return;
    }
    // Restore the renderer that the base class cleared on the last disable.
    if (!this->CurrentRenderer && this->SavedRenderer)
    {
      this->SetCurrentRenderer(this->SavedRenderer.GetPointer());
    }
    this->CreateDefaultRepresentation();
    this->Superclass::SetEnabled(enabling);
    if (!this->Enabled)
    {
      return;
    }
    for (vtkSmartPointer<vtkLengthMeasureRepresentation>& rep : this->Representations)
    {
      if (rep.GetPointer() == this->WidgetRep)
      {
        continue;
      }
      rep->SetRenderer(this->CurrentRenderer);
      if (rep->GetPoint1Representation())
      {
        rep->GetPoint1Representation()->SetRenderer(this->CurrentRenderer);
      }
      if (rep->GetPoint2Representation())
      {
        rep->GetPoint2Representation()->SetRenderer(this->CurrentRenderer);
      }
      rep->BuildRepresentation();
      rep->VisibilityOn();
    }
    this->UpdateCameraObserver();
    this->SyncAllRepresentationsToCamera();
    this->WidgetState = Manipulate;
  }
  else
  {
    if (!this->Enabled)
    {
      return;
    }
    // The base class clears CurrentRenderer; save it so re-enabling works
    // even when the mouse is over a Qt button rather than the render window.
    this->SavedRenderer = this->CurrentRenderer;
    // Keep following camera changes even while disabled, because drawn lines
    // remain visible in normal interaction mode.
    this->UpdateCameraObserver();

    // Leaving measurement mode clears selection/hover state. Drawn lines stay
    // visible, but they must return to the normal green color.
    this->SelectedRepresentation = nullptr;
    this->ActiveRepresentation = nullptr;
    this->ApplySelectionColors();

    // Keep the drawn lines visible; only stop responding to interaction.
    this->Superclass::SetEnabled(enabling);

    vtkRenderer* renderer = this->GetMeasurementRenderer();
    if (renderer && renderer->GetRenderWindow())
    {
      renderer->GetRenderWindow()->Render();
    }
  }
}

void vtkLengthMeasureWidget::AddPointAction(vtkAbstractWidget* w)
{
  vtkLengthMeasureWidget* self = vtkLengthMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor || !self->CurrentRenderer)
  {
    return;
  }
  const int x = self->Interactor->GetEventPosition()[0];
  const int y = self->Interactor->GetEventPosition()[1];

  vtkLengthMeasureRepresentation* hit = nullptr;
  int hitState = vtkDistanceRepresentation::Outside;
  for (auto it = self->Representations.rbegin(); it != self->Representations.rend(); ++it)
  {
    const int state = (*it)->ComputeInteractionState(x, y);
    if (state != vtkDistanceRepresentation::Outside)
    {
      hit = *it;
      hitState = state;
      break;
    }
  }

  if (hit)
  {
    self->ActiveRepresentation = hit;
    self->SelectedRepresentation = hit;
    if (hitState == vtkLengthMeasureRepresentation::NearLine)
    {
      hit->GetPoint1DisplayPosition(self->OrigD1);
      hit->GetPoint2DisplayPosition(self->OrigD2);
      self->DragStartDisplay[0] = static_cast<double>(x);
      self->DragStartDisplay[1] = static_cast<double>(y);
      self->DragMode = 3;
    }
    else
    {
      self->DragMode = (hitState == vtkDistanceRepresentation::NearP1) ? 1 : 2;
    }
    self->WidgetState = Manipulate;
    self->ApplyHover(x, y);
  }
  else
  {
    vtkLengthMeasureRepresentation* rep = vtkLengthMeasureRepresentation::New();
    self->ConfigureRepresentation(rep);
    double position[3] = { static_cast<double>(x), static_cast<double>(y), 0.0 };
    const int index = self->AddLine(rep, position, position);
    rep->Delete();
    if (index < 0)
    {
      return;
    }
    self->ActiveRepresentation = self->Representations[static_cast<std::size_t>(index)];
    // A freshly drawn line must be normal (green). Selection is only set when
    // the user clicks an existing line/endpoint.
    self->SelectedRepresentation = nullptr;
    self->ApplySelectionColors();
    self->WidgetState = Define;
    self->DragMode = 0;
  }

  self->GrabFocus(self->EventCallbackCommand);
  self->EventCallbackCommand->SetAbortFlag(1);
  if (self->Interactor->GetRenderWindow())
  {
    self->Interactor->Render();
  }
}

void vtkLengthMeasureWidget::MoveAction(vtkAbstractWidget* w)
{
  vtkLengthMeasureWidget* self = vtkLengthMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor || !self->CurrentRenderer)
  {
    return;
  }
  const int x = self->Interactor->GetEventPosition()[0];
  const int y = self->Interactor->GetEventPosition()[1];

  if (self->WidgetState == Define || (self->WidgetState == Manipulate && self->DragMode != 0))
  {
    vtkLengthMeasureRepresentation* rep = self->ActiveRepresentation;
    if (!rep)
    {
      return;
    }
    double position[3] = { static_cast<double>(x), static_cast<double>(y), 0.0 };
    if (self->WidgetState == Define)
    {
      rep->SetPoint2DisplayPosition(position);
    }
    else if (self->DragMode == 1)
    {
      rep->SetPoint1DisplayPosition(position);
    }
    else if (self->DragMode == 2)
    {
      rep->SetPoint2DisplayPosition(position);
    }
    else
    {
      const double dx = static_cast<double>(x) - self->DragStartDisplay[0];
      const double dy = static_cast<double>(y) - self->DragStartDisplay[1];
      double p1[3] = { self->OrigD1[0] + dx, self->OrigD1[1] + dy, 0.0 };
      double p2[3] = { self->OrigD2[0] + dx, self->OrigD2[1] + dy, 0.0 };
      rep->SetPoint1DisplayPosition(p1);
      rep->SetPoint2DisplayPosition(p2);
    }

    // Keep handle glyphs at the validated world positions of the axis.
    self->SyncHandlesFromWorld(rep);
    rep->BuildRepresentation();

    for (std::size_t i = 0; i < self->Representations.size(); ++i)
    {
      if (self->Representations[i].GetPointer() == rep)
      {
        self->Notify(static_cast<int>(i));
        break;
      }
    }
    self->EventCallbackCommand->SetAbortFlag(1);
  }
  else
  {
    // Hover only: do not abort, so the interactor style stays responsive.
    self->ApplyHover(x, y);
  }

  if (self->Interactor->GetRenderWindow())
  {
    self->Interactor->Render();
  }
}

void vtkLengthMeasureWidget::EndSelectAction(vtkAbstractWidget* w)
{
  vtkLengthMeasureWidget* self = vtkLengthMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor)
  {
    return;
  }

  if (self->WidgetState == Define && self->ActiveRepresentation)
  {
    vtkLengthMeasureRepresentation* rep = self->ActiveRepresentation;
    double p1[3] = { 0.0, 0.0, 0.0 };
    double p2[3] = { 0.0, 0.0, 0.0 };
    rep->GetPoint1DisplayPosition(p1);
    rep->GetPoint2DisplayPosition(p2);
    const double dx = p2[0] - p1[0];
    const double dy = p2[1] - p1[1];
    if (dx * dx + dy * dy < 16.0)
    {
      // Too short: discard this measurement.
      for (std::size_t i = 0; i < self->Representations.size(); ++i)
      {
        if (self->Representations[i].GetPointer() == rep)
        {
          self->RemoveLine(static_cast<int>(i));
          break;
        }
      }
    }
    else
    {
      for (std::size_t i = 0; i < self->Representations.size(); ++i)
      {
        if (self->Representations[i].GetPointer() == rep)
        {
          self->Notify(static_cast<int>(i));
          break;
        }
      }
    }
  }

  self->WidgetState = Manipulate;
  self->DragMode = 0;
  self->ActiveRepresentation = nullptr;

  self->ReleaseFocus();
  self->EventCallbackCommand->SetAbortFlag(1);

  if (self->Interactor)
  {
    const int x = self->Interactor->GetEventPosition()[0];
    const int y = self->Interactor->GetEventPosition()[1];
    self->ApplyHover(x, y);
    if (self->Interactor->GetRenderWindow())
    {
      self->Interactor->Render();
    }
  }
}

void vtkLengthMeasureWidget::PrintSelf(ostream& os, vtkIndent indent)
{
  this->Superclass::PrintSelf(os, indent);
  os << indent << "Number of measurements: " << this->Representations.size() << "\n";
  os << indent << "Unit scale: " << this->UnitScale << "\n";
  os << indent << "Unit name: " << this->UnitName << "\n";
}

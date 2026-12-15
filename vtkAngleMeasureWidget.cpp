#include "vtkAngleMeasureWidget.h"
#include "vtkAngleMeasureRepresentation.h"

#include <vtkAngleRepresentation.h>
#include <vtkBoundedPlanePointPlacer.h>
#include <vtkCallbackCommand.h>
#include <vtkCamera.h>
#include <vtkCommand.h>
#include <vtkCursor2D.h>
#include <vtkFocalPlanePointPlacer.h>
#include <vtkImageActor.h>
#include <vtkImageData.h>
#include <vtkLeaderActor2D.h>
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
#include <utility>

vtkStandardNewMacro(vtkAngleMeasureWidget);

namespace
{
void ApplyTouchHandleStyle(vtkPointHandleRepresentation2D* handle)
{
  if (!handle)
  {
    return;
  }

  // Moderate visible cross for touch screens; keep the pick tolerance larger
  // than the glyph so it stays easy to press.
  vtkNew<vtkCursor2D> cursor;
  cursor->AllOff();
  cursor->AxesOn();
  cursor->PointOn();
  cursor->SetModelBounds(-9.0, 9.0, -9.0, 9.0, 0.0, 0.0);
  cursor->SetRadius(0.75);
  cursor->Update();
  handle->SetCursorShape(cursor->GetOutput());
  handle->SetTolerance(24);
  handle->GetProperty()->SetLineWidth(3.0);
  handle->GetSelectedProperty()->SetLineWidth(3.0);
}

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

vtkAngleMeasureWidget::vtkAngleMeasureWidget()
{
  this->CameraCallback = vtkSmartPointer<vtkCallbackCommand>::New();
  this->CameraCallback->SetClientData(this);
  this->CameraCallback->SetCallback(&vtkAngleMeasureWidget::OnCameraModified);

  this->ManagesCursorOff();
  this->CallbackMapper->SetCallbackMethod(vtkCommand::LeftButtonPressEvent,
    vtkWidgetEvent::AddPoint, this, vtkAngleMeasureWidget::AddPointAction);
  this->CallbackMapper->SetCallbackMethod(
    vtkCommand::MouseMoveEvent, vtkWidgetEvent::Move, this, vtkAngleMeasureWidget::MoveAction);
  this->CallbackMapper->SetCallbackMethod(vtkCommand::LeftButtonReleaseEvent,
    vtkWidgetEvent::EndSelect, this, vtkAngleMeasureWidget::EndSelectAction);
}

vtkAngleMeasureWidget::~vtkAngleMeasureWidget()
{
  this->ReleaseCameraObserver();
  while (!this->Representations.empty())
  {
    this->RemoveAngle(static_cast<int>(this->Representations.size()) - 1);
  }
}

void vtkAngleMeasureWidget::CreateDefaultRepresentation()
{
  if (!this->WidgetRep)
  {
    vtkAngleMeasureRepresentation* rep = vtkAngleMeasureRepresentation::New();
    this->ConfigureRepresentation(rep);
    this->SetWidgetRepresentation(rep);
    rep->VisibilityOff();
    rep->Delete();
  }
}

vtkAngleMeasureRepresentation* vtkAngleMeasureWidget::GetRepresentation(int index)
{
  if (index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    return nullptr;
  }
  return this->Representations[static_cast<std::size_t>(index)];
}

void vtkAngleMeasureWidget::ConfigureRepresentation(vtkAngleMeasureRepresentation* rep)
{
  if (!rep)
  {
    return;
  }

  rep->InstantiateHandleRepresentation();
  // UTF-8 degree sign: "°". Use escapes to avoid source-encoding issues.
  // Angle text is rendered by vtkAngleMeasureRepresentation's own text actor.
  // Keep the VTK arc label empty to avoid duplicate labels.
  rep->SetLabelFormat("");
  rep->SetNormalColor(this->NormalColor[0], this->NormalColor[1], this->NormalColor[2]);
  rep->SetHighlightColor(this->HighlightColor[0], this->HighlightColor[1], this->HighlightColor[2]);
  rep->SetEndpointColor(this->EndpointColor[0], this->EndpointColor[1], this->EndpointColor[2]);

  vtkSmartPointer<vtkPointPlacer> placer;
  vtkImageActor* imageActor = FindImageActor(this->GetMeasurementRenderer());
  vtkImageData* imageData = imageActor ? imageActor->GetInput() : nullptr;
  if (imageData)
  {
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
    placer = planePlacer;
  }
  else
  {
    vtkNew<vtkFocalPlanePointPlacer> focalPlacer;
    placer = focalPlacer;
  }

  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetPoint2Representation());

  if (h1)
  {
    h1->SetPointPlacer(placer);
    ApplyTouchHandleStyle(h1);
    h1->GetProperty()->SetColor(this->EndpointColor);
    h1->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  if (hc)
  {
    hc->SetPointPlacer(placer);
    ApplyTouchHandleStyle(hc);
    hc->GetProperty()->SetColor(this->EndpointColor);
    hc->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  if (h2)
  {
    h2->SetPointPlacer(placer);
    ApplyTouchHandleStyle(h2);
    h2->GetProperty()->SetColor(this->EndpointColor);
    h2->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
}

int vtkAngleMeasureWidget::AddAngle(vtkAngleMeasureRepresentation* rep, const double p1[3],
  const double center[3], const double p2[3])
{
  if (!rep)
  {
    return -1;
  }

  double d1[3] = { p1[0], p1[1], p1[2] };
  double dc[3] = { center[0], center[1], center[2] };
  double d2[3] = { p2[0], p2[1], p2[2] };

  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer)
  {
    rep->SetRenderer(renderer);
    if (rep->GetPoint1Representation())
    {
      rep->GetPoint1Representation()->SetRenderer(renderer);
    }
    if (rep->GetCenterRepresentation())
    {
      rep->GetCenterRepresentation()->SetRenderer(renderer);
    }
    if (rep->GetPoint2Representation())
    {
      rep->GetPoint2Representation()->SetRenderer(renderer);
    }
    renderer->AddViewProp(rep);
  }

  rep->SetPoint1DisplayPosition(d1);
  rep->SetCenterDisplayPosition(dc);
  rep->SetPoint2DisplayPosition(d2);
  this->SyncHandlesFromWorld(rep);
  this->Representations.push_back(rep);
  rep->BuildRepresentation();
  rep->VisibilityOn();
  return static_cast<int>(this->Representations.size()) - 1;
}

void vtkAngleMeasureWidget::SyncHandlesFromWorld(vtkAngleMeasureRepresentation* rep)
{
  if (!rep)
  {
    return;
  }

  // World positions stay authoritative; only rebuild handle display caches.
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(rep->GetPoint2Representation());

  double world[3] = { 0.0, 0.0, 0.0 };
  if (h1)
  {
    rep->GetPoint1WorldPosition(world);
    h1->SetWorldPosition(world);
    h1->BuildRepresentation();
  }
  if (hc)
  {
    rep->GetCenterWorldPosition(world);
    hc->SetWorldPosition(world);
    hc->BuildRepresentation();
  }
  if (h2)
  {
    rep->GetPoint2WorldPosition(world);
    h2->SetWorldPosition(world);
    h2->BuildRepresentation();
  }
}

void vtkAngleMeasureWidget::RemoveAngle(int index)
{
  if (index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    return;
  }

  vtkAngleMeasureRepresentation* rep = this->Representations[static_cast<std::size_t>(index)];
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

void vtkAngleMeasureWidget::SetNormalColor(double r, double g, double b)
{
  this->NormalColor[0] = r;
  this->NormalColor[1] = g;
  this->NormalColor[2] = b;
  for (vtkSmartPointer<vtkAngleMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetNormalColor(r, g, b);
  }
}

void vtkAngleMeasureWidget::SetHighlightColor(double r, double g, double b)
{
  this->HighlightColor[0] = r;
  this->HighlightColor[1] = g;
  this->HighlightColor[2] = b;
  for (vtkSmartPointer<vtkAngleMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetHighlightColor(r, g, b);
  }
}

void vtkAngleMeasureWidget::SetEndpointColor(double r, double g, double b)
{
  this->EndpointColor[0] = r;
  this->EndpointColor[1] = g;
  this->EndpointColor[2] = b;
  for (vtkSmartPointer<vtkAngleMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetEndpointColor(r, g, b);
  }
}

int vtkAngleMeasureWidget::AddMeasurement(
  const double p1[3], const double center[3], const double p2[3])
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (!renderer)
  {
    return -1;
  }

  vtkAngleMeasureRepresentation* rep = vtkAngleMeasureRepresentation::New();
  this->ConfigureRepresentation(rep);

  double d1[3] = { 0.0, 0.0, 0.0 };
  double dc[3] = { 0.0, 0.0, 0.0 };
  double d2[3] = { 0.0, 0.0, 0.0 };

  renderer->SetWorldPoint(p1[0], p1[1], p1[2], 1.0);
  renderer->WorldToDisplay();
  renderer->GetDisplayPoint(d1);
  d1[2] = 0.0;

  renderer->SetWorldPoint(center[0], center[1], center[2], 1.0);
  renderer->WorldToDisplay();
  renderer->GetDisplayPoint(dc);
  dc[2] = 0.0;

  renderer->SetWorldPoint(p2[0], p2[1], p2[2], 1.0);
  renderer->WorldToDisplay();
  renderer->GetDisplayPoint(d2);
  d2[2] = 0.0;

  const int index = this->AddAngle(rep, d1, dc, d2);
  rep->Delete();
  if (index >= 0)
  {
    this->Notify(index);
    this->RenderCurrentWindow();
  }
  return index;
}

void vtkAngleMeasureWidget::ClearMeasurements()
{
  while (!this->Representations.empty())
  {
    this->RemoveAngle(static_cast<int>(this->Representations.size()) - 1);
  }
  this->RenderCurrentWindow();
}

int vtkAngleMeasureWidget::GetSelectedMeasurement() const
{
  return this->GetRepresentationIndex(this->SelectedRepresentation);
}

void vtkAngleMeasureWidget::SetSelectedMeasurement(int index)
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
  this->RenderCurrentWindow();
}

bool vtkAngleMeasureWidget::DeleteSelectedMeasurement()
{
  const int index = this->GetSelectedMeasurement();
  if (index < 0)
  {
    return false;
  }
  this->RemoveAngle(index);
  this->ApplySelectionColors();
  this->RenderCurrentWindow();
  return true;
}

void vtkAngleMeasureWidget::DeleteAllMeasurements()
{
  this->ClearMeasurements();
}

void vtkAngleMeasureWidget::ClearSelection()
{
  this->SetSelectedMeasurement(-1);
}

void vtkAngleMeasureWidget::SetAngleChangedCallback(AngleChangedCallback callback)
{
  this->Callback = std::move(callback);
}

vtkRenderer* vtkAngleMeasureWidget::GetMeasurementRenderer() const
{
  return this->CurrentRenderer ? this->CurrentRenderer : this->SavedRenderer.GetPointer();
}

void vtkAngleMeasureWidget::RenderCurrentWindow()
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer && renderer->GetRenderWindow())
  {
    renderer->GetRenderWindow()->Render();
  }
}

int vtkAngleMeasureWidget::GetRepresentationIndex(vtkAngleMeasureRepresentation* rep) const
{
  if (!rep)
  {
    return -1;
  }
  for (std::size_t i = 0; i < this->Representations.size(); ++i)
  {
    if (this->Representations[i].GetPointer() == rep)
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

void vtkAngleMeasureWidget::Notify(int index)
{
  if (!this->Callback || index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    return;
  }
  vtkAngleMeasureRepresentation* rep = this->Representations[static_cast<std::size_t>(index)];
  rep->BuildRepresentation();
  this->Callback(index, rep->GetAngle());
}

void vtkAngleMeasureWidget::ApplyHover(int x, int y)
{
  vtkAngleMeasureRepresentation* hovered = nullptr;
  int state = vtkAngleRepresentation::Outside;
  for (auto it = this->Representations.rbegin(); it != this->Representations.rend(); ++it)
  {
    const int current = (*it)->ComputeInteractionState(x, y);
    if (current != vtkAngleRepresentation::Outside)
    {
      hovered = *it;
      state = current;
      break;
    }
  }

  for (vtkSmartPointer<vtkAngleMeasureRepresentation>& rep : this->Representations)
  {
    const bool same = (rep.GetPointer() == hovered);
    const bool selected = (rep.GetPointer() == this->SelectedRepresentation.GetPointer());
    rep->ApplyColors(same && state == vtkAngleMeasureRepresentation::NearRay1,
      same && state == vtkAngleMeasureRepresentation::NearRay2, false,
      same && state == vtkAngleRepresentation::NearP1,
      same && state == vtkAngleRepresentation::NearCenter,
      same && state == vtkAngleRepresentation::NearP2, selected);
  }
}

void vtkAngleMeasureWidget::ApplySelectionColors()
{
  for (vtkSmartPointer<vtkAngleMeasureRepresentation>& rep : this->Representations)
  {
    const bool selected = (rep.GetPointer() == this->SelectedRepresentation.GetPointer());
    rep->ApplyColors(false, false, false, false, false, false, selected);
  }
}

void vtkAngleMeasureWidget::ReleaseCameraObserver()
{
  if (this->ObservedCamera && this->CameraObserverTag)
  {
    this->ObservedCamera->RemoveObserver(this->CameraObserverTag);
    this->CameraObserverTag = 0;
  }
  this->ObservedCamera = nullptr;
}

void vtkAngleMeasureWidget::UpdateCameraObserver()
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

void vtkAngleMeasureWidget::SyncAllRepresentationsToCamera()
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (!renderer)
  {
    return;
  }

  for (vtkSmartPointer<vtkAngleMeasureRepresentation>& rep : this->Representations)
  {
    if (!rep)
    {
      continue;
    }

    renderer->RemoveViewProp(rep);

    rep->SetRenderer(renderer);
    if (rep->GetPoint1Representation())
    {
      rep->GetPoint1Representation()->SetRenderer(renderer);
    }
    if (rep->GetCenterRepresentation())
    {
      rep->GetCenterRepresentation()->SetRenderer(renderer);
    }
    if (rep->GetPoint2Representation())
    {
      rep->GetPoint2Representation()->SetRenderer(renderer);
    }

    vtkLeaderActor2D* ray1 = rep->GetRay1();
    vtkLeaderActor2D* ray2 = rep->GetRay2();
    vtkLeaderActor2D* arc = rep->GetArc();
    if (ray1 && ray1->GetPositionCoordinate())
    {
      ray1->GetPositionCoordinate()->Modified();
    }
    if (ray1 && ray1->GetPosition2Coordinate())
    {
      ray1->GetPosition2Coordinate()->Modified();
    }
    if (ray2 && ray2->GetPositionCoordinate())
    {
      ray2->GetPositionCoordinate()->Modified();
    }
    if (ray2 && ray2->GetPosition2Coordinate())
    {
      ray2->GetPosition2Coordinate()->Modified();
    }
    if (arc && arc->GetPositionCoordinate())
    {
      arc->GetPositionCoordinate()->Modified();
    }
    if (arc && arc->GetPosition2Coordinate())
    {
      arc->GetPosition2Coordinate()->Modified();
    }

    rep->BuildRepresentation();
    this->SyncHandlesFromWorld(rep);
    rep->BuildRepresentation();

    renderer->AddViewProp(rep);
  }
}

void vtkAngleMeasureWidget::OnCameraModified(
  vtkObject*, unsigned long, void* clientData, void*)
{
  vtkAngleMeasureWidget* self = static_cast<vtkAngleMeasureWidget*>(clientData);
  if (self && !self->SyncingToCamera)
  {
    self->SyncToCamera();
  }
}

void vtkAngleMeasureWidget::SyncToCamera()
{
  if (this->SyncingToCamera)
  {
    return;
  }
  this->SyncingToCamera = true;

  this->UpdateCameraObserver();
  this->SyncAllRepresentationsToCamera();
  this->RenderCurrentWindow();

  this->SyncingToCamera = false;
}

void vtkAngleMeasureWidget::SetEnabled(int enabling)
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

    vtkRenderer* renderer = this->GetMeasurementRenderer();
    for (vtkSmartPointer<vtkAngleMeasureRepresentation>& rep : this->Representations)
    {
      if (!renderer)
      {
        continue;
      }
      rep->SetRenderer(renderer);
      if (rep->GetPoint1Representation())
      {
        rep->GetPoint1Representation()->SetRenderer(renderer);
      }
      if (rep->GetCenterRepresentation())
      {
        rep->GetCenterRepresentation()->SetRenderer(renderer);
      }
      if (rep->GetPoint2Representation())
      {
        rep->GetPoint2Representation()->SetRenderer(renderer);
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

    this->SavedRenderer = this->CurrentRenderer;
    this->UpdateCameraObserver();

    this->SelectedRepresentation = nullptr;
    this->ActiveRepresentation = nullptr;
    this->ApplySelectionColors();

    this->Superclass::SetEnabled(enabling);
    this->RenderCurrentWindow();
  }
}

void vtkAngleMeasureWidget::AddPointAction(vtkAbstractWidget* w)
{
  vtkAngleMeasureWidget* self = vtkAngleMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor || !self->CurrentRenderer)
  {
    return;
  }

  const int x = self->Interactor->GetEventPosition()[0];
  const int y = self->Interactor->GetEventPosition()[1];
  double pos[3] = { static_cast<double>(x), static_cast<double>(y), 0.0 };

  // Second arm: this press fixes Point2 and completes the angle.
  if (self->WidgetState == DefineSecondArm && self->ActiveRepresentation)
  {
    vtkAngleMeasureRepresentation* rep = self->ActiveRepresentation;
    rep->SetPoint2DisplayPosition(pos);
    self->SyncHandlesFromWorld(rep);
    rep->BuildRepresentation();

    double c[3] = { 0.0, 0.0, 0.0 };
    double p2[3] = { 0.0, 0.0, 0.0 };
    rep->GetCenterDisplayPosition(c);
    rep->GetPoint2DisplayPosition(p2);
    const double dx = p2[0] - c[0];
    const double dy = p2[1] - c[1];
    const int index = self->GetRepresentationIndex(rep);
    if (dx * dx + dy * dy < 16.0)
    {
      self->RemoveAngle(index);
    }
    else
    {
      self->Notify(index);
    }

    self->WidgetState = Manipulate;
    self->DragMode = 0;
    self->ActiveRepresentation = nullptr;
    self->ReleaseFocus();
    self->EventCallbackCommand->SetAbortFlag(1);
    self->Interactor->Render();
    return;
  }

  if (self->WidgetState != Manipulate)
  {
    self->EventCallbackCommand->SetAbortFlag(1);
    return;
  }

  vtkAngleMeasureRepresentation* hit = nullptr;
  int hitState = vtkAngleRepresentation::Outside;
  for (auto it = self->Representations.rbegin(); it != self->Representations.rend(); ++it)
  {
    const int state = (*it)->ComputeInteractionState(x, y);
    if (state != vtkAngleRepresentation::Outside)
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
    if (hitState == vtkAngleRepresentation::NearP1)
    {
      self->DragMode = 1;
    }
    else if (hitState == vtkAngleRepresentation::NearCenter)
    {
      self->DragMode = 2;
    }
    else if (hitState == vtkAngleRepresentation::NearP2)
    {
      self->DragMode = 3;
    }
    else
    {
      self->DragMode = 4;
      hit->GetPoint1DisplayPosition(self->OrigP1);
      hit->GetCenterDisplayPosition(self->OrigCenter);
      hit->GetPoint2DisplayPosition(self->OrigP2);
      self->DragStartDisplay[0] = static_cast<double>(x);
      self->DragStartDisplay[1] = static_cast<double>(y);
    }
    self->ApplyHover(x, y);
  }
  else
  {
    vtkAngleMeasureRepresentation* rep = vtkAngleMeasureRepresentation::New();
    self->ConfigureRepresentation(rep);
    const int index = self->AddAngle(rep, pos, pos, pos);
    rep->Delete();
    if (index < 0)
    {
      return;
    }
    self->ActiveRepresentation = self->Representations[static_cast<std::size_t>(index)];
    self->SelectedRepresentation = nullptr;
    self->ApplySelectionColors();
    self->WidgetState = DefineFirstArm;
    self->DragMode = 0;
  }

  self->GrabFocus(self->EventCallbackCommand);
  self->EventCallbackCommand->SetAbortFlag(1);
  self->Interactor->Render();
}

void vtkAngleMeasureWidget::MoveAction(vtkAbstractWidget* w)
{
  vtkAngleMeasureWidget* self = vtkAngleMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor || !self->CurrentRenderer)
  {
    return;
  }

  const int x = self->Interactor->GetEventPosition()[0];
  const int y = self->Interactor->GetEventPosition()[1];
  double pos[3] = { static_cast<double>(x), static_cast<double>(y), 0.0 };

  if (self->WidgetState == DefineFirstArm && self->ActiveRepresentation)
  {
    vtkAngleMeasureRepresentation* rep = self->ActiveRepresentation;
    rep->SetCenterDisplayPosition(pos);
    rep->SetPoint2DisplayPosition(pos);
    self->SyncHandlesFromWorld(rep);
    rep->BuildRepresentation();
    self->EventCallbackCommand->SetAbortFlag(1);
  }
  else if (self->WidgetState == DefineSecondArm && self->ActiveRepresentation)
  {
    vtkAngleMeasureRepresentation* rep = self->ActiveRepresentation;
    rep->SetPoint2DisplayPosition(pos);
    self->SyncHandlesFromWorld(rep);
    rep->BuildRepresentation();
    self->Notify(self->GetRepresentationIndex(rep));
    self->EventCallbackCommand->SetAbortFlag(1);
  }
  else if (self->WidgetState == Manipulate && self->DragMode != 0 && self->ActiveRepresentation)
  {
    vtkAngleMeasureRepresentation* rep = self->ActiveRepresentation;
    if (self->DragMode == 1)
    {
      rep->SetPoint1DisplayPosition(pos);
    }
    else if (self->DragMode == 2)
    {
      rep->SetCenterDisplayPosition(pos);
    }
    else if (self->DragMode == 3)
    {
      rep->SetPoint2DisplayPosition(pos);
    }
    else
    {
      const double dx = static_cast<double>(x) - self->DragStartDisplay[0];
      const double dy = static_cast<double>(y) - self->DragStartDisplay[1];
      double p1[3] = { self->OrigP1[0] + dx, self->OrigP1[1] + dy, 0.0 };
      double c[3] = { self->OrigCenter[0] + dx, self->OrigCenter[1] + dy, 0.0 };
      double p2[3] = { self->OrigP2[0] + dx, self->OrigP2[1] + dy, 0.0 };
      rep->SetPoint1DisplayPosition(p1);
      rep->SetCenterDisplayPosition(c);
      rep->SetPoint2DisplayPosition(p2);
    }
    self->SyncHandlesFromWorld(rep);
    rep->BuildRepresentation();
    self->Notify(self->GetRepresentationIndex(rep));
    self->EventCallbackCommand->SetAbortFlag(1);
  }
  else
  {
    self->ApplyHover(x, y);
  }

  self->Interactor->Render();
}

void vtkAngleMeasureWidget::EndSelectAction(vtkAbstractWidget* w)
{
  vtkAngleMeasureWidget* self = vtkAngleMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor)
  {
    return;
  }

  if (self->WidgetState == DefineFirstArm && self->ActiveRepresentation)
  {
    vtkAngleMeasureRepresentation* rep = self->ActiveRepresentation;
    double p1[3] = { 0.0, 0.0, 0.0 };
    double c[3] = { 0.0, 0.0, 0.0 };
    rep->GetPoint1DisplayPosition(p1);
    rep->GetCenterDisplayPosition(c);
    const double dx = c[0] - p1[0];
    const double dy = c[1] - p1[1];
    if (dx * dx + dy * dy < 16.0)
    {
      self->RemoveAngle(self->GetRepresentationIndex(rep));
      self->ActiveRepresentation = nullptr;
      self->WidgetState = Manipulate;
    }
    else
    {
      self->WidgetState = DefineSecondArm;
    }
    self->DragMode = 0;
  }
  else if (self->WidgetState == Manipulate)
  {
    self->DragMode = 0;
    self->ActiveRepresentation = nullptr;
  }

  self->ReleaseFocus();
  self->EventCallbackCommand->SetAbortFlag(1);

  const int x = self->Interactor->GetEventPosition()[0];
  const int y = self->Interactor->GetEventPosition()[1];
  self->ApplyHover(x, y);
  self->Interactor->Render();
}

void vtkAngleMeasureWidget::PrintSelf(ostream& os, vtkIndent indent)
{
  this->Superclass::PrintSelf(os, indent);
  os << indent << "Number of measurements: " << this->Representations.size() << "\n";
}

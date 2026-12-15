#include "vtkHUMeasureWidget.h"
#include "vtkHUMeasureRepresentation.h"

#include <vtkBoundedPlanePointPlacer.h>
#include <vtkCallbackCommand.h>
#include <vtkCamera.h>
#include <vtkCommand.h>
#include <vtkCursor2D.h>
#include <vtkFocalPlanePointPlacer.h>
#include <vtkImageActor.h>
#include <vtkImageData.h>
#include <vtkMath.h>
#include <vtkNew.h>
#include <vtkObjectFactory.h>
#include <vtkPointHandleRepresentation2D.h>
#include <vtkPointPlacer.h>
#include <vtkProp.h>
#include <vtkProperty2D.h>
#include <vtkPropCollection.h>
#include <vtkRenderWindow.h>
#include <vtkRenderWindowInteractor.h>
#include <vtkRenderer.h>
#include <vtkWidgetCallbackMapper.h>
#include <vtkWidgetEvent.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <utility>

vtkStandardNewMacro(vtkHUMeasureWidget);

namespace
{
void ApplyTouchHandleStyle(vtkPointHandleRepresentation2D* handle)
{
  if (!handle)
  {
    return;
  }

  // Same touch handle style as length/angle widgets.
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
} // namespace

vtkHUMeasureWidget::vtkHUMeasureWidget()
{
  this->CameraCallback = vtkSmartPointer<vtkCallbackCommand>::New();
  this->CameraCallback->SetClientData(this);
  this->CameraCallback->SetCallback(&vtkHUMeasureWidget::OnCameraModified);

  this->ImageActorCallback = vtkSmartPointer<vtkCallbackCommand>::New();
  this->ImageActorCallback->SetClientData(this);
  this->ImageActorCallback->SetCallback(&vtkHUMeasureWidget::OnImageActorModified);

  this->ManagesCursorOff();
  this->CallbackMapper->SetCallbackMethod(vtkCommand::LeftButtonPressEvent,
    vtkWidgetEvent::AddPoint, this, vtkHUMeasureWidget::AddPointAction);
  this->CallbackMapper->SetCallbackMethod(
    vtkCommand::MouseMoveEvent, vtkWidgetEvent::Move, this, vtkHUMeasureWidget::MoveAction);
  this->CallbackMapper->SetCallbackMethod(vtkCommand::LeftButtonReleaseEvent,
    vtkWidgetEvent::EndSelect, this, vtkHUMeasureWidget::EndSelectAction);
}

vtkHUMeasureWidget::~vtkHUMeasureWidget()
{
  this->ReleaseCameraObserver();
  this->ReleaseImageActorObserver();
  while (!this->Representations.empty())
  {
    this->RemoveHU(static_cast<int>(this->Representations.size()) - 1);
  }
}

void vtkHUMeasureWidget::CreateDefaultRepresentation()
{
  if (!this->WidgetRep)
  {
    vtkHUMeasureRepresentation* rep = vtkHUMeasureRepresentation::New();
    this->ConfigureRepresentation(rep);
    this->SetWidgetRepresentation(rep);
    rep->VisibilityOff();
    rep->Delete();
  }
}

void vtkHUMeasureWidget::SetImageData(vtkImageData* imageData)
{
  // Always refresh: the caller may have reloaded/changed the same vtkImageData
  // object, or vtkImageViewer2 may now expose a different input object.
  this->ImageData = imageData;
  this->RefreshImageData();
}

void vtkHUMeasureWidget::SetImageDataProvider(ImageDataProvider provider)
{
  this->CurrentImageDataProvider = std::move(provider);
  this->RefreshImageData();
}

vtkImageData* vtkHUMeasureWidget::GetCurrentImageData() const
{
  if (this->CurrentImageDataProvider)
  {
    return this->CurrentImageDataProvider();
  }
  return this->ImageData;
}

void vtkHUMeasureWidget::RefreshImageData()
{
  this->UpdatePointPlacer();
  this->UpdateImageActorObserver();
  for (std::size_t i = 0; i < this->Representations.size(); ++i)
  {
    this->RecomputeStatistics(static_cast<int>(i));
  }
  this->RenderCurrentWindow();
}

void vtkHUMeasureWidget::ReleaseImageActorObserver()
{
  if (this->ObservedImageActor && this->ImageActorObserverTag)
  {
    this->ObservedImageActor->RemoveObserver(this->ImageActorObserverTag);
    this->ImageActorObserverTag = 0;
  }
  this->ObservedImageActor = nullptr;
}

void vtkHUMeasureWidget::UpdateImageActorObserver()
{
  vtkImageActor* actor = this->FindImageActor();
  if (actor == this->ObservedImageActor.GetPointer())
  {
    return;
  }

  this->ReleaseImageActorObserver();
  this->ObservedImageActor = actor;
  if (this->ObservedImageActor)
  {
    this->ImageActorObserverTag =
      this->ObservedImageActor->AddObserver(vtkCommand::ModifiedEvent, this->ImageActorCallback);
  }
}

void vtkHUMeasureWidget::OnImageActorModified(
  vtkObject*, unsigned long, void* clientData, void*)
{
  vtkHUMeasureWidget* self = static_cast<vtkHUMeasureWidget*>(clientData);
  if (self && !self->RefreshingImageData)
  {
    self->RefreshingImageData = true;
    self->RefreshImageData();
    self->RefreshingImageData = false;
  }
}

vtkHUMeasureRepresentation* vtkHUMeasureWidget::GetRepresentation(int index)
{
  if (index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    return nullptr;
  }
  return this->Representations[static_cast<std::size_t>(index)];
}

vtkImageActor* vtkHUMeasureWidget::FindImageActor() const
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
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

void vtkHUMeasureWidget::UpdatePointPlacer()
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (!renderer)
  {
    return;
  }

  vtkImageActor* imageActor = this->FindImageActor();
  vtkImageData* imageData = this->GetCurrentImageData();
  if (!imageData && imageActor)
  {
    imageData = imageActor->GetInput();
  }

  if (imageData)
  {
    int extent[6] = { 0, 0, 0, 0, 0, 0 };
    if (imageActor)
    {
      imageActor->GetDisplayExtent(extent);
    }
    else
    {
      imageData->GetExtent(extent);
    }

    double origin[3] = { 0.0, 0.0, 0.0 };
    double spacing[3] = { 1.0, 1.0, 1.0 };
    imageData->GetOrigin(origin);
    imageData->GetSpacing(spacing);

    int axis = 2;
    for (int i = 0; i < 3; ++i)
    {
      if (extent[2 * i] == extent[2 * i + 1])
      {
        axis = i;
        break;
      }
    }

    const double planePosition = origin[axis] + extent[2 * axis] * spacing[axis];
    vtkNew<vtkBoundedPlanePointPlacer> planePlacer;
    planePlacer->SetProjectionNormal(axis);
    planePlacer->SetProjectionPosition(planePosition);
    this->PointPlacer = planePlacer.GetPointer();
  }
  else
  {
    vtkNew<vtkFocalPlanePointPlacer> focalPlacer;
    this->PointPlacer = focalPlacer.GetPointer();
  }

  for (vtkSmartPointer<vtkHUMeasureRepresentation>& rep : this->Representations)
  {
    this->ConfigureRepresentation(rep);
  }
}

void vtkHUMeasureWidget::ConfigureRepresentation(vtkHUMeasureRepresentation* rep)
{
  if (!rep)
  {
    return;
  }

  rep->SetNormalColor(this->NormalColor[0], this->NormalColor[1], this->NormalColor[2]);
  rep->SetHighlightColor(this->HighlightColor[0], this->HighlightColor[1], this->HighlightColor[2]);
  rep->SetEndpointColor(this->EndpointColor[0], this->EndpointColor[1], this->EndpointColor[2]);

  for (int i = 0; i < 4; ++i)
  {
    vtkPointHandleRepresentation2D* handle = rep->GetHandle(i);
    if (handle)
    {
      handle->SetPointPlacer(this->PointPlacer);
      ApplyTouchHandleStyle(handle);
    }
  }
}

bool vtkHUMeasureWidget::DisplayToWorld(const double display[3], double world[3])
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (!renderer)
  {
    return false;
  }

  if (this->PointPlacer)
  {
    double displayPos[2] = { display[0], display[1] };
    double worldOrient[9] = { 0.0 };
    if (this->PointPlacer->ComputeWorldPosition(renderer, displayPos, world, worldOrient))
    {
      return true;
    }
  }

  renderer->SetDisplayPoint(display[0], display[1], display[2]);
  renderer->DisplayToWorld();
  double world4[4] = { 0.0, 0.0, 0.0, 1.0 };
  renderer->GetWorldPoint(world4);
  for (int i = 0; i < 3; ++i)
  {
    world[i] = world4[i];
  }
  return true;
}

int vtkHUMeasureWidget::AddHU(
  vtkHUMeasureRepresentation* rep, const double p1[3], const double p2[3])
{
  if (!rep)
  {
    return -1;
  }

  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer)
  {
    rep->SetRenderer(renderer);
    for (int i = 0; i < 4; ++i)
    {
      vtkPointHandleRepresentation2D* handle = rep->GetHandle(i);
      if (handle)
      {
        handle->SetRenderer(renderer);
      }
    }
    renderer->AddViewProp(rep);
  }

  rep->SetPoint1WorldPosition(p1);
  rep->SetPoint2WorldPosition(p2);
  rep->BuildRepresentation();
  rep->VisibilityOn();
  this->Representations.push_back(rep);
  this->Statistics.push_back(HUStatistics());
  const int index = static_cast<int>(this->Representations.size()) - 1;
  this->RecomputeStatistics(index);
  return index;
}

void vtkHUMeasureWidget::RemoveHU(int index)
{
  if (index < 0 || index >= static_cast<int>(this->Representations.size()))
  {
    return;
  }

  vtkHUMeasureRepresentation* rep = this->Representations[static_cast<std::size_t>(index)];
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
  if (index >= 0 && index < static_cast<int>(this->Statistics.size()))
  {
    this->Statistics.erase(
      this->Statistics.begin() + static_cast<std::ptrdiff_t>(index));
  }
}

void vtkHUMeasureWidget::RecomputeStatistics(int index)
{
  HUStatistics stats;
  vtkHUMeasureRepresentation* rep = this->GetRepresentation(index);
  if (!rep)
  {
    return;
  }

  vtkImageActor* imageActor = this->FindImageActor();
  vtkImageData* imageData = this->GetCurrentImageData();
  if (!imageData && imageActor)
  {
    imageData = imageActor->GetInput();
  }
  if (!imageData)
  {
    rep->SetLabelText("HU: no image data");
    this->StoreStatistics(index, HUStatistics());
    return;
  }
  if (imageData->GetNumberOfScalarComponents() <= 0)
  {
    rep->SetLabelText("HU: no scalars");
    this->StoreStatistics(index, HUStatistics());
    return;
  }

  int extent[6] = { 0, 0, 0, 0, 0, 0 };
  imageData->GetExtent(extent);

  int slice = extent[4];
  int axis = 2;
  if (imageActor)
  {
    int displayExtent[6] = { 0, 0, 0, 0, 0, 0 };
    imageActor->GetDisplayExtent(displayExtent);
    for (int i = 0; i < 3; ++i)
    {
      if (displayExtent[2 * i] == displayExtent[2 * i + 1])
      {
        axis = i;
        slice = displayExtent[2 * i];
        break;
      }
    }
  }

  const int axis1 = axis == 0 ? 1 : 0;
  const int axis2 = axis == 2 ? 1 : 2;

  double p1[3] = { 0.0, 0.0, 0.0 };
  double p2[3] = { 0.0, 0.0, 0.0 };
  rep->GetPoint1WorldPosition(p1);
  rep->GetPoint2WorldPosition(p2);

  int ijk1[3] = { 0, 0, 0 };
  int ijk2[3] = { 0, 0, 0 };
  double pcoords[3] = { 0.0, 0.0, 0.0 };
  imageData->ComputeStructuredCoordinates(p1, ijk1, pcoords);
  imageData->ComputeStructuredCoordinates(p2, ijk2, pcoords);

  const int min1 = std::max(extent[2 * axis1], std::min(ijk1[axis1], ijk2[axis1]));
  const int max1 = std::min(extent[2 * axis1 + 1], std::max(ijk1[axis1], ijk2[axis1]));
  const int min2 = std::max(extent[2 * axis2], std::min(ijk1[axis2], ijk2[axis2]));
  const int max2 = std::min(extent[2 * axis2 + 1], std::max(ijk1[axis2], ijk2[axis2]));

  const double cx = 0.5 * (static_cast<double>(ijk1[axis1]) + ijk2[axis1]);
  const double cy = 0.5 * (static_cast<double>(ijk1[axis2]) + ijk2[axis2]);
  const double rx = 0.5 * std::abs(static_cast<double>(ijk2[axis1] - ijk1[axis1]));
  const double ry = 0.5 * std::abs(static_cast<double>(ijk2[axis2] - ijk1[axis2]));

  double spacing[3] = { 1.0, 1.0, 1.0 };
  imageData->GetSpacing(spacing);
  // Area is the full ellipse area, even if part of the ROI lies outside the
  // image. spacing is assumed to be mm, hence the /100 conversion to cm2.
  stats.AreaCm2 = vtkMath::Pi() * rx * ry
    * std::abs(spacing[axis1]) * std::abs(spacing[axis2]) / 100.0;

  if (rx < 0.5 || ry < 0.5)
  {
    rep->SetLabelText("HU: ROI too small");
    this->StoreStatistics(index, HUStatistics());
    return;
  }

  // No overlap with the image extent: show area only, no HU values.
  if (min1 > max1 || min2 > max2)
  {
    char text[128] = { 0 };
    snprintf(text, sizeof(text), "Area=%.2f cm\xC2\xB2", stats.AreaCm2);
    rep->SetLabelText(text);
    this->StoreStatistics(index, stats);
    return;
  }

  const int sliceMin = extent[2 * axis];
  const int sliceMax = extent[2 * axis + 1];
  slice = std::max(sliceMin, std::min(sliceMax, slice));

  double sum = 0.0;
  double sumSq = 0.0;
  double minValue = 0.0;
  double maxValue = 0.0;
  long long count = 0;

  int ijk[3] = { 0, 0, 0 };
  ijk[axis] = slice;
  for (int j = min1; j <= max1; ++j)
  {
    for (int k = min2; k <= max2; ++k)
    {
      const double nx = (static_cast<double>(j) + 0.5 - cx) / rx;
      const double ny = (static_cast<double>(k) + 0.5 - cy) / ry;
      if (nx * nx + ny * ny > 1.0)
      {
        continue;
      }
      ijk[axis1] = j;
      ijk[axis2] = k;
      const double value = imageData->GetScalarComponentAsDouble(ijk[0], ijk[1], ijk[2], 0);
      if (count == 0)
      {
        minValue = value;
        maxValue = value;
      }
      else
      {
        minValue = std::min(minValue, value);
        maxValue = std::max(maxValue, value);
      }
      sum += value;
      sumSq += value * value;
      ++count;
    }
  }

  if (count <= 0)
  {
    rep->SetLabelText("HU: no pixels");
    this->StoreStatistics(index, HUStatistics());
    return;
  }

  stats.Mean = sum / static_cast<double>(count);
  stats.SD = std::sqrt(std::max(0.0, sumSq / static_cast<double>(count) - stats.Mean * stats.Mean));
  stats.Min = minValue;
  stats.Max = maxValue;
  stats.PixelCount = count;

  char text[256] = { 0 };
  snprintf(text, sizeof(text),
    "Mean=%.2f SD=%.2f\nMax=%.0f Min=%.0f\nArea=%.2f cm\xC2\xB2 (%lld px)",
    stats.Mean, stats.SD, stats.Max, stats.Min, stats.AreaCm2, stats.PixelCount);
  rep->SetLabelText(text);
  this->StoreStatistics(index, stats);
}

void vtkHUMeasureWidget::SetNormalColor(double r, double g, double b)
{
  this->NormalColor[0] = r;
  this->NormalColor[1] = g;
  this->NormalColor[2] = b;
  for (vtkSmartPointer<vtkHUMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetNormalColor(r, g, b);
  }
}

void vtkHUMeasureWidget::SetHighlightColor(double r, double g, double b)
{
  this->HighlightColor[0] = r;
  this->HighlightColor[1] = g;
  this->HighlightColor[2] = b;
  for (vtkSmartPointer<vtkHUMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetHighlightColor(r, g, b);
  }
}

void vtkHUMeasureWidget::SetEndpointColor(double r, double g, double b)
{
  this->EndpointColor[0] = r;
  this->EndpointColor[1] = g;
  this->EndpointColor[2] = b;
  for (vtkSmartPointer<vtkHUMeasureRepresentation>& rep : this->Representations)
  {
    rep->SetEndpointColor(r, g, b);
  }
}

int vtkHUMeasureWidget::AddMeasurement(const double p1[3], const double p2[3])
{
  vtkHUMeasureRepresentation* rep = vtkHUMeasureRepresentation::New();
  this->ConfigureRepresentation(rep);
  const int index = this->AddHU(rep, p1, p2);
  rep->Delete();
  if (index >= 0)
  {
    this->RenderCurrentWindow();
  }
  return index;
}

void vtkHUMeasureWidget::ClearMeasurements()
{
  while (!this->Representations.empty())
  {
    this->RemoveHU(static_cast<int>(this->Representations.size()) - 1);
  }
  this->RenderCurrentWindow();
}

int vtkHUMeasureWidget::GetSelectedMeasurement() const
{
  return this->GetRepresentationIndex(this->SelectedRepresentation);
}

void vtkHUMeasureWidget::SetSelectedMeasurement(int index)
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

bool vtkHUMeasureWidget::DeleteSelectedMeasurement()
{
  const int index = this->GetSelectedMeasurement();
  if (index < 0)
  {
    return false;
  }
  this->RemoveHU(index);
  this->ApplySelectionColors();
  this->RenderCurrentWindow();
  return true;
}

void vtkHUMeasureWidget::DeleteAllMeasurements()
{
  this->ClearMeasurements();
}

void vtkHUMeasureWidget::ClearSelection()
{
  this->SetSelectedMeasurement(-1);
}

void vtkHUMeasureWidget::SetHUChangedCallback(HUChangedCallback callback)
{
  this->Callback = std::move(callback);
}

void vtkHUMeasureWidget::StoreStatistics(int index, const HUStatistics& stats)
{
  if (index < 0 || index >= static_cast<int>(this->Statistics.size()))
  {
    return;
  }
  this->Statistics[static_cast<std::size_t>(index)] = stats;
  this->Notify(index, stats);
}

void vtkHUMeasureWidget::Notify(int index, const HUStatistics& stats)
{
  if (this->Callback)
  {
    this->Callback(index, stats);
  }
}

int vtkHUMeasureWidget::GetRepresentationIndex(vtkHUMeasureRepresentation* rep) const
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

void vtkHUMeasureWidget::ApplyHover(int x, int y)
{
  vtkHUMeasureRepresentation* hovered = nullptr;
  for (auto it = this->Representations.rbegin(); it != this->Representations.rend(); ++it)
  {
    if ((*it)->ComputeInteractionState(x, y) != vtkHUMeasureRepresentation::Outside)
    {
      hovered = *it;
      break;
    }
  }
  for (vtkSmartPointer<vtkHUMeasureRepresentation>& rep : this->Representations)
  {
    const bool hot = rep.GetPointer() == hovered;
    const bool selected = rep.GetPointer() == this->SelectedRepresentation.GetPointer();
    rep->ApplyColors(hot, selected);
  }
}

void vtkHUMeasureWidget::ApplySelectionColors()
{
  for (vtkSmartPointer<vtkHUMeasureRepresentation>& rep : this->Representations)
  {
    const bool selected = rep.GetPointer() == this->SelectedRepresentation.GetPointer();
    rep->ApplyColors(false, selected);
  }
}

vtkRenderer* vtkHUMeasureWidget::GetMeasurementRenderer() const
{
  return this->CurrentRenderer ? this->CurrentRenderer : this->SavedRenderer.GetPointer();
}

void vtkHUMeasureWidget::RenderCurrentWindow()
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (renderer && renderer->GetRenderWindow())
  {
    renderer->GetRenderWindow()->Render();
  }
}

void vtkHUMeasureWidget::ReleaseCameraObserver()
{
  if (this->ObservedCamera && this->CameraObserverTag)
  {
    this->ObservedCamera->RemoveObserver(this->CameraObserverTag);
    this->CameraObserverTag = 0;
  }
  this->ObservedCamera = nullptr;
}

void vtkHUMeasureWidget::UpdateCameraObserver()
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

void vtkHUMeasureWidget::SyncAllRepresentationsToCamera()
{
  vtkRenderer* renderer = this->GetMeasurementRenderer();
  if (!renderer)
  {
    return;
  }
  for (vtkSmartPointer<vtkHUMeasureRepresentation>& rep : this->Representations)
  {
    if (!rep)
    {
      continue;
    }
    renderer->RemoveViewProp(rep);
    rep->SetRenderer(renderer);
    for (int i = 0; i < 4; ++i)
    {
      vtkPointHandleRepresentation2D* handle = rep->GetHandle(i);
      if (handle)
      {
        handle->SetRenderer(renderer);
      }
    }
    rep->BuildRepresentation();
    renderer->AddViewProp(rep);
  }
}

void vtkHUMeasureWidget::OnCameraModified(vtkObject*, unsigned long, void* clientData, void*)
{
  vtkHUMeasureWidget* self = static_cast<vtkHUMeasureWidget*>(clientData);
  if (self && !self->SyncingToCamera)
  {
    self->SyncToCamera();
  }
}

void vtkHUMeasureWidget::SyncToCamera()
{
  if (this->SyncingToCamera)
  {
    return;
  }
  this->SyncingToCamera = true;
  this->UpdateCameraObserver();
  this->UpdatePointPlacer();
  this->SyncAllRepresentationsToCamera();
  this->RenderCurrentWindow();
  this->SyncingToCamera = false;
}

void vtkHUMeasureWidget::SetEnabled(int enabling)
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
    this->UpdatePointPlacer();
    this->CreateDefaultRepresentation();
    this->Superclass::SetEnabled(enabling);
    if (!this->Enabled)
    {
      return;
    }

    vtkRenderer* renderer = this->GetMeasurementRenderer();
    for (vtkSmartPointer<vtkHUMeasureRepresentation>& rep : this->Representations)
    {
      if (!renderer)
      {
        continue;
      }
      rep->SetRenderer(renderer);
      for (int i = 0; i < 4; ++i)
      {
        vtkPointHandleRepresentation2D* handle = rep->GetHandle(i);
        if (handle)
        {
          handle->SetRenderer(renderer);
        }
      }
      rep->BuildRepresentation();
    }
    this->UpdateCameraObserver();
    this->UpdateImageActorObserver();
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
    this->UpdateImageActorObserver();
    this->SelectedRepresentation = nullptr;
    this->ActiveRepresentation = nullptr;
    this->ApplySelectionColors();
    this->Superclass::SetEnabled(enabling);
    this->RenderCurrentWindow();
  }
}

void vtkHUMeasureWidget::AddPointAction(vtkAbstractWidget* w)
{
  vtkHUMeasureWidget* self = vtkHUMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor || !self->CurrentRenderer)
  {
    return;
  }

  const int x = self->Interactor->GetEventPosition()[0];
  const int y = self->Interactor->GetEventPosition()[1];

  // Refresh the slice plane before each new interaction, so changing slice
  // or image actor does not leave the placer on the old plane.
  self->UpdatePointPlacer();

  double display[3] = { static_cast<double>(x), static_cast<double>(y), 0.0 };
  double world[3] = { 0.0, 0.0, 0.0 };
  self->DisplayToWorld(display, world);

  vtkHUMeasureRepresentation* hit = nullptr;
  int hitState = vtkHUMeasureRepresentation::Outside;
  for (auto it = self->Representations.rbegin(); it != self->Representations.rend(); ++it)
  {
    const int state = (*it)->ComputeInteractionState(x, y);
    if (state != vtkHUMeasureRepresentation::Outside)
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
    self->ApplySelectionColors();
    if (hitState >= vtkHUMeasureRepresentation::NearP1 &&
      hitState <= vtkHUMeasureRepresentation::NearP4)
    {
      self->DragMode = hitState - vtkHUMeasureRepresentation::NearP1 + 1;
    }
    else
    {
      self->DragMode = 5;
    }
    hit->GetPoint1WorldPosition(self->OrigP1);
    hit->GetPoint2WorldPosition(self->OrigP2);
    self->DragStartDisplay[0] = static_cast<double>(x);
    self->DragStartDisplay[1] = static_cast<double>(y);
  }
  else
  {
    vtkHUMeasureRepresentation* rep = vtkHUMeasureRepresentation::New();
    self->ConfigureRepresentation(rep);
    const int index = self->AddHU(rep, world, world);
    rep->Delete();
    if (index < 0)
    {
      return;
    }
    self->ActiveRepresentation = self->Representations[static_cast<std::size_t>(index)];
    self->SelectedRepresentation = nullptr;
    self->ApplySelectionColors();
    self->WidgetState = Define;
    self->DragMode = 0;
  }

  self->GrabFocus(self->EventCallbackCommand);
  self->EventCallbackCommand->SetAbortFlag(1);
  self->Interactor->Render();
}

void vtkHUMeasureWidget::MoveAction(vtkAbstractWidget* w)
{
  vtkHUMeasureWidget* self = vtkHUMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor || !self->CurrentRenderer)
  {
    return;
  }

  const int x = self->Interactor->GetEventPosition()[0];
  const int y = self->Interactor->GetEventPosition()[1];

  if (!self->ActiveRepresentation ||
    (self->WidgetState == Manipulate && self->DragMode == 0))
  {
    self->ApplyHover(x, y);
    self->Interactor->Render();
    return;
  }

  double display[3] = { static_cast<double>(x), static_cast<double>(y), 0.0 };
  double world[3] = { 0.0, 0.0, 0.0 };
  self->DisplayToWorld(display, world);

  vtkHUMeasureRepresentation* rep = self->ActiveRepresentation;
  if (self->WidgetState == Define)
  {
    rep->SetPoint2WorldPosition(world);
    self->RecomputeStatistics(self->GetRepresentationIndex(rep));
    self->EventCallbackCommand->SetAbortFlag(1);
  }
  else if (self->DragMode == 5)
  {
    double startDisplay[3] = { self->DragStartDisplay[0], self->DragStartDisplay[1], 0.0 };
    double startWorld[3] = { 0.0, 0.0, 0.0 };
    self->DisplayToWorld(startDisplay, startWorld);
    double delta[3] = { world[0] - startWorld[0], world[1] - startWorld[1], world[2] - startWorld[2] };
    double p1[3] = { self->OrigP1[0] + delta[0], self->OrigP1[1] + delta[1], self->OrigP1[2] + delta[2] };
    double p2[3] = { self->OrigP2[0] + delta[0], self->OrigP2[1] + delta[1], self->OrigP2[2] + delta[2] };
    rep->SetPoint1WorldPosition(p1);
    rep->SetPoint2WorldPosition(p2);
    self->RecomputeStatistics(self->GetRepresentationIndex(rep));
    self->EventCallbackCommand->SetAbortFlag(1);
  }
  else if (self->DragMode >= 1 && self->DragMode <= 4)
  {
    // Resize: move one display corner, keep the opposite one fixed.
    double d1[3] = { 0.0, 0.0, 0.0 };
    double d2[3] = { 0.0, 0.0, 0.0 };
    vtkRenderer* renderer = self->GetMeasurementRenderer();
    renderer->SetWorldPoint(self->OrigP1[0], self->OrigP1[1], self->OrigP1[2], 1.0);
    renderer->WorldToDisplay();
    renderer->GetDisplayPoint(d1);
    renderer->SetWorldPoint(self->OrigP2[0], self->OrigP2[1], self->OrigP2[2], 1.0);
    renderer->WorldToDisplay();
    renderer->GetDisplayPoint(d2);

    const double minX = std::min(d1[0], d2[0]);
    const double maxX = std::max(d1[0], d2[0]);
    const double minY = std::min(d1[1], d2[1]);
    const double maxY = std::max(d1[1], d2[1]);
    double newMinX = minX;
    double newMaxX = maxX;
    double newMinY = minY;
    double newMaxY = maxY;

    if (self->DragMode == 1)
    {
      newMinX = display[0];
      newMinY = display[1];
    }
    else if (self->DragMode == 2)
    {
      newMaxX = display[0];
      newMinY = display[1];
    }
    else if (self->DragMode == 3)
    {
      newMaxX = display[0];
      newMaxY = display[1];
    }
    else
    {
      newMinX = display[0];
      newMaxY = display[1];
    }

    double lower[3] = { newMinX, newMinY, 0.0 };
    double upper[3] = { newMaxX, newMaxY, 0.0 };
    double lowerWorld[3] = { 0.0, 0.0, 0.0 };
    double upperWorld[3] = { 0.0, 0.0, 0.0 };
    self->DisplayToWorld(lower, lowerWorld);
    self->DisplayToWorld(upper, upperWorld);
    rep->SetPoint1WorldPosition(lowerWorld);
    rep->SetPoint2WorldPosition(upperWorld);
    self->RecomputeStatistics(self->GetRepresentationIndex(rep));
    self->EventCallbackCommand->SetAbortFlag(1);
  }
  else
  {
    self->ApplyHover(x, y);
  }

  self->Interactor->Render();
}

void vtkHUMeasureWidget::EndSelectAction(vtkAbstractWidget* w)
{
  vtkHUMeasureWidget* self = vtkHUMeasureWidget::SafeDownCast(w);
  if (!self || !self->Interactor)
  {
    return;
  }

  if (self->WidgetState == Define && self->ActiveRepresentation)
  {
    vtkRenderer* renderer = self->GetMeasurementRenderer();
    double d1[3] = { 0.0, 0.0, 0.0 };
    double d2[3] = { 0.0, 0.0, 0.0 };
    double p1[3] = { 0.0, 0.0, 0.0 };
    double p2[3] = { 0.0, 0.0, 0.0 };
    self->ActiveRepresentation->GetPoint1WorldPosition(p1);
    self->ActiveRepresentation->GetPoint2WorldPosition(p2);
    renderer->SetWorldPoint(p1[0], p1[1], p1[2], 1.0);
    renderer->WorldToDisplay();
    renderer->GetDisplayPoint(d1);
    renderer->SetWorldPoint(p2[0], p2[1], p2[2], 1.0);
    renderer->WorldToDisplay();
    renderer->GetDisplayPoint(d2);
    const double dx = d2[0] - d1[0];
    const double dy = d2[1] - d1[1];
    const int index = self->GetRepresentationIndex(self->ActiveRepresentation);
    if (dx * dx + dy * dy < 16.0)
    {
      self->RemoveHU(index);
    }
    else
    {
      self->RecomputeStatistics(index);
    }
    self->WidgetState = Manipulate;
  }

  self->DragMode = 0;
  self->ActiveRepresentation = nullptr;
  self->ReleaseFocus();
  self->EventCallbackCommand->SetAbortFlag(1);

  const int x = self->Interactor->GetEventPosition()[0];
  const int y = self->Interactor->GetEventPosition()[1];
  self->ApplyHover(x, y);
  self->Interactor->Render();
}

void vtkHUMeasureWidget::PrintSelf(ostream& os, vtkIndent indent)
{
  this->Superclass::PrintSelf(os, indent);
  os << indent << "Number of measurements: " << this->Representations.size() << "\n";
}

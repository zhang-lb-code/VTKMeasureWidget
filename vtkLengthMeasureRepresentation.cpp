#include "vtkLengthMeasureRepresentation.h"

#include <vtkAxisActor2D.h>
#include <vtkObjectFactory.h>
#include <vtkPointHandleRepresentation2D.h>
#include <vtkProperty2D.h>
#include <vtkProp.h>
#include <vtkTextProperty.h>
#include <vtkViewport.h>
#include <vtkWindow.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

vtkStandardNewMacro(vtkLengthMeasureRepresentation);

namespace
{
double DistancePointToSegment2(double px, double py, double ax, double ay, double bx, double by)
{
  const double vx = bx - ax;
  const double vy = by - ay;
  const double wx = px - ax;
  const double wy = py - ay;
  const double len2 = vx * vx + vy * vy;
  double t = 0.0;
  if (len2 > 1e-12)
  {
    t = (wx * vx + wy * vy) / len2;
    t = std::max(0.0, std::min(1.0, t));
  }
  const double dx = px - (ax + t * vx);
  const double dy = py - (ay + t * vy);
  return dx * dx + dy * dy;
}
} // namespace

vtkLengthMeasureRepresentation::vtkLengthMeasureRepresentation()
{
  this->PlaneOrigin[0] = this->PlaneOrigin[1] = this->PlaneOrigin[2] = 0.0;
  this->PlaneNormal[0] = this->PlaneNormal[1] = 0.0;
  this->PlaneNormal[2] = 1.0;

  this->NormalColor[0] = 0.0;
  this->NormalColor[1] = 1.0;
  this->NormalColor[2] = 0.0;
  this->HighlightColor[0] = 1.0;
  this->HighlightColor[1] = 1.0;
  this->HighlightColor[2] = 0.0;
  this->EndpointColor[0] = 1.0;
  this->EndpointColor[1] = 0.0;
  this->EndpointColor[2] = 0.0;

  vtkPointHandleRepresentation2D* handle =
    vtkPointHandleRepresentation2D::SafeDownCast(this->HandleRepresentation);
  if (handle)
  {
    handle->GetProperty()->SetColor(this->EndpointColor);
    handle->GetProperty()->SetLineWidth(2.0);
    handle->GetSelectedProperty()->SetColor(this->HighlightColor);
    handle->GetSelectedProperty()->SetLineWidth(2.0);
  }

  this->AxisProperty->SetColor(this->NormalColor);
  this->AxisProperty->SetLineWidth(2.0);
  this->AxisActor->GetPoint1Coordinate()->SetCoordinateSystemToWorld();
  this->AxisActor->GetPoint2Coordinate()->SetCoordinateSystemToWorld();
  this->AxisActor->SetNumberOfLabels(2);
  this->AxisActor->TickVisibilityOff();
  this->AxisActor->LabelVisibilityOff();
  this->AxisActor->AdjustLabelsOff();
  // Ant-like label block: yellow text on a semi-transparent dark brown box.
  this->AxisActor->GetTitleTextProperty()->SetColor(this->HighlightColor);
  this->AxisActor->GetTitleTextProperty()->SetBackgroundColor(0.18, 0.06, 0.03);
  this->AxisActor->GetTitleTextProperty()->SetBackgroundOpacity(0.85);
  this->AxisActor->GetTitleTextProperty()->SetFontSize(12);
  this->AxisActor->GetTitleTextProperty()->SetBold(1);
  this->AxisActor->GetTitleTextProperty()->SetFontFamilyToCourier();
  this->AxisActor->GetTitleTextProperty()->SetShadow(0);
  // vtkAxisActor2D ignores TitleTextProperty::FontSize unless this is enabled.
  // Without it length labels render much larger than angle/HU labels.
  this->AxisActor->UseFontSizeFromPropertyOn();
  this->AxisActor->SetTitlePosition(1.0); // label near point B (end)
}

vtkLengthMeasureRepresentation::~vtkLengthMeasureRepresentation() = default;

void vtkLengthMeasureRepresentation::SetPlane(const double origin[3], const double normal[3])
{
  for (int i = 0; i < 3; ++i)
  {
    this->PlaneOrigin[i] = origin[i];
    this->PlaneNormal[i] = normal[i];
  }
  this->Modified();
}

void vtkLengthMeasureRepresentation::GetPlaneOrigin(double origin[3]) const
{
  for (int i = 0; i < 3; ++i)
  {
    origin[i] = this->PlaneOrigin[i];
  }
}

void vtkLengthMeasureRepresentation::GetPlaneNormal(double normal[3]) const
{
  for (int i = 0; i < 3; ++i)
  {
    normal[i] = this->PlaneNormal[i];
  }
}

void vtkLengthMeasureRepresentation::SetNormalColor(double r, double g, double b)
{
  this->NormalColor[0] = r;
  this->NormalColor[1] = g;
  this->NormalColor[2] = b;
  this->AxisProperty->SetColor(this->NormalColor);
  this->Modified();
}

void vtkLengthMeasureRepresentation::SetHighlightColor(double r, double g, double b)
{
  this->HighlightColor[0] = r;
  this->HighlightColor[1] = g;
  this->HighlightColor[2] = b;
  // Keep the label style consistent with angle/HU labels.
  this->AxisActor->GetTitleTextProperty()->SetColor(this->HighlightColor);
  this->AxisActor->GetTitleTextProperty()->SetBackgroundColor(0.18, 0.06, 0.03);
  this->AxisActor->GetTitleTextProperty()->SetBackgroundOpacity(0.85);
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (h1)
  {
    h1->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  if (h2)
  {
    h2->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  this->Modified();
}

void vtkLengthMeasureRepresentation::SetEndpointColor(double r, double g, double b)
{
  this->EndpointColor[0] = r;
  this->EndpointColor[1] = g;
  this->EndpointColor[2] = b;
  // Endpoint color is only for handles/crosses; do not recolor the label red.
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (h1)
  {
    h1->GetProperty()->SetColor(this->EndpointColor);
  }
  if (h2)
  {
    h2->GetProperty()->SetColor(this->EndpointColor);
  }
  this->Modified();
}

void vtkLengthMeasureRepresentation::SetLabelPosition(double position)
{
  this->AxisActor->SetTitlePosition(position);
  this->Modified();
}

void vtkLengthMeasureRepresentation::SetAutoUnitDisplay(bool enable)
{
  if (this->AutoUnitDisplay != enable)
  {
    this->AutoUnitDisplay = enable;
    this->Modified();
  }
}

void vtkLengthMeasureRepresentation::BuildRepresentation()
{
  this->Superclass::BuildRepresentation();

  if (!this->AutoUnitDisplay)
  {
    return;
  }

  // Distance is in scaled display units (the widget sets Scale so that
  // Distance * Scale is centimeters when UnitScale/UnitName are configured
  // for cm). Show millimeters below 1 cm, centimeters otherwise.
  const double shown = this->GetDistance() * this->GetScale();
  char text[64] = { 0 };
  if (shown < 1.0)
  {
    snprintf(text, sizeof(text), "%.2f mm", shown * 10.0);
  }
  else
  {
    snprintf(text, sizeof(text), "%.2f cm", shown);
  }
  this->AxisActor->SetTitle(text);
}

void vtkLengthMeasureRepresentation::ApplyColors(
  bool lineHot, bool p1Hot, bool p2Hot, bool selected)
{
  this->Selected = selected;

  // Hover has priority; otherwise a selected line stays red.
  const double* lineColor = lineHot
    ? this->HighlightColor
    : (this->Selected ? this->EndpointColor : this->NormalColor);
  this->AxisProperty->SetColor(lineColor[0], lineColor[1], lineColor[2]);

  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (h1)
  {
    h1->Highlight(p1Hot ? 1 : 0);
  }
  if (h2)
  {
    h2->Highlight(p2Hot ? 1 : 0);
  }
}

int vtkLengthMeasureRepresentation::ComputeInteractionState(int X, int Y, int modify)
{
  // vtkDistanceRepresentation::ComputeInteractionState only reads the handles'
  // InteractionState, it does not compute it. Update both handles first.
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (h1)
  {
    h1->ComputeInteractionState(X, Y, modify);
  }
  if (h2)
  {
    h2->ComputeInteractionState(X, Y, modify);
  }

  const int state = this->Superclass::ComputeInteractionState(X, Y, modify);
  if (state != vtkDistanceRepresentation::Outside)
  {
    return state;
  }

  double p1[3] = { 0.0, 0.0, 0.0 };
  double p2[3] = { 0.0, 0.0, 0.0 };
  this->GetPoint1DisplayPosition(p1);
  this->GetPoint2DisplayPosition(p2);
  const double d2 = DistancePointToSegment2(
    static_cast<double>(X), static_cast<double>(Y), p1[0], p1[1], p2[0], p2[1]);
  // 20 px tolerance for touch interaction.
  if (d2 <= 400.0)
  {
    this->InteractionState = NearLine;
    return NearLine;
  }

  this->InteractionState = vtkDistanceRepresentation::Outside;
  return this->InteractionState;
}

void vtkLengthMeasureRepresentation::Highlight(int highlight)
{
  const bool hot = (highlight != 0);
  this->ApplyColors(hot && this->InteractionState == NearLine,
    hot && this->InteractionState == vtkDistanceRepresentation::NearP1,
    hot && this->InteractionState == vtkDistanceRepresentation::NearP2,
    this->Selected);
}

int vtkLengthMeasureRepresentation::RenderOverlay(vtkViewport* viewport)
{
  // Keep endpoint world positions authoritative. Do not convert world to
  // display and back here: that changes the measured length under zoom.
  if (this->Point1Representation)
  {
    double world[3] = { 0.0, 0.0, 0.0 };
    this->GetPoint1WorldPosition(world);
    this->Point1Representation->SetWorldPosition(world);
    this->Point1Representation->BuildRepresentation();
  }
  if (this->Point2Representation)
  {
    double world[3] = { 0.0, 0.0, 0.0 };
    this->GetPoint2WorldPosition(world);
    this->Point2Representation->SetWorldPosition(world);
    this->Point2Representation->BuildRepresentation();
  }

  int count = this->Superclass::RenderOverlay(viewport);
  if (this->Point1Representation)
  {
    count += this->Point1Representation->RenderOverlay(viewport);
  }
  if (this->Point2Representation)
  {
    count += this->Point2Representation->RenderOverlay(viewport);
  }
  return count;
}

void vtkLengthMeasureRepresentation::ReleaseGraphicsResources(vtkWindow* w)
{
  this->Superclass::ReleaseGraphicsResources(w);
  if (this->Point1Representation)
  {
    this->Point1Representation->ReleaseGraphicsResources(w);
  }
  if (this->Point2Representation)
  {
    this->Point2Representation->ReleaseGraphicsResources(w);
  }
}

void vtkLengthMeasureRepresentation::PrintSelf(ostream& os, vtkIndent indent)
{
  this->Superclass::PrintSelf(os, indent);
}

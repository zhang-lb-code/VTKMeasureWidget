#include "vtkAngleMeasureRepresentation.h"

#include <vtkLeaderActor2D.h>
#include <vtkMath.h>
#include <vtkObjectFactory.h>
#include <vtkPointHandleRepresentation2D.h>
#include <vtkRenderer.h>
#include <vtkProperty2D.h>
#include <vtkTextActor.h>
#include <vtkTextProperty.h>
#include <vtkViewport.h>
#include <vtkWindow.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

vtkStandardNewMacro(vtkAngleMeasureRepresentation);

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

vtkAngleMeasureRepresentation::vtkAngleMeasureRepresentation()
{
  this->NormalColor[0] = 0.0;
  this->NormalColor[1] = 1.0;
  this->NormalColor[2] = 0.0;
  this->HighlightColor[0] = 1.0;
  this->HighlightColor[1] = 1.0;
  this->HighlightColor[2] = 0.0;
  this->EndpointColor[0] = 1.0;
  this->EndpointColor[1] = 0.0;
  this->EndpointColor[2] = 0.0;

  this->Ray1->GetProperty()->SetColor(this->NormalColor);
  this->Ray1->GetProperty()->SetLineWidth(2.0);
  this->Ray2->GetProperty()->SetColor(this->NormalColor);
  this->Ray2->GetProperty()->SetLineWidth(2.0);
  this->Arc->GetProperty()->SetColor(this->NormalColor);
  this->Arc->GetProperty()->SetLineWidth(2.0);

  // vtkAngleRepresentation2D puts arrows on Ray1/Ray2 by default. Medical
  // angle measurements use plain rays with only endpoint cross handles.
  this->Ray1->SetArrowPlacementToNone();
  this->Ray2->SetArrowPlacementToNone();
  this->Arc->SetArrowPlacementToNone();

  // Arc label is replaced by an independent text actor so it can be placed
  // outside the angle instead of on the arc.
  this->Arc->SetLabel("");
  this->Arc->SetLabelFormat("");

  this->LabelActor = vtkSmartPointer<vtkTextActor>::New();
  this->LabelActor->SetInput("");
  this->LabelActor->GetTextProperty()->SetColor(this->HighlightColor);
  this->LabelActor->GetTextProperty()->SetBackgroundColor(0.18, 0.06, 0.03);
  this->LabelActor->GetTextProperty()->SetBackgroundOpacity(0.85);
  this->LabelActor->GetTextProperty()->SetFontSize(12);
  this->LabelActor->GetTextProperty()->SetBold(1);
  this->LabelActor->GetTextProperty()->SetFontFamilyToCourier();
  this->LabelActor->GetTextProperty()->SetShadow(0);
  this->LabelActor->GetTextProperty()->SetJustificationToCentered();
  this->LabelActor->GetTextProperty()->SetVerticalJustificationToCentered();
}

vtkAngleMeasureRepresentation::~vtkAngleMeasureRepresentation() = default;

double vtkAngleMeasureRepresentation::GetAngle()
{
  double p1[3] = { 0.0, 0.0, 0.0 };
  double c[3] = { 0.0, 0.0, 0.0 };
  double p2[3] = { 0.0, 0.0, 0.0 };
  this->GetPoint1WorldPosition(p1);
  this->GetCenterWorldPosition(c);
  this->GetPoint2WorldPosition(p2);

  double v1[3] = { p1[0] - c[0], p1[1] - c[1], p1[2] - c[2] };
  double v2[3] = { p2[0] - c[0], p2[1] - c[1], p2[2] - c[2] };
  vtkMath::Normalize(v1);
  vtkMath::Normalize(v2);

  const double cosine = std::max(-1.0, std::min(1.0, vtkMath::Dot(v1, v2)));
  return vtkMath::DegreesFromRadians(std::acos(cosine));
}

void vtkAngleMeasureRepresentation::BuildRepresentation()
{
  this->Superclass::BuildRepresentation();

  // vtkAngleRepresentation2D places the arc label at 80% of the shorter ray,
  // which is too far from the vertex and covers the angle. Move the arc closer
  // to the vertex so the label sits near the corner, like medical viewers.
  if (!this->Arc || !this->Renderer)
  {
    return;
  }

  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (!h1 || !hc || !h2)
  {
    return;
  }

  double p1[3] = { 0.0, 0.0, 0.0 };
  double c[3] = { 0.0, 0.0, 0.0 };
  double p2[3] = { 0.0, 0.0, 0.0 };
  this->GetPoint1DisplayPosition(p1);
  this->GetCenterDisplayPosition(c);
  this->GetPoint2DisplayPosition(p2);

  const double l1 = std::sqrt(vtkMath::Distance2BetweenPoints(c, p1));
  const double l2 = std::sqrt(vtkMath::Distance2BetweenPoints(c, p2));
  if (l1 <= 5.0 || l2 <= 5.0)
  {
    this->ArcVisibility = 0;
    this->LabelActor->SetVisibility(0);
    return;
  }

  this->ArcVisibility = 1;
  this->LabelActor->SetVisibility(1);

  char angleText[64] = { 0 };
  snprintf(angleText, sizeof(angleText), "%.1f\xC2\xB0", this->GetAngle());
  this->LabelActor->SetInput(angleText);

  // Place the label near the vertex but outside the angle wedge. The internal
  // bisector points into the wedge, so use its opposite direction.
  const double u1x = (p1[0] - c[0]) / l1;
  const double u1y = (p1[1] - c[1]) / l1;
  const double u2x = (p2[0] - c[0]) / l2;
  const double u2y = (p2[1] - c[1]) / l2;
  double bx = u1x + u2x;
  double by = u1y + u2y;
  const double blen = std::sqrt(bx * bx + by * by);
  if (blen > 1e-6)
  {
    bx /= blen;
    by /= blen;
  }
  else
  {
    bx = -u1y;
    by = u1x;
  }

  const double offset = std::max(22.0, std::min(38.0, 0.18 * std::min(l1, l2)));
  int* size = this->Renderer->GetSize();
  const double labelHalfWidth = 34.0;
  const double labelHalfHeight = 14.0;
  double lx = c[0] - bx * offset;
  double ly = c[1] - by * offset;
  lx = std::max(labelHalfWidth + 2.0,
    std::min(lx, static_cast<double>(size[0]) - labelHalfWidth - 2.0));
  ly = std::max(labelHalfHeight + 2.0,
    std::min(ly, static_cast<double>(size[1]) - labelHalfHeight - 2.0));
  this->LabelActor->SetPosition(lx, ly);

  // Keep the label near the vertex, but not on top of the center handle.
  // For short rays, move it proportionally farther away.
  const double shorterRay = std::min(l1, l2);
  const double rayPosition = std::max(0.35, std::min(0.55, 38.0 / std::max(shorterRay, 1.0)));
  double t1 = 0.0;
  double t2 = 0.0;
  double radius = 0.0;
  if (l1 < l2)
  {
    radius = rayPosition * l1;
    t1 = rayPosition;
    t2 = (l1 / l2) * rayPosition;
  }
  else
  {
    radius = rayPosition * l2;
    t1 = (l2 / l1) * rayPosition;
    t2 = rayPosition;
  }

  double a1[3] = { 0.0, 0.0, 0.0 };
  double a2[3] = { 0.0, 0.0, 0.0 };
  double ray1[3] = { p1[0] - c[0], p1[1] - c[1], 0.0 };
  double ray2[3] = { p2[0] - c[0], p2[1] - c[1], 0.0 };
  for (int i = 0; i < 3; ++i)
  {
    a1[i] = c[i] + t1 * ray1[i];
    a2[i] = c[i] + t2 * ray2[i];
  }

  double w1[4] = { 0.0, 0.0, 0.0, 1.0 };
  double w2[4] = { 0.0, 0.0, 0.0, 1.0 };
  this->Renderer->SetDisplayPoint(a1[0], a1[1], a1[2]);
  this->Renderer->DisplayToWorld();
  this->Renderer->GetWorldPoint(w1);
  this->Renderer->SetDisplayPoint(a2[0], a2[1], a2[2]);
  this->Renderer->DisplayToWorld();
  this->Renderer->GetWorldPoint(w2);
  this->Arc->GetPositionCoordinate()->SetValue(w1);
  this->Arc->GetPosition2Coordinate()->SetValue(w2);

  const double chord = std::sqrt(vtkMath::Distance2BetweenPoints(a1, a2));
  if (chord <= 0.0)
  {
    this->Arc->SetRadius(0.0);
  }
  else
  {
    double v[3] = { 0.0, 0.0, 0.0 };
    const double z[3] = { 0.0, 0.0, 1.0 };
    vtkMath::Cross(ray1, ray2, v);
    this->Arc->SetRadius(vtkMath::Dot(v, z) > 0.0 ? -radius / chord : radius / chord);
  }

  this->Arc->Modified();
}

void vtkAngleMeasureRepresentation::SetNormalColor(double r, double g, double b)
{
  this->NormalColor[0] = r;
  this->NormalColor[1] = g;
  this->NormalColor[2] = b;
  this->Ray1->GetProperty()->SetColor(this->NormalColor);
  this->Ray2->GetProperty()->SetColor(this->NormalColor);
  this->Arc->GetProperty()->SetColor(this->NormalColor);
  this->Modified();
}

void vtkAngleMeasureRepresentation::SetHighlightColor(double r, double g, double b)
{
  this->HighlightColor[0] = r;
  this->HighlightColor[1] = g;
  this->HighlightColor[2] = b;
  // Keep the independent angle label style consistent with length/HU labels.
  this->LabelActor->GetTextProperty()->SetColor(this->HighlightColor);
  this->LabelActor->GetTextProperty()->SetBackgroundColor(0.18, 0.06, 0.03);
  this->LabelActor->GetTextProperty()->SetBackgroundOpacity(0.85);
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (h1)
  {
    h1->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  if (hc)
  {
    hc->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  if (h2)
  {
    h2->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  this->Modified();
}

void vtkAngleMeasureRepresentation::SetEndpointColor(double r, double g, double b)
{
  this->EndpointColor[0] = r;
  this->EndpointColor[1] = g;
  this->EndpointColor[2] = b;
  // Endpoint color is for the three cross handles only; do not overwrite the
  // yellow angle label color.
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (h1)
  {
    h1->GetProperty()->SetColor(this->EndpointColor);
  }
  if (hc)
  {
    hc->GetProperty()->SetColor(this->EndpointColor);
  }
  if (h2)
  {
    h2->GetProperty()->SetColor(this->EndpointColor);
  }
  this->Modified();
}

void vtkAngleMeasureRepresentation::ApplyColors(
  bool ray1Hot, bool ray2Hot, bool arcHot, bool p1Hot, bool centerHot, bool p2Hot, bool selected)
{
  this->Selected = selected;

  const double* ray1Color = ray1Hot
    ? this->HighlightColor
    : (this->Selected ? this->EndpointColor : this->NormalColor);
  const double* ray2Color = ray2Hot
    ? this->HighlightColor
    : (this->Selected ? this->EndpointColor : this->NormalColor);
  const double* arcColor = arcHot
    ? this->HighlightColor
    : (this->Selected ? this->EndpointColor : this->NormalColor);

  this->Ray1->GetProperty()->SetColor(ray1Color[0], ray1Color[1], ray1Color[2]);
  this->Ray2->GetProperty()->SetColor(ray2Color[0], ray2Color[1], ray2Color[2]);
  this->Arc->GetProperty()->SetColor(arcColor[0], arcColor[1], arcColor[2]);

  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (h1)
  {
    h1->Highlight(p1Hot ? 1 : 0);
  }
  if (hc)
  {
    hc->Highlight(centerHot ? 1 : 0);
  }
  if (h2)
  {
    h2->Highlight(p2Hot ? 1 : 0);
  }
}

int vtkAngleMeasureRepresentation::ComputeInteractionState(int X, int Y, int modify)
{
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());

  if (h1)
  {
    h1->ComputeInteractionState(X, Y, modify);
  }
  if (hc)
  {
    hc->ComputeInteractionState(X, Y, modify);
  }
  if (h2)
  {
    h2->ComputeInteractionState(X, Y, modify);
  }

  const int state = this->Superclass::ComputeInteractionState(X, Y, modify);
  if (state != vtkAngleRepresentation::Outside)
  {
    return state;
  }

  double p1[3] = { 0.0, 0.0, 0.0 };
  double c[3] = { 0.0, 0.0, 0.0 };
  double p2[3] = { 0.0, 0.0, 0.0 };
  this->GetPoint1DisplayPosition(p1);
  this->GetCenterDisplayPosition(c);
  this->GetPoint2DisplayPosition(p2);

  const double d1 = DistancePointToSegment2(
    static_cast<double>(X), static_cast<double>(Y), p1[0], p1[1], c[0], c[1]);
  // 20 px tolerance for touch interaction.
  if (d1 <= 400.0)
  {
    this->InteractionState = NearRay1;
    return NearRay1;
  }

  const double d2 = DistancePointToSegment2(
    static_cast<double>(X), static_cast<double>(Y), c[0], c[1], p2[0], p2[1]);
  // 20 px tolerance for touch interaction.
  if (d2 <= 400.0)
  {
    this->InteractionState = NearRay2;
    return NearRay2;
  }

  this->InteractionState = vtkAngleRepresentation::Outside;
  return this->InteractionState;
}

void vtkAngleMeasureRepresentation::Highlight(int highlight)
{
  const bool hot = (highlight != 0);
  this->ApplyColors(hot && this->InteractionState == NearRay1,
    hot && this->InteractionState == NearRay2, false,
    hot && this->InteractionState == vtkAngleRepresentation::NearP1,
    hot && this->InteractionState == vtkAngleRepresentation::NearCenter,
    hot && this->InteractionState == vtkAngleRepresentation::NearP2,
    this->Selected);
}

int vtkAngleMeasureRepresentation::RenderOverlay(vtkViewport* viewport)
{
  // Re-assert world positions; do not convert world -> display -> world here.
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());

  double world[3] = { 0.0, 0.0, 0.0 };
  if (h1)
  {
    this->GetPoint1WorldPosition(world);
    h1->SetWorldPosition(world);
    h1->BuildRepresentation();
  }
  if (hc)
  {
    this->GetCenterWorldPosition(world);
    hc->SetWorldPosition(world);
    hc->BuildRepresentation();
  }
  if (h2)
  {
    this->GetPoint2WorldPosition(world);
    h2->SetWorldPosition(world);
    h2->BuildRepresentation();
  }

  int count = this->Superclass::RenderOverlay(viewport);
  if (h1)
  {
    count += h1->RenderOverlay(viewport);
  }
  if (hc)
  {
    count += hc->RenderOverlay(viewport);
  }
  if (h2)
  {
    count += h2->RenderOverlay(viewport);
  }

  // vtkTextActor prepares its layout in RenderOpaqueGeometry.
  this->LabelActor->RenderOpaqueGeometry(viewport);
  count += this->LabelActor->RenderOverlay(viewport);
  return count;
}

void vtkAngleMeasureRepresentation::ReleaseGraphicsResources(vtkWindow* w)
{
  this->Superclass::ReleaseGraphicsResources(w);
  vtkPointHandleRepresentation2D* h1 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint1Representation());
  vtkPointHandleRepresentation2D* hc =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetCenterRepresentation());
  vtkPointHandleRepresentation2D* h2 =
    vtkPointHandleRepresentation2D::SafeDownCast(this->GetPoint2Representation());
  if (h1)
  {
    h1->ReleaseGraphicsResources(w);
  }
  if (hc)
  {
    hc->ReleaseGraphicsResources(w);
  }
  if (h2)
  {
    h2->ReleaseGraphicsResources(w);
  }
  this->LabelActor->ReleaseGraphicsResources(w);
}

void vtkAngleMeasureRepresentation::PrintSelf(ostream& os, vtkIndent indent)
{
  this->Superclass::PrintSelf(os, indent);
}

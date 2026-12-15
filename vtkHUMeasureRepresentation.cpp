#include "vtkHUMeasureRepresentation.h"

#include <vtkActor2D.h>
#include <vtkEllipseArcSource.h>
#include <vtkObjectFactory.h>
#include <vtkPointHandleRepresentation2D.h>
#include <vtkPolyDataMapper2D.h>
#include <vtkProperty2D.h>
#include <vtkRenderer.h>
#include <vtkTextActor.h>
#include <vtkTextProperty.h>
#include <vtkViewport.h>
#include <vtkWindow.h>

#include <algorithm>
#include <cmath>

vtkStandardNewMacro(vtkHUMeasureRepresentation);

namespace
{
const double CornerPickRadius = 18.0;
const double MoveMarginPixels = 12.0;

double DistancePointToPoint2(double px, double py, double ax, double ay)
{
  const double dx = px - ax;
  const double dy = py - ay;
  return dx * dx + dy * dy;
}
} // namespace

vtkHUMeasureRepresentation::vtkHUMeasureRepresentation()
{
  this->Point1[0] = this->Point1[1] = this->Point1[2] = 0.0;
  this->Point2[0] = this->Point2[1] = this->Point2[2] = 0.0;
  for (int i = 0; i < 4; ++i)
  {
    this->DisplayCorners[i][0] = this->DisplayCorners[i][1] = this->DisplayCorners[i][2] = 0.0;
  }

  this->NormalColor[0] = 0.0;
  this->NormalColor[1] = 1.0;
  this->NormalColor[2] = 0.0;
  this->HighlightColor[0] = 1.0;
  this->HighlightColor[1] = 1.0;
  this->HighlightColor[2] = 0.0;
  this->EndpointColor[0] = 1.0;
  this->EndpointColor[1] = 0.0;
  this->EndpointColor[2] = 0.0;

  this->EllipseSource = vtkSmartPointer<vtkEllipseArcSource>::New();
  this->EllipseSource->SetNormal(0.0, 0.0, 1.0);
  this->EllipseSource->SetStartAngle(0.0);
  this->EllipseSource->SetSegmentAngle(360.0);
  this->EllipseSource->SetResolution(128);
  this->EllipseSource->SetClose(true);

  this->EllipseMapper = vtkSmartPointer<vtkPolyDataMapper2D>::New();
  this->EllipseMapper->SetInputConnection(this->EllipseSource->GetOutputPort());

  this->EllipseActor = vtkSmartPointer<vtkActor2D>::New();
  this->EllipseActor->SetMapper(this->EllipseMapper);
  this->EllipseActor->GetProperty()->SetColor(this->NormalColor);
  this->EllipseActor->GetProperty()->SetLineWidth(2.0);

  this->LabelActor = vtkSmartPointer<vtkTextActor>::New();
  this->LabelActor->SetInput("");
  // Same label style as length/angle: yellow text, dark brown background,
  // size 12, bold Courier. HU is multiline, so it uses a text actor.
  this->LabelActor->GetTextProperty()->SetColor(1.0, 0.9, 0.25);
  this->LabelActor->GetTextProperty()->SetBackgroundColor(0.18, 0.06, 0.03);
  this->LabelActor->GetTextProperty()->SetBackgroundOpacity(0.85);
  this->LabelActor->GetTextProperty()->SetFontSize(12);
  this->LabelActor->GetTextProperty()->SetBold(1);
  this->LabelActor->GetTextProperty()->SetFontFamilyToCourier();
  this->LabelActor->GetTextProperty()->SetShadow(0);
  this->LabelActor->GetTextProperty()->SetVerticalJustificationToTop();

  this->Handle1 = vtkSmartPointer<vtkPointHandleRepresentation2D>::New();
  this->Handle2 = vtkSmartPointer<vtkPointHandleRepresentation2D>::New();
  this->Handle3 = vtkSmartPointer<vtkPointHandleRepresentation2D>::New();
  this->Handle4 = vtkSmartPointer<vtkPointHandleRepresentation2D>::New();
  vtkPointHandleRepresentation2D* handles[4] = { this->Handle1, this->Handle2, this->Handle3,
    this->Handle4 };
  for (int i = 0; i < 4; ++i)
  {
    handles[i]->GetProperty()->SetColor(this->EndpointColor);
    handles[i]->GetProperty()->SetLineWidth(2.0);
    handles[i]->GetSelectedProperty()->SetColor(this->HighlightColor);
    handles[i]->GetSelectedProperty()->SetLineWidth(2.0);
  }
}

vtkHUMeasureRepresentation::~vtkHUMeasureRepresentation() = default;

void vtkHUMeasureRepresentation::SetPoint1WorldPosition(const double p[3])
{
  for (int i = 0; i < 3; ++i)
  {
    this->Point1[i] = p[i];
  }
  this->Modified();
}

void vtkHUMeasureRepresentation::SetPoint2WorldPosition(const double p[3])
{
  for (int i = 0; i < 3; ++i)
  {
    this->Point2[i] = p[i];
  }
  this->Modified();
}

void vtkHUMeasureRepresentation::GetPoint1WorldPosition(double p[3]) const
{
  for (int i = 0; i < 3; ++i)
  {
    p[i] = this->Point1[i];
  }
}

void vtkHUMeasureRepresentation::GetPoint2WorldPosition(double p[3]) const
{
  for (int i = 0; i < 3; ++i)
  {
    p[i] = this->Point2[i];
  }
}

void vtkHUMeasureRepresentation::SetLabelText(const std::string& text)
{
  if (this->LabelText != text)
  {
    this->LabelText = text;
    this->LabelActor->SetInput(this->LabelText.c_str());
    this->Modified();
  }
}

void vtkHUMeasureRepresentation::SetNormalColor(double r, double g, double b)
{
  this->NormalColor[0] = r;
  this->NormalColor[1] = g;
  this->NormalColor[2] = b;
  if (!this->Hot && !this->Selected)
  {
    this->EllipseActor->GetProperty()->SetColor(this->NormalColor);
  }
  this->Modified();
}

void vtkHUMeasureRepresentation::SetHighlightColor(double r, double g, double b)
{
  this->HighlightColor[0] = r;
  this->HighlightColor[1] = g;
  this->HighlightColor[2] = b;
  this->LabelActor->GetTextProperty()->SetColor(this->HighlightColor);
  vtkPointHandleRepresentation2D* handles[4] = { this->Handle1, this->Handle2, this->Handle3,
    this->Handle4 };
  for (int i = 0; i < 4; ++i)
  {
    handles[i]->GetSelectedProperty()->SetColor(this->HighlightColor);
  }
  this->Modified();
}

void vtkHUMeasureRepresentation::SetEndpointColor(double r, double g, double b)
{
  this->EndpointColor[0] = r;
  this->EndpointColor[1] = g;
  this->EndpointColor[2] = b;
  vtkPointHandleRepresentation2D* handles[4] = { this->Handle1, this->Handle2, this->Handle3,
    this->Handle4 };
  for (int i = 0; i < 4; ++i)
  {
    handles[i]->GetProperty()->SetColor(this->EndpointColor);
  }
  this->Modified();
}

vtkPointHandleRepresentation2D* vtkHUMeasureRepresentation::GetHandle(int index)
{
  vtkPointHandleRepresentation2D* handles[4] = { this->Handle1, this->Handle2, this->Handle3,
    this->Handle4 };
  if (index < 0 || index >= 4)
  {
    return nullptr;
  }
  return handles[index];
}

void vtkHUMeasureRepresentation::ApplyColors(bool hot, bool selected)
{
  this->Hot = hot;
  this->Selected = selected;

  const double* color = hot
    ? this->HighlightColor
    : (selected ? this->EndpointColor : this->NormalColor);
  this->EllipseActor->GetProperty()->SetColor(color[0], color[1], color[2]);

  vtkPointHandleRepresentation2D* handles[4] = { this->Handle1, this->Handle2, this->Handle3,
    this->Handle4 };
  for (int i = 0; i < 4; ++i)
  {
    handles[i]->Highlight(hot ? 1 : 0);
  }
}

void vtkHUMeasureRepresentation::BuildRepresentation()
{
  if (!this->Renderer)
  {
    return;
  }

  double d1[3] = { 0.0, 0.0, 0.0 };
  double d2[3] = { 0.0, 0.0, 0.0 };
  this->Renderer->SetWorldPoint(this->Point1[0], this->Point1[1], this->Point1[2], 1.0);
  this->Renderer->WorldToDisplay();
  this->Renderer->GetDisplayPoint(d1);
  this->Renderer->SetWorldPoint(this->Point2[0], this->Point2[1], this->Point2[2], 1.0);
  this->Renderer->WorldToDisplay();
  this->Renderer->GetDisplayPoint(d2);
  d1[2] = 0.0;
  d2[2] = 0.0;

  const double minX = std::min(d1[0], d2[0]);
  const double maxX = std::max(d1[0], d2[0]);
  const double minY = std::min(d1[1], d2[1]);
  const double maxY = std::max(d1[1], d2[1]);

  this->DisplayCorners[0][0] = minX;
  this->DisplayCorners[0][1] = minY;
  this->DisplayCorners[1][0] = maxX;
  this->DisplayCorners[1][1] = minY;
  this->DisplayCorners[2][0] = maxX;
  this->DisplayCorners[2][1] = maxY;
  this->DisplayCorners[3][0] = minX;
  this->DisplayCorners[3][1] = maxY;

  // Keep world coordinates authoritative. Build the four world-space corners
  // from the two stored corners; do not use display -> world round trips here.
  double lower[3] = { std::min(this->Point1[0], this->Point2[0]),
    std::min(this->Point1[1], this->Point2[1]), std::min(this->Point1[2], this->Point2[2]) };
  double upper[3] = { std::max(this->Point1[0], this->Point2[0]),
    std::max(this->Point1[1], this->Point2[1]), std::max(this->Point1[2], this->Point2[2]) };
  double worldCorners[4][3] = {
    { lower[0], lower[1], lower[2] },
    { upper[0], lower[1], lower[2] },
    { upper[0], upper[1], upper[2] },
    { lower[0], upper[1], upper[2] }
  };

  const double cx = 0.5 * (minX + maxX);
  const double cy = 0.5 * (minY + maxY);
  const double rx = 0.5 * (maxX - minX);
  const double ry = 0.5 * (maxY - minY);

  vtkPointHandleRepresentation2D* handles[4] = { this->Handle1, this->Handle2, this->Handle3,
    this->Handle4 };
  for (int i = 0; i < 4; ++i)
  {
    handles[i]->SetVisibility(1);
    handles[i]->SetWorldPosition(worldCorners[i]);
    handles[i]->BuildRepresentation();
  }

  this->EllipseSource->SetCenter(cx, cy, 0.0);
  if (rx >= ry)
  {
    this->EllipseSource->SetMajorRadiusVector(std::max(rx, 1.0), 0.0, 0.0);
    this->EllipseSource->SetRatio(ry / std::max(rx, 1.0));
  }
  else
  {
    this->EllipseSource->SetMajorRadiusVector(0.0, std::max(ry, 1.0), 0.0);
    this->EllipseSource->SetRatio(rx / std::max(ry, 1.0));
  }
  this->EllipseActor->SetVisibility(rx > 1.0 && ry > 1.0 ? 1 : 0);

  // Place the box near the lower-right corner of the ROI, like medical viewers.
  // If there is not enough room on the right, clamp to the right viewport edge
  // instead of moving it to the left side of the ROI.
  int* size = this->Renderer->GetSize();
  const double labelWidth = 245.0;
  const double labelHeight = 64.0;

  double lx = maxX + 8.0;
  lx = std::max(4.0, std::min(lx, static_cast<double>(size[0]) - labelWidth - 4.0));

  double ly = minY + 4.0;
  ly = std::max(labelHeight + 4.0, std::min(ly, static_cast<double>(size[1]) - 4.0));
  this->LabelActor->SetPosition(lx, ly);
}

int vtkHUMeasureRepresentation::ComputeInteractionState(int X, int Y, int modify)
{
  const double minX = this->DisplayCorners[0][0];
  const double maxX = this->DisplayCorners[2][0];
  const double minY = this->DisplayCorners[0][1];
  const double maxY = this->DisplayCorners[2][1];
  const double cx = 0.5 * (minX + maxX);
  const double cy = 0.5 * (minY + maxY);
  const double rx = std::max(1.0, 0.5 * (maxX - minX));
  const double ry = std::max(1.0, 0.5 * (maxY - minY));

  // Inside the ellipse always means "move the whole ROI". This must be
  // checked before corner picking; otherwise a small ROI is fully covered by
  // the corner tolerances and can never be moved.
  double px = (static_cast<double>(X) - cx) / rx;
  double py = (static_cast<double>(Y) - cy) / ry;
  if (px * px + py * py <= 1.0)
  {
    this->InteractionState = NearROI;
    return NearROI;
  }

  // Four corner handles are always visible. Corner resize wins only near the
  // bounding-box corners and outside the ellipse interior.
  const double cornerTolerance2 = CornerPickRadius * CornerPickRadius;
  for (int i = 0; i < 4; ++i)
  {
    if (DistancePointToPoint2(static_cast<double>(X), static_cast<double>(Y),
          this->DisplayCorners[i][0], this->DisplayCorners[i][1]) <= cornerTolerance2)
    {
      this->InteractionState = NearP1 + i;
      return this->InteractionState;
    }
  }

  // Touch margin around the ellipse: also moves the whole ROI.
  const double testRx = rx + MoveMarginPixels;
  const double testRy = ry + MoveMarginPixels;
  px = (static_cast<double>(X) - cx) / testRx;
  py = (static_cast<double>(Y) - cy) / testRy;
  if (px * px + py * py <= 1.0)
  {
    this->InteractionState = NearROI;
    return NearROI;
  }

  this->InteractionState = Outside;
  return Outside;
}

void vtkHUMeasureRepresentation::Highlight(int highlight)
{
  this->ApplyColors(highlight != 0, this->Selected);
}

int vtkHUMeasureRepresentation::RenderOverlay(vtkViewport* viewport)
{
  this->BuildRepresentation();
  int count = this->Superclass::RenderOverlay(viewport);
  count += this->EllipseActor->RenderOverlay(viewport);

  vtkPointHandleRepresentation2D* handles[4] = { this->Handle1, this->Handle2, this->Handle3,
    this->Handle4 };
  for (int i = 0; i < 4; ++i)
  {
    count += handles[i]->RenderOverlay(viewport);
  }
  // vtkTextActor prepares its mapper/text layout in RenderOpaqueGeometry().
  // Since this actor is rendered manually (not added to the renderer), call it
  // before RenderOverlay(), otherwise the text will not appear.
  this->LabelActor->RenderOpaqueGeometry(viewport);
  count += this->LabelActor->RenderOverlay(viewport);
  return count;
}

void vtkHUMeasureRepresentation::ReleaseGraphicsResources(vtkWindow* w)
{
  this->Superclass::ReleaseGraphicsResources(w);
  this->EllipseActor->ReleaseGraphicsResources(w);
  this->LabelActor->ReleaseGraphicsResources(w);
  vtkPointHandleRepresentation2D* handles[4] = { this->Handle1, this->Handle2, this->Handle3,
    this->Handle4 };
  for (int i = 0; i < 4; ++i)
  {
    handles[i]->ReleaseGraphicsResources(w);
  }
}

void vtkHUMeasureRepresentation::PrintSelf(ostream& os, vtkIndent indent)
{
  this->Superclass::PrintSelf(os, indent);
}

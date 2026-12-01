#ifndef vtkLengthMeasureRepresentation_h
#define vtkLengthMeasureRepresentation_h

#include "vtkDistanceRepresentation2D.h"

#include <string>

class vtkWindow;
class vtkViewport;

/**
 * Representation for a single length measurement line.
 *
 * Reuses vtkDistanceRepresentation2D's axis, ticks, distance label and two point handles.
 * Adds:
 *  - line segment (NearLine) hit testing;
 *  - hover highlighting (endpoints / line turn yellow);
 *  - selected-line color;
 *  - automatic mm/cm label display for cm-based measurements.
 *
 * Endpoint world coordinates are computed by the point placer configured by
 * the widget (slice plane for image viewers, focal plane for generic 3D).
 * World coordinates remain authoritative across camera pan/zoom/flip/rotate.
 */
class vtkLengthMeasureRepresentation : public vtkDistanceRepresentation2D
{
public:
  vtkTypeMacro(vtkLengthMeasureRepresentation, vtkDistanceRepresentation2D);
  static vtkLengthMeasureRepresentation* New();
  void PrintSelf(ostream& os, vtkIndent indent) override;

  enum
  {
    NearLine = 3
  };

  void SetPlane(const double origin[3], const double normal[3]);
  void GetPlaneOrigin(double origin[3]) const;
  void GetPlaneNormal(double normal[3]) const;

  void SetNormalColor(double r, double g, double b);
  void SetHighlightColor(double r, double g, double b);
  void SetEndpointColor(double r, double g, double b);

  /** Position of the distance label along the line, 0 = P1, 1 = P2. */
  void SetLabelPosition(double position);

  /**
   * Display < 1 cm as millimeters, >= 1 cm as centimeters.
   * Only affects the label text; does not change the world coordinates.
   */
  void SetAutoUnitDisplay(bool enable);

  /** Set highlight/selection state of endpoints / line. */
  void ApplyColors(bool lineHot, bool p1Hot, bool p2Hot, bool selected = false);

  int ComputeInteractionState(int X, int Y, int modify = 0) override;
  void Highlight(int highlight) override;
  void BuildRepresentation() override;
  int RenderOverlay(vtkViewport* viewport) override;
  void ReleaseGraphicsResources(vtkWindow* w) override;

protected:
  vtkLengthMeasureRepresentation();
  ~vtkLengthMeasureRepresentation() override;

  double PlaneOrigin[3];
  double PlaneNormal[3];
  double NormalColor[3];
  double HighlightColor[3];
  double EndpointColor[3];
  bool AutoUnitDisplay = false;
  bool Selected = false;

private:
  vtkLengthMeasureRepresentation(const vtkLengthMeasureRepresentation&) = delete;
  void operator=(const vtkLengthMeasureRepresentation&) = delete;
};

#endif // vtkLengthMeasureRepresentation_h
